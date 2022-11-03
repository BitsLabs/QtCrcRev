#include "mainwindow.h"
#include "ui_mainwindow.h"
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

#include "crc_utils.h"
#include "logger.h"

void
MainWindow::on_cfStartPushButton_clicked()
{
  if (cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_WORKING)
  {
    // send out signal to pause current solver
    emit pauseCrcPolySearchSig(true);

    ui_->cfStartPushButton->setText("Resume");
    return;
  }

  if (cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_PAUSED)
  {
    // send out signal to resume current solver
    emit pauseCrcPolySearchSig(false);

    ui_->cfStartPushButton->setText("Pause");
    return;
  }

  if (cfTab_.solvers()[0]->state() != CrcSolverState::kSTATE_READY)
  {
    return;
  }

  if (!checkCfInputParams())
  {
    return;
  }

  // reform the input hex string
  cfFormatInputStrings();

  if (!cfValidateInputData())
  {
    return;
  }

  // adjust the start/end value in right order
  cfAdjustPolyStartEnd();


  // it seems everything is ok now, clear previous results
  clearCrcFinderResultFields();

  // update search parameters
  cfUpdateSearchParam();

  if (cfTab_.searchPolyOnly())
  {
    runCrcSearchPolyThreads(cfTab_.polySearchParam());
  }
  else
  {
    runCrcSearchParamsThreads(cfTab_.crcSearchParam());
  }
}


void
MainWindow::on_cfSaveResultsPushButton_clicked()
{
  ui_->cfInputData1PlainTextEdit->clear();
  ui_->cfInputData2PlainTextEdit->clear();
  ui_->cfInputData3PlainTextEdit->clear();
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
    ui_->cfInputData3PlainTextEdit->clear();
    // hide data3 input box and XorIn/XorOut field
    ui_->cfInputData3PlainTextEdit->hide();
    ui_->cfData3Line->hide();
    ui_->cfData3Label->hide();

    ui_->cfRefInputLabel->hide();
    ui_->cfRefinCheckBox->hide();

    ui_->cfRefOutputLabel->hide();
    ui_->cfRefoutCheckBox->hide();

    ui_->cfInitValueLineEdit->hide();
    ui_->cfInitValueLabel->hide();

    ui_->cfXorOutValueLineEdit->hide();
    ui_->cfXorOutValueLabel->hide();

    ui_->cfResultInitValueLineEdit->hide();
    ui_->cfResultInitValueLabel->hide();

    ui_->cfResultXorOutValueLineEdit->hide();
    ui_->cfResultXorOutValueLabel->hide();

    cfTab_.setSearchPolyOnly(true);
  }
} // MainWindow::on_cfSearchPolyRadioButton_toggled


void
MainWindow::on_cfSearchCompleted(int tag)
{
  int mid   = tag & 0xFF;
  int total = tag >> 8;

  if ((mid >= 0)
      && (mid < total))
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
MainWindow::on_cfSearchPolyNewPoly(CrcInputParams param)
{
  LOG_INFO("%s: received signal poly: %llX,", __FUNCTION__, param.poly);

  for (int i = 0; i < cfResults_.size(); i++)
  {
    if ((param.width == cfResults_[i].width)
        && (param.refin == cfResults_[i].refin)
        && (param.refout == cfResults_[i].refout)
        && (param.poly_h == cfResults_[i].poly_h)
        && (param.poly == cfResults_[i].poly))
    {
      return;
    }
  }

  cfResults_.push_back(param);
  ui_->cfResultComboBox->addItem(param.name);
  ui_->cfResultComboBox->setCurrentText(param.name);
}


void
MainWindow::on_cfSearchParamsNewParam(CrcInputParams param)
{
  LOG_INFO("%s: received signal model.width: %d, model.poly: %llX", __FUNCTION__, param.width, param.poly);
}


void
MainWindow::on_cfSearchThreadsFinished()
{
  QObject *obj = QObject::sender();

  LOG_INFO("%s finished", obj->objectName().toStdString().c_str());
}


void
MainWindow::on_cfShowStatusPushButton_clicked()
{
  CrcSolver *solver = cfTab_.solvers()[0];
  QThread   *thread = cfTab_.threads()[0];

  if (thread
      && thread->isRunning()
      && solver
      && ((solver->state() == CrcSolverState::kSTATE_PAUSED)
          || (solver->state() == CrcSolverState::kSTATE_WORKING)))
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
  for (auto& t: cfTab_.threads())
  {
    if (t
        && t->isRunning())
    {
      t->requestInterruption();
      // LOG_INFO("%s requsted interruption", t->objectName().toStdString().c_str());
    }
  }
}


void
MainWindow::on_crcWipPausePushButtonClicked(bool paused)
{
  emit pauseCrcPolySearchSig(paused);

  if (paused)
  {
    ui_->cfStartPushButton->setText("Resume");
  }
  else
  {
    ui_->cfStartPushButton->setText("Pause");
  }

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
    if (t
        && t->isRunning())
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
  uint dec = polystr.toUInt(nullptr, 10);

  if (polystr.isEmpty()
      || (dec == 0))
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
  else
  {
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    if (start)
    {
      if (cfTab_.validateStartPolyStr(polystr, width) == ErrorCode::kERROR_NO_ERROR)
      {
        ui_->cfPolyStartValueLineEdit->setText(QString::number(cfTab_.crcPolyStart(), 16).toUpper());
        return true;
      }

      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("Polynonimal start value '%1' is invalid:\n%2"))
                              .arg(polystr)
                              .arg(ErrorCodeString(status)));
      return false;
    }
    else
    {
      if (cfTab_.validateEndPolyStr(polystr, width) == ErrorCode::kERROR_NO_ERROR)
      {
        ui_->cfPolyEndValueLineEdit->setText(QString::number(cfTab_.crcPolyEnd(), 16).toUpper());
        return true;
      }

      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("Polynonimal end value '%1' is invalid:\n%2"))
                              .arg(polystr)
                              .arg(ErrorCodeString(status)));
      return false;
    }

    return true;
  }
}  // MainWindow::cfValidatePolyStr


bool
MainWindow::cfValidateSameLenData(const QByteArray& data1,
                                  const QByteArray& data2,
                                  const int       width,
                                  const int       id1,
                                  const int       id2)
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

  int     crc1bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc1str   = data1.left(data1.size() - crc1bytes).toHex().toUpper();
  QString crc1hex   = data1.right(crc1bytes).toHex().toUpper();
  int     crc2bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc2str   = data2.left(data2.size() - crc2bytes).toHex().toUpper();
  QString crc2hex   = data2.right(crc2bytes).toHex().toUpper();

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

  auto crcbytes  = (bits + CHAR_BIT - 1) / CHAR_BIT;
  auto databytes = data1.size();
  auto crc1      = utils::extractCrcValue(data1, bits);
  auto crc2      = utils::extractCrcValue(data2, bits);

  return (data1.left(databytes - crcbytes) == data2.left(databytes - crcbytes))
         && (crc1 != crc2);
}


bool
MainWindow::diffDataSameCrc(const QByteArray& data1, const QByteArray& data2, const int bits) const
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  auto crcbytes  = (bits + CHAR_BIT - 1) / CHAR_BIT;
  auto databytes = data1.size();
  auto crc1      = utils::extractCrcValue(data1, bits);
  auto crc2      = utils::extractCrcValue(data2, bits);

  return (data1.left(databytes - crcbytes) != data2.left(databytes - crcbytes))
         && (crc1 == crc2);
}


void
MainWindow::searchPolyOnly(QByteArray& data1,
                           QByteArray& data2,
                           int       width,
                           quint64   startpoly,
                           quint64   endpoly,
                           bool      refin,
                           bool      refout)
{
  Q_UNUSED(data1) Q_UNUSED(data2) Q_UNUSED(width) Q_UNUSED(startpoly) Q_UNUSED(endpoly) Q_UNUSED(refin) Q_UNUSED(
    refout)
}


void
MainWindow::searchCrcParams(QByteArray& data1,
                            QByteArray& data2,
                            QByteArray& data3,
                            int       width,
                            quint64   startpoly,
                            quint64   endpoly,
                            quint64   initval,
                            quint64   xorval,
                            bool      refin,
                            bool      refout)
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
  ui_->cfResultComboBox->clear();
  ui_->cfResultWidthValueLineEdit->clear();
  ui_->cfResultInitValueLineEdit->clear();
  ui_->cfResultPolyValueLineEdit->clear();
  ui_->cfResultXorOutValueLineEdit->clear();
  ui_->cfResultRefinValueLineEdit->clear();
  ui_->cfResultRefoutValueLineEdit->clear();
  ui_->cfResultCheckValueLineEdit->clear();
}


bool
MainWindow::cfValidateDataCrc(const QByteArray& data, const int width, const int dataid)
{
  // check if data is valid
  quint64 crcMask   = GEN_MASK64(width);
  quint64 crcVal    = utils::extractCrcValue(data, width);
  int     crcBytes  = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crcStr    = data.right(crcBytes).toHex().toUpper();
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


void
MainWindow::runCrcSearchPolyThreads(const PolySearchParam& search_param)
{
  LOG_ENTER();

  auto total_solvers = cfTab_.solvers().size();

  for (int i = 0; i < total_solvers; i++)
  {
    CrcSolver *solver = cfTab_.solvers()[i];

    solver->setId(i);
    solver->setTag((total_solvers << 8) | i);
    solver->setPolySearchParam(search_param);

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
  if ((cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_PAUSED)
      || (cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_WORKING))
  {
    return;
  }

  ui_->cfInputData1PlainTextEdit->clear();
  ui_->cfInputData2PlainTextEdit->clear();
  ui_->cfInputData3PlainTextEdit->clear();

  ui_->cfWidthValueComboBox->setCurrentIndex(0);
  ui_->cfPolyStartValueLineEdit->clear();
  ui_->cfPolyEndValueLineEdit->clear();
  ui_->cfInitValueLineEdit->clear();
  ui_->cfXorOutValueLineEdit->clear();
  ui_->cfRefinCheckBox->setChecked(false);
  ui_->cfRefoutCheckBox->setChecked(false);

  ui_->cfResultComboBox->clear();
  ui_->cfResultWidthValueLineEdit->clear();
  ui_->cfResultInitValueLineEdit->clear();
  ui_->cfResultXorOutValueLineEdit->clear();
  ui_->cfResultPolyValueLineEdit->clear();
  ui_->cfResultRefinValueLineEdit->clear();
  ui_->cfResultRefoutValueLineEdit->clear();
  on_cfWidthValueComboBox_currentIndexChanged(0);
}   // MainWindow::on_cfResetPushButton_clicked


void
MainWindow::on_cfWidthValueComboBox_currentIndexChanged(int index)
{
  Q_UNUSED(index);

  bool ok    = false;
  int  width = ui_->cfWidthValueComboBox->currentText().toInt(&ok, 10);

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

  for (const auto& t: cfTab_.threads())
  {
    if (t
        && t->isRunning())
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
  auto data1 = QByteArray::fromHex(ui_->cfInputData1PlainTextEdit->toPlainText().toStdString().c_str());
  auto data2 = QByteArray::fromHex(ui_->cfInputData2PlainTextEdit->toPlainText().toStdString().c_str());
  auto data3 = QByteArray::fromHex(ui_->cfInputData3PlainTextEdit->toPlainText().toStdString().c_str());

  ui_->cfInputData1PlainTextEdit->setPlainText(data1.toHex(' ').toUpper());
  cfTab_.setData1Bytes(data1);
  ui_->cfInputData2PlainTextEdit->setPlainText(data2.toHex(' ').toUpper());
  cfTab_.setData2Bytes(data2);
  ui_->cfInputData3PlainTextEdit->setPlainText(data3.toHex(' ').toUpper());
  cfTab_.setData3Bytes(data3);
}


void
MainWindow::cfAdjustPolyStartEnd()
{
  quint64 startval = cfTab_.crcPolyStart();
  quint64 endval   = cfTab_.crcPolyEnd();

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
  if (cfTab_.searchPolyOnly())
  {
    return cfValidateSearchPolyInputData();
  }

  return cfValidateSearchCrcInputData();
}


bool
MainWindow::cfValidateSearchPolyInputData()
{
  auto minbytes = (cfTab_.crcWidth() + CHAR_BIT - 1) / CHAR_BIT + 1;
  auto l1       = cfTab_.data1Bytes().size();
  auto l2       = cfTab_.data2Bytes().size();

  if ((l1 == 0)
      || (l2 == 0))
  {
    return false;
  }

  // to search for a poly, need two data sets have same length
  if ((l1 <= minbytes)
      || (l2 <= minbytes)
      || (l1 != l2))
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("No enough data for seaching CRC Algorithms:\n"
                                     "To search for polynominal, make sure both data sets:\n"
                                     "1. Have same length\n" "2. Have no less than %1 bytes").arg(minbytes)));
    return false;
  }

  // check if data is valid
  if (!cfValidateDataCrc(cfTab_.data1Bytes(), cfTab_.crcWidth(), 1)
      || !cfValidateDataCrc(cfTab_.data2Bytes(), cfTab_.crcWidth(), 2))
  {
    return false;
  }

  // if same data, diff crc, return false
  if (!cfValidateSameLenData(cfTab_.data1Bytes(), cfTab_.data2Bytes(), cfTab_.crcWidth(), 1, 2))
  {
    return false;
  }

  return true;
}


bool
MainWindow::cfValidateSearchCrcInputData()
{
  auto minbytes = (cfTab_.crcWidth() + CHAR_BIT - 1) / CHAR_BIT + 1;
  auto l1       = cfTab_.data1Bytes().size();
  auto l2       = cfTab_.data2Bytes().size();
  auto l3       = cfTab_.data3Bytes().size();

  if ((l1 == 0)
      || (l2 == 0)
      || (l3 == 0))
  {
    return false;
  }

  if (((l1 < minbytes)
       || (l2 < minbytes)
       || (l3 < minbytes))
      || !(((l1 == l2)
            && (l1 != l3))
           || ((l1 == l3)
               && (l1 != l2))
           || ((l2 == l3)
               && (l2 != l1))))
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

  return true;
}


void
MainWindow::cfUpdateSearchParam()
{
  if (cfTab_.searchPolyOnly())
  {
    cfTab_.updatePolySearchParam();
    return;
  }

  cfTab_.updateCrcSearchParam();
}


void
MainWindow::on_cfResultComboBox_currentTextChanged(const QString &arg1)
{
  for (int i = 0; i < cfResults_.size(); i++)
  {
    CrcInputParams param = cfResults_[i];

    if (param.name.contains(arg1, Qt::CaseInsensitive))
    {
      ui_->cfResultWidthValueLineEdit->setText(QString::number(param.width, 10));
      ui_->cfResultPolyValueLineEdit->setText(QString::number(param.poly, 16).toUpper());
      ui_->cfResultInitValueLineEdit->setText(QString::number(param.init, 16).toUpper());
      ui_->cfResultInitValueLineEdit->setText(QString::number(param.xorout, 16).toUpper());
      ui_->cfResultRefinValueLineEdit->setText(param.refin ? "True" : "False");
      ui_->cfResultRefoutValueLineEdit->setText(param.refout ? "True" : "False");
      return;
    }
  }
}
