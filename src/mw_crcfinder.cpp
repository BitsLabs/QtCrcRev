// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <QSaveFile>
#include <memory>
#include <cstdint>
#include <algorithm>
#include <QWidget>
#include <QValidator>
#include <QRegularExpression>
#include <QMessageBox>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QEvent>
#include <QSizePolicy>
#include <QDesktopServices>
#include <QHash>

#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "crc_utils.h"
#include "tooltips.h"
#include "constants.h"
#include "crc_reveng.h"

namespace
{
bool
isCatalogueAlgorithm(const CrcInputParams& param)
{
  return std::any_of(constants::kPredefinedCrcAlgorithms.begin(), constants::kPredefinedCrcAlgorithms.end(),
                     [&](const CrcInputParams& known) {
                       return known == param;
                     });
}


// explain what the input data cannot determine and what would help
QString
inputHints(const QList<QByteArray>& data_list, const int width)
{
  int crc_bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  std::vector<crcreveng::Sample> samples;

  for (const auto& full : data_list)
  {
    if (full.size() <= crc_bytes)
    {
      continue;
    }

    crcreveng::Sample sample;
    auto bytes = reinterpret_cast<const uint8_t*>(full.constData());

    sample.data.assign(bytes, bytes + full.size() - crc_bytes);
    sample.crc = utils::extractCrcValue(full, width);
    samples.push_back(std::move(sample));
  }

  auto a = crcreveng::assessInput(samples);
  QStringList hints;

  if (a.polyWeak)
  {
    hints << QObject::tr("- The data gives only one independent constraint on the polynomial, so some "
                         "results may be coincidental. Add another pair of same-length data sets (or data "
                         "of another length) to rule them out.");
  }

  if (a.initUndetermined)
  {
    hints << QObject::tr("- All data sets have the same length, so Init cannot be separated from XorOut: "
                         "results are shown with Init = 0 and Init = all ones. Add data of a different "
                         "length to determine Init.");
  }

  if (a.initRestricted)
  {
    hints << QObject::tr("- With this little data only Init/XorOut values of 0 or all ones were tried. "
                         "Add more data sets to search arbitrary Init/XorOut values.");
  }

  return hints.join('\n');
}
} // namespace

void
MainWindow::on_cfStartPushButton_clicked()
{
  // while any search thread is still running the button toggles pause/resume
  if (cfTab_.threadsStatus() != 0)
  {
    cfPaused_ = !cfPaused_;
    emit pauseCrcPolySearchSig(cfPaused_);
    cfTab_.wipDialog()->setPaused(cfPaused_);
    ui_->cfStartPushButton->setText(cfPaused_ ? tr("Resume") : tr("Pause"));
    return;
  }

  // reform the input hex string
  if (!cfFormatInputStrings()) return;

  if (!checkCfInputParams())
  {
    return;
  }

  if (!cfValidateInputData())
  {
    return;
  }

  // adjust the start/end value in right order
  cfAdjustPolyStartEnd();


  // it seems everything is ok now, clear previous results
  clearCrcFinderResultFields();
  cfPaused_ = false;
  cfStopRequested_ = false;

  // update search parameters
  cfTab_.setCrcByteOrder(static_cast<CrcByteOrder>(ui_->cfByteOrderComboBox->currentIndex()));
  cfTab_.updateCrcSearchParam();

  runCrcSearchPolyThreads(cfTab_.crcSearchParam());
}


void
MainWindow::on_cfSaveResultsPushButton_clicked()
{
  if (cfResults_.isEmpty())
  {
    QMessageBox::information(this, windowTitle(), tr("No CRC models to save."));
    return;
  }
  const auto path = QFileDialog::getSaveFileName(this, tr("Save CRC models"), "crc-models.csv", tr("CSV (*.csv)"));
  if (path.isEmpty()) return;

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
  {
    on_openFileWriteFailed(path, file.errorString(), {});
    return;
  }
  QTextStream out(&file);
  out << "Name,Width,Poly,Init,XorOut,RefIn,RefOut,Check,ByteOrder\n";
  for (qsizetype i = 0; i < cfResults_.size(); ++i)
  {
    const auto& p = cfResults_[i];
    out << '"' << QString(p.name).replace('"', "\"\"") << "\"," << int(p.width)
        << ",0x" << QString::number(p.poly, 16) << ",0x" << QString::number(p.init, 16)
        << ",0x" << QString::number(p.xorout, 16) << ',' << p.refin << ',' << p.refout
        << ",0x" << QString::number(p.check, 16) << ',' << (cfResultsLittleEndian_[i] ? "little" : "big") << '\n';
  }
  out.flush();
  if (out.status() != QTextStream::Ok || !file.commit())
    on_openFileWriteFailed(path, file.errorString(), {});
}


void
MainWindow::on_cfSearchPolyNewPoly(CrcInputParams param, bool littleEndianCrc)
{
  for (int i = 0; i < cfResults_.size(); i++)
  {
    if ((param == cfResults_[i]) && (littleEndianCrc == cfResultsLittleEndian_[i]))
    {
      return;
    }
  }

  // known catalogue algorithms are listed first, in arrival order
  int pos = int(cfResults_.size());

  if (isCatalogueAlgorithm(param))
  {
    pos = int(std::count_if(cfResults_.begin(), cfResults_.end(), isCatalogueAlgorithm));
  }

  QString name = param.name;

  if (littleEndianCrc && (cfTab_.crcSearchParam().byteOrder != CrcByteOrder::LittleEndian))
  {
    name += tr(" [little-endian CRC]");   // only needed when both orders are searched
  }

  cfResults_.insert(pos, param);
  cfResultsLittleEndian_.insert(pos, littleEndianCrc);
  ui_->cfResultComboBox->insertItem(pos, name);
  ui_->cfResultComboBox->setCurrentIndex(0);   // show the best match
}


void
MainWindow::on_cfSearchThreadsFinished()
{
  auto thread = qobject_cast<QThread *>(QObject::sender());
  int index = thread ? int(cfTab_.threads().indexOf(thread)) : -1;

  if (index < 0)
  {
    return;
  }

  cfTab_.threadStatus_mutable() &= ~(quint32(1) << index);

  if (cfTab_.threadsStatus() != 0)
  {
    return;   // other search threads are still running
  }

  cfPaused_ = false;
  cfTab_.wipDialog()->setPaused(false);
  ui_->cfStartPushButton->setText(tr("Start"));

  QString msg = cfStopRequested_
                ? QString(tr("Search stopped.\nFound %1 matching CRC model(s) so far.")).arg(cfResults_.size())
                : QString(tr("Search completed.\nFound %1 matching CRC model(s).")).arg(cfResults_.size());

  on_updateStatusBarMessage(msg.split('\n').join(' '), 0);

  if (QString hints = inputHints(cfTab_.crcSearchParam().data, cfTab_.crcSearchParam().width); !hints.isEmpty())
  {
    msg += tr("\n\nNote:\n") + hints;
  }
  emit cfSearchFinishedSig(int(cfResults_.size()), cfStopRequested_);

  if (m_cfShowResultsDialog)
  {
    // non-modal, so it never blocks the event loop
    auto box = new QMessageBox(QMessageBox::Information, QCoreApplication::applicationName(), msg,
                               QMessageBox::Ok, this);

    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setObjectName("cfSearchFinishedMessageBox");
    box->show();
  }
}   // MainWindow::on_cfSearchThreadsFinished


void
MainWindow::on_cfShowStatusPushButton_clicked()
{
  if (cfTab_.threadsStatus() != 0)
  {
    auto wipPtr = cfTab_.wipDialog();

    wipPtr->showNormal();
    wipPtr->raise();
    wipPtr->activateWindow();
  }
  else
  {
    QMessageBox::information(this,
                             QCoreApplication::applicationName(),
                             tr("Currently there is no searching task running."));
    return;
  }
} // MainWindow::on_cfShowStatusPushButton_clicked


void
MainWindow::on_crcWipStopPushButtonClicked()
{
  cfStopRequested_ = true;

  for (auto& t: cfTab_.threads())
  {
    if (t && t->isRunning())
    {
      t->requestInterruption();
    }
  }
}


void
MainWindow::on_crcWipPausePushButtonClicked(bool paused)
{
  cfPaused_ = paused;
  emit pauseCrcPolySearchSig(paused);
  ui_->cfStartPushButton->setText(paused ? tr("Resume") : tr("Pause"));

}

bool
MainWindow::cfValidateWidthStr(const QString& widthstr)
{
  if (auto status = cfTab_.validateWidthStr(widthstr); status != ErrorCode::kERROR_NO_ERROR)
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          tr("CRC width input '%1' is invalid:\n%2").arg(widthstr).arg(ErrorCodeString(status)));
    return false;
  }

  return true;
}


bool
MainWindow::cfValidatePolyStr(const QString& polystr, const bool start, const int width)
{
  // poly values are hexadecimal (e.g. "A001"); empty or zero means the full range
  bool ok = false;
  quint64 val = polystr.trimmed().remove(QRegularExpression("^0[xX]")).toULongLong(&ok, 16);

  if (polystr.trimmed().isEmpty() || (ok && (val == 0)))
  {
    if (start)
    {
      ui_->cfPolyStartValueLineEdit->setText(QString::number(1, 16).toUpper());
      cfTab_.setCrcPolyStart(1);
      return true;
    }

    ui_->cfPolyEndValueLineEdit->setText(QString::number(cfTab_.crcMask(), 16).toUpper());
    cfTab_.setCrcPolyEnd(cfTab_.crcMask());
    return true;
  }

  QString hexstr = QString::number(val, 16);
  ErrorCode status = ok ? (start ? cfTab_.validateStartPolyStr(hexstr, width)
                                 : cfTab_.validateEndPolyStr(hexstr, width))
                        : ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    if (start)
    {
      ui_->cfPolyStartValueLineEdit->setText(QString::number(cfTab_.crcPolyStart(), 16).toUpper());
    }
    else
    {
      ui_->cfPolyEndValueLineEdit->setText(QString::number(cfTab_.crcPolyEnd(), 16).toUpper());
    }

    return true;
  }

  QMessageBox::critical(this,
                        QCoreApplication::applicationName(),
                        QString(start ? tr("Polynomial start value '%1' is invalid:\n%2")
                                      : tr("Polynomial end value '%1' is invalid:\n%2"))
                          .arg(polystr)
                          .arg(ErrorCodeString(status)));
  return false;
}  // MainWindow::cfValidatePolyStr


void
MainWindow::clearCrcFinderResultFields()
{
  // clear previous search result
  cfResults_.clear();
  cfResultsLittleEndian_.clear();
  ui_->cfResultComboBox->clear();
  ui_->cfResultByteOrderValueLineEdit->clear();
  ui_->cfResultWidthValueLineEdit->clear();
  ui_->cfResultInitValueLineEdit->clear();
  ui_->cfResultPolyValueLineEdit->clear();
  ui_->cfResultXorOutValueLineEdit->clear();
  ui_->cfResultRefinValueLineEdit->clear();
  ui_->cfResultRefoutValueLineEdit->clear();
  ui_->cfResultCheckValueLineEdit->clear();
}


void
MainWindow::runCrcSearchPolyThreads(const CrcSearchParam& search_param)
{
  auto total_solvers = cfTab_.solvers().size();

  for (int i = 0; i < total_solvers; i++)
  {
    CrcSolver *solver = cfTab_.solvers()[i];

    solver->setId(i);
    solver->setTag((total_solvers << 8) | i);
    solver->setCrcSearchParam(search_param);

    QThread *thread = cfTab_.threads()[i];

    thread->setObjectName(QString("crc_polysearchthread_%1").arg(i));
    cfTab_.threadStatus_mutable() |= (quint32(1) << i);
    connect(thread, &QThread::started, solver, &CrcSolver::on_polySearchThreadStart, Qt::UniqueConnection);
    connect(solver, &CrcSolver::cfSearchPolyCompletedSig, thread, &QThread::quit, Qt::UniqueConnection);
    connect(thread, &QThread::finished, this, &MainWindow::on_cfSearchThreadsFinished, Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::cfSearchPolyNewPolySig,
            this,
            &MainWindow::on_cfSearchPolyNewPoly,
            Qt::UniqueConnection);
    connect(this, &MainWindow::pauseCrcPolySearchSig, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
    thread->start();
  }

  ui_->cfStartPushButton->setText("Pause");

  auto wipPtr = cfTab_.wipDialog();

  if (wipPtr)
  {
    wipPtr->show();
    wipPtr->raise();
    wipPtr->activateWindow();
  }
}   // MainWindow::runCrcSearchPolyThreads


void
MainWindow::on_cfResetPushButton_clicked()
{
  if (cfTab_.threadsStatus() != 0)
  {
    return;
  }

  ui_->cfInputData->clear();

  ui_->cfWidthValueComboBox->setCurrentIndex(0);
  ui_->cfPolyStartValueLineEdit->clear();
  ui_->cfPolyEndValueLineEdit->clear();
  ui_->cfByteOrderComboBox->setCurrentIndex(0);

  clearCrcFinderResultFields();   // keeps the result list and the combo box in step
  on_cfWidthValueComboBox_currentIndexChanged(0);
}   // MainWindow::on_cfResetPushButton_clicked


void
MainWindow::on_cfWidthValueComboBox_currentIndexChanged(int index)
{
  Q_UNUSED(index);

  bool ok = false;
  int width = ui_->cfWidthValueComboBox->currentText().toInt(&ok, 10);

  if (ok)
  {
    quint64 minval = 1;
    quint64 maxval = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;

    ui_->cfPolyEndValueLineEdit->setText(QString::number(maxval, 16).toUpper());
    ui_->cfPolyStartValueLineEdit->setText(QString::number(minval, 16).toUpper());
  }
}


void
MainWindow::on_cfStopPushButton_clicked()
{
  if (!cfTab_.threadsStatus()) return;
  {
    QMessageBox::StandardButton resBtn =
      QMessageBox::question(this,
                            QCoreApplication::applicationName(),
                            tr("Do you really want to stop this search process?\n"),
                            QMessageBox::No | QMessageBox::Yes,
                            QMessageBox::No);

    if (resBtn != QMessageBox::Yes)
    {
      return;
    }
  }

  cfStopRequested_ = true;

  for (const auto& t: cfTab_.threads())
  {
    if (t && t->isRunning())
    {
      t->requestInterruption();
    }
  }

  if (cfTab_.wipDialog()->isVisible())
  {
    cfTab_.wipDialog()->close();
  }
}   // MainWindow::on_cfStopPushButton_clicked


bool
MainWindow::checkCfInputParams()
{
  // check width is valid
  if (!cfValidateWidthStr(ui_->cfWidthValueComboBox->currentText()))
  {
    return false;
  }

  if (!cfValidatePolyStr(ui_->cfPolyStartValueLineEdit->text(), true, cfTab_.crcWidth()))
  {
    return false;
  }

  if (!cfValidatePolyStr(ui_->cfPolyEndValueLineEdit->text(), false, cfTab_.crcWidth()))
  {
    return false;
  }

  return true;
}   // MainWindow::checkCfInputParams


bool
MainWindow::cfFormatInputStrings()
{
  // reform the input hex string
  auto string_list = ui_->cfInputData->toPlainText().split(QRegularExpression("[\r\n\t ,;]+"), Qt::SkipEmptyParts);
  QStringList formatted_list;

  cfTab_.crcDataList_mutable().clear();   // do not accumulate previous searches

  foreach(QString str, string_list)
  {
    str.remove(QRegularExpression("^0[xX]"));
    if (str.isEmpty() || str.size() % 2 || str.contains(QRegularExpression("[^0-9a-fA-F]")))
    {
      QMessageBox::warning(this, windowTitle(), tr("Each sample must contain complete hexadecimal bytes."));
      return false;
    }
    const auto data = QByteArray::fromHex(str.toLatin1());
    cfTab_.crcDataList_mutable().append(data);
    formatted_list.append(data.toHex().toUpper());
  }

  auto new_content = formatted_list.join('\n');

  ui_->cfInputData->setPlainText(new_content);
  return true;
}


void
MainWindow::cfAdjustPolyStartEnd()
{
  quint64 startval = cfTab_.crcPolyStart();
  quint64 endval = cfTab_.crcPolyEnd();

  if (startval > endval)
  {
    ui_->cfPolyEndValueLineEdit->setText(QString::number(startval, 16).toUpper());
    cfTab_.setCrcPolyEnd(startval);

    ui_->cfPolyStartValueLineEdit->setText(QString::number(endval, 16).toUpper());
    cfTab_.setCrcPolyStart(endval);
  }
}


bool
MainWindow::cfValidateInputData()
{
  auto crc_bytes = (cfTab_.crcWidth() + CHAR_BIT - 1) / CHAR_BIT;
  auto min_bytes = crc_bytes + 1;

  if (cfTab_.hasMinimumSizeData(cfTab_.crcDataList(), cfTab_.crcWidth()) == false)
  {
    auto message = QString(tr("Make sure all data sets have minimum %1 bytes (including %2 bytes of CRC value)")
                             .arg(min_bytes).arg(crc_bytes));

    QMessageBox::critical(this, QCoreApplication::applicationName(), message);
    return false;
  }

  return true;
}

void
MainWindow::on_cfResultComboBox_currentIndexChanged(int index)
{
  // several results can share a name, so select by position, not by text
  int i = index;

  if ((i < 0) || (i >= cfResults_.size()))
  {
    return;
  }

  const CrcInputParams& param = cfResults_[i];

  ui_->cfResultWidthValueLineEdit->setText(QString::number(param.width, 10));
  ui_->cfResultPolyValueLineEdit->setText(QString::number(param.poly, 16).toUpper());
  ui_->cfResultInitValueLineEdit->setText(QString::number(param.init, 16).toUpper());
  ui_->cfResultXorOutValueLineEdit->setText(QString::number(param.xorout, 16).toUpper());
  ui_->cfResultRefinValueLineEdit->setText(param.refin ? "True" : "False");
  ui_->cfResultRefoutValueLineEdit->setText(param.refout ? "True" : "False");
  ui_->cfResultCheckValueLineEdit->setText(QString::number(param.check, 16).toUpper());
  ui_->cfResultByteOrderValueLineEdit->setText(cfResultsLittleEndian_[i] ? tr("Little-endian")
                                                                         : tr("Big-endian"));
}
