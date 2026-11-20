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
#include <QFuture>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QEvent>
#include <QSizePolicy>
#include <QDesktopServices>
#include <QHash>

#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "crc_utils.h"
#include "logger.h"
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
  cfFormatInputStrings();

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
  ui_->cfInputData->clear();
  ui_->cfPolyStartValueLineEdit->clear();
  ui_->cfPolyEndValueLineEdit->clear();
  ui_->cfInitValueLineEdit->clear();
  ui_->cfXorOutValueLineEdit->clear();
}


void
MainWindow::on_cfSearchPolyRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui_->cfInputData->setToolTip(
      " 1. To search for crc polynominal, please provide at least two sets of data in same length \n 2. Extra data sets can be used to improve the accuracy");
    ui_->cfInputData->setToolTipDuration(TIPS_DURATION_MS * 2);
    // hide data3 input box and XorIn/XorOut field
    ui_->cfRefInputLabel->hide();
    ui_->cfRefinCheckBox->hide();

    ui_->cfRefOutputLabel->hide();
    ui_->cfRefoutCheckBox->hide();

    ui_->cfInitValueLineEdit->hide();
    ui_->cfInitValueLabel->hide();

    ui_->cfXorOutValueLineEdit->hide();
    ui_->cfXorOutValueLabel->hide();

    cfTab_.setSearchPolyOnly(true);
  }
} // MainWindow::on_cfSearchPolyRadioButton_toggled


void
MainWindow::on_cfSearchCompleted(int tag)
{
  int mid = tag & 0xFF;
  int total = tag >> 8;

  if ((mid >= 0) && (mid < total))
  {
    cfTab_.threads()[mid]->quit();
    cfTab_.threads()[mid]->wait();

    cfTab_.threadStatus_mutable() &= (~(1 << mid));

    if (cfTab_.threadsStatus() == 0)
    {
      ui_->cfStartPushButton->setText(tr("Start"));

      if (m_cfShowResultsDialog)
      {
        QString msg = QString(tr("Search Completed.\nFind %1 matched CRC model(s)")).arg(cfResults_.size());

        QMessageBox::information(this, QCoreApplication::applicationName(), msg);
      }

      cfTab_.solvers()[mid]->setState(CrcSolverState::kSTATE_READY);
    }
  }
  else
  {
    LOG_ERROR("invalid tag: %x", tag);
  }
} // MainWindow::on_cfSearchCompleted


void
MainWindow::on_cfSearchParamsDone(int tag) const
{
  UNUSED_VAR(tag);
}


void
MainWindow::on_cfSearchPolyNewPoly(CrcInputParams param, bool littleEndianCrc)
{
  LOG_INFO("%s: received signal poly: %llX,", __FUNCTION__, param.poly);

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
MainWindow::on_cfSearchParamsNewParam(CrcInputParams param)
{
  LOG_INFO("%s: received signal model.width: %d, model.poly: %llX", __FUNCTION__, param.width, param.poly);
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

  LOG_INFO("%s finished", thread->objectName().toStdString().c_str());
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
  CrcSolver *solver = cfTab_.solvers()[0];
  QThread * thread = cfTab_.threads()[0];

  if (thread && thread->isRunning()
      && solver &&
      ((solver->state() == CrcSolverState::kSTATE_PAUSED) || (solver->state() == CrcSolverState::kSTATE_WORKING)))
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
      // LOG_INFO("%s requsted interruption", t->objectName().toStdString().c_str());
    }
  }
}


void
MainWindow::on_crcWipPausePushButtonClicked(bool paused)
{
  cfPaused_ = paused;
  emit pauseCrcPolySearchSig(paused);
  ui_->cfStartPushButton->setText(paused ? tr("Resume") : tr("Pause"));

  LOG_INFO("emit pauseCrcPolySearch(%d)", paused);
}


void
MainWindow::crcWipBackgroundPushButtonClicked()
{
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


void
MainWindow::cfConfirmStopSearch()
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

  // continue to send signals to stop the search threads
  for (auto& t: cfTab_.threads())
  {
    if (t && t->isRunning())
    {
      t->requestInterruption();
      t->quit();
      t->wait();
    }
    else
    {
      LOG_INFO("thread is not running....");
    }
  }
} // MainWindow::cfConfirmStopSearch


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


#if 0
bool
MainWindow::cfValidateSameLenData(const QByteArray& data1,
                                  const QByteArray& data2,
                                  const int         width,
                                  const int         id1,
                                  const int         id2)
{
  if (data1 == data2)
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("The same data found in data-%1 and data-%2\n"
                                     "Please input different data sets with same length.")
                                    .arg(QString::number(id1, 10), QString::number(id2, 10))));
    return false;
  }

  int crc1bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc1str = data1.left(data1.size() - crc1bytes).toHex().toUpper();
  QString crc1hex = data1.right(crc1bytes).toHex().toUpper();
  int crc2bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc2str = data2.left(data2.size() - crc2bytes).toHex().toUpper();
  QString crc2hex = data2.right(crc2bytes).toHex().toUpper();

  if (sameDataDiffCrc(cfTab_.data1Bytes(), cfTab_.data2Bytes(), cfTab_.crcWidth()))
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("Two data sets have same bytes, but they have different CRC values:\n"
                                     "CRC of data-%1: 0x%2 (%3)\n"
                                     "CRC of data-%4: 0x%5 (%6)")).arg(QString::number(id1, 10),
                                                                       crc1str,
                                                                       crc1hex,
                                                                       QString::number(id2, 10),
                                                                       crc2str,
                                                                       crc2hex));
    return false;
  }

  return true;
}   // MainWindow::cfValidateSameLenData


#endif

void
MainWindow::createCrcSearchThreads()
{
}


void
MainWindow::destroyCrcSearchThreads()
{
}


bool
MainWindow::sameDataDiffCrc(const QByteArray& data1, const QByteArray& data2, const int bits) const
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  auto crcbytes = (bits + CHAR_BIT - 1) / CHAR_BIT;
  auto databytes = data1.size();
  auto crc1 = utils::extractCrcValue(data1, bits);
  auto crc2 = utils::extractCrcValue(data2, bits);

  return (data1.left(databytes - crcbytes) == data2.left(databytes - crcbytes)) && (crc1 != crc2);
}


bool
MainWindow::diffDataSameCrc(const QByteArray& data1, const QByteArray& data2, const int bits) const
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  auto crcbytes = (bits + CHAR_BIT - 1) / CHAR_BIT;
  auto databytes = data1.size();
  auto crc1 = utils::extractCrcValue(data1, bits);
  auto crc2 = utils::extractCrcValue(data2, bits);

  return (data1.left(databytes - crcbytes) != data2.left(databytes - crcbytes)) && (crc1 == crc2);
}


void
MainWindow::searchPolyOnly(QByteArray& data1,
                           QByteArray& data2,
                           int         width,
                           quint64     startpoly,
                           quint64     endpoly,
                           bool        refin,
                           bool        refout)
{
  Q_UNUSED(data1) Q_UNUSED(data2) Q_UNUSED(width) Q_UNUSED(startpoly) Q_UNUSED(endpoly) Q_UNUSED(refin) Q_UNUSED(
    refout)
}


void
MainWindow::searchCrcParams(QByteArray& data1,
                            QByteArray& data2,
                            QByteArray& data3,
                            int         width,
                            quint64     startpoly,
                            quint64     endpoly,
                            quint64     initval,
                            quint64     xorval,
                            bool        refin,
                            bool        refout)
{
  UNUSED_VAR(data1);
  UNUSED_VAR(data2);
  UNUSED_VAR(data3);
  UNUSED_VAR(width);
  UNUSED_VAR(startpoly);
  UNUSED_VAR(endpoly);
  UNUSED_VAR(initval);
  UNUSED_VAR(xorval);
  UNUSED_VAR(refin);
  UNUSED_VAR(refout);
}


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


#if 0
bool
MainWindow::cfValidateDataCrc(const QByteArray& data, const int width, const int dataid)
{
  // check if data is valid
  quint64 crcMask = GEN_MASK64(width);
  quint64 crcVal = utils::extractCrcValue(data, width);
  int crcBytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crcStr = data.right(crcBytes).toHex().toUpper();
  QString crcHexStr = data.right(crcBytes).toHex(' ').toUpper();

  if (crcVal != (crcVal & crcMask))
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC value 0x%1 ( %2 ) defined in the last %3 bytes of "
                                     "data-%4 is out of range (%5 bits)"))
                            .arg(crcStr,
                                 crcHexStr,
                                 QString::number(crcBytes, 10),
                                 QString::number(dataid, 10),
                                 QString::number(width, 10)));

    return false;
  }

  return true;
}   // MainWindow::cfValidateDataCrc


#endif

void
MainWindow::runCrcSearchPolyThreads(const CrcSearchParam& search_param)
{
  LOG_ENTER();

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
MainWindow::runCrcSearchParamsThreads(const CrcSearchParam& search_param)
{
  int total = cfTab_.solvers().size();

  for (int i = 0; i < total; i++)
  {
    CrcSolver *solver = cfTab_.solvers()[i];

    solver->setId(i);

    QThread *t = cfTab_.threads()[i];

    t->setObjectName(QString("polysearchthread%1").arg(i));
    solver->moveToThread(t);

    cfTab_.threadStatus_mutable() |= (quint32(1) << i);
    connect(this,
            &MainWindow::startCrcSearchParamsSig,
            solver,
            &CrcSolver::on_startCrcParamsSearch,
            Qt::UniqueConnection);
    connect(solver, &CrcSolver::cfSearchParamsDoneSig, this, &MainWindow::on_cfSearchCompleted, Qt::UniqueConnection);

    connect(solver,
            &CrcSolver::cfSearchParamsNewParamSig,
            this,
            &MainWindow::on_cfSearchParamsNewParam,
            Qt::UniqueConnection);

    connect(this, &MainWindow::pauseCrcPolySearchSig, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
    connect(t, &QThread::finished, this, &MainWindow::on_cfSearchThreadsFinished, Qt::UniqueConnection);

    solver->setTag((total << 8) | i);
    solver->setCrcSearchParam(search_param);
    t->start();
    // emit startCrcSearchParamsSig(data1, data2, data3, width, polystart, polyend, init, xorout, refin, refout, tag);
  }

  ui_->cfStartPushButton->setText("Pause");

  auto wipPtr = cfTab_.wipDialog();

  if (wipPtr)
  {
    wipPtr->show();
    wipPtr->raise();
    wipPtr->activateWindow();
  }
}   // MainWindow::runCrcSearchParamsThreads


void
MainWindow::on_cfResetPushButton_clicked()
{
  if ((cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_PAUSED) ||
      (cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_WORKING))
  {
    return;
  }

  ui_->cfInputData->clear();

  ui_->cfWidthValueComboBox->setCurrentIndex(0);
  ui_->cfPolyStartValueLineEdit->clear();
  ui_->cfPolyEndValueLineEdit->clear();
  ui_->cfInitValueLineEdit->clear();
  ui_->cfXorOutValueLineEdit->clear();
  ui_->cfRefinCheckBox->setChecked(false);
  ui_->cfRefoutCheckBox->setChecked(false);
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
  if (cfTab_.threads()[0]->isRunning())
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


void
MainWindow::cfFormatInputStrings()
{
  // reform the input hex string
  auto string_list = ui_->cfInputData->toPlainText().split(QRegularExpression("[\r\n\t ,;]+"), Qt::SkipEmptyParts);
  QStringList formatted_list;

  cfTab_.crcDataList_mutable().clear();   // do not accumulate previous searches

  foreach(QString str, string_list)
  {
    auto filtered = str.remove(QRegularExpression("[^0-9a-fA-F]"));

    if (filtered.size())
    {
      auto data = QByteArray::fromHex(filtered.toStdString().c_str());

      cfTab_.crcDataList_mutable().append(data);
      formatted_list.append(data.toHex().toUpper());
    }
  }

  auto new_content = formatted_list.join('\n');

  ui_->cfInputData->setPlainText(new_content);
  // cfTab_.setData1Bytes(data1);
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

  if (cfTab_.hasaMinimumSizeData(cfTab_.crcDataList(), cfTab_.crcWidth()) == false)
  {
    auto message = QString(tr("Make sure all data sets have mininum %1 bytes (including %2 bytes of CRC value)")
                             .arg(min_bytes).arg(crc_bytes));

    QMessageBox::critical(this, QCoreApplication::applicationName(), message);
    return false;
  }

  return true;
}


bool
MainWindow::cfValidateSearchPolyInputData()
{
  return false;
}


bool
MainWindow::cfValidateSearchCrcInputData()
{
#if 0
  auto minbytes = (cfTab_.crcWidth() + CHAR_BIT - 1) / CHAR_BIT + 1;
  auto l1 = cfTab_.data1Bytes().size();
  auto l2 = cfTab_.data2Bytes().size();
  auto l3 = cfTab_.data3Bytes().size();

  if ((l1 == 0) || (l2 == 0) || (l3 == 0))
  {
    return false;
  }

  if (((l1 < minbytes) || (l2 < minbytes) || (l3 < minbytes)) ||
      !(((l1 == l2) && (l1 != l3)) || ((l1 == l3) && (l1 != l2)) || ((l2 == l3) && (l2 != l1))))
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("No enough data for seaching CRC Algorithms!\n"
                                     "To search for polynominal and other parameters, please input:\n"
                                     "1. Two data sets have same length AND has no less than %1 bytes,\n"
                                     "2. The third one has different length AND has no less than %1 bytes").arg(
                                    minbytes)));
    return false;
  }

  // check if data is valid
  if (!cfValidateDataCrc(cfTab_.data1Bytes(), cfTab_.crcWidth(), 1)
      || !cfValidateDataCrc(cfTab_.data2Bytes(), cfTab_.crcWidth(), 2)
      || !cfValidateDataCrc(cfTab_.data3Bytes(), cfTab_.crcWidth(), 3))
  {
    return false;
  }
#endif
  return true;
}


void
MainWindow::cfUpdateSearchParam()
{
  cfTab_.updateCrcSearchParam();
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
