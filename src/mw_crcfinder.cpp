#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <memory>
#include <cstdint>
#include <algorithm>
#include <QWidget>
#include <QValidator>
#include <QRegExp>
#include <QMessageBox>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QFuture>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QEvent>
#include <QDesktopWidget>
#include <QSizePolicy>
#include <QDesktopServices>

#include "settingkeys.h"
#include "version.h"
#include "stylesheet.h"
#include "tooltips.h"
#include "crc_utils.h"
#include "logger.h"
#include "constants.h"


void
MainWindow::on_crcFinderWidthValueComboBox_currentIndexChanged(const QString &arg1)
{
  bool ok;
  int  width = arg1.toInt(&ok, 10);

  if (ok)
  {
    crcFinderTab_.setWidthVal(static_cast<quint8>(width));
  }
}


void
MainWindow::on_crcFinderStartPushButton_clicked()
{
  if (crcFinderTab_.state() == CrcSolverState::kSTATE_WORKING)
  {
    // send out signal to pause current solver

    return;
  }

  if (crcFinderTab_.state() == CrcSolverState::kSTATE_PAUSED)
  {
    // send out signal to resume current solver

    return;
  }

  if (crcFinderTab_.state() != CrcSolverState::kSTATE_READY)
  {
    return;
  }

  // check width is valid
  if (!crcFinderValidateWidthStr(ui_->crcFinderWidthValueComboBox->currentText()))
  {
    return;
  }

  if (!crcFinderValidatePolyStr(ui_->crcFinderPolyStartValueLineEdit->text(), 1, crcFinderTab_.widthVal()))
  {
    return;
  }

  if (!crcFinderValidatePolyStr(ui_->crcFinderPolyEndValueLineEdit->text(), 0, crcFinderTab_.widthVal()))
  {
    return;
  }

  if (!crcFinderValidateInitFinalStr(ui_->crcFinderInitValueLineEdit->text(), 1, crcFinderTab_.widthVal()))
  {
    return;
  }

  if (!crcFinderValidateInitFinalStr(ui_->crcFinderXorOutValueLineEdit->text(), 0, crcFinderTab_.widthVal()))
  {
    return;
  }

  // adjust the start/end value in right order
  quint64 startval = crcFinderTab_.polyStartVal();
  quint64 endval   = crcFinderTab_.polyEndVal();

  if (startval > endval)
  {
    ui_->crcFinderPolyEndValueLineEdit->setText(QString::number(startval, 16).toUpper());
    crcFinderTab_.setPolyEndVal(startval);

    ui_->crcFinderPolyStartValueLineEdit->setText(QString::number(endval, 16).toUpper());
    crcFinderTab_.setPolyStartVal(endval);
  }

  // reform the input hex string
  quint8     width = crcFinderTab_.widthVal();
  QByteArray data1 = QByteArray::fromHex(ui_->crcFinderInputData1PlainTextEdit->toPlainText().toStdString().c_str());

  crcFinderTab_.setData1Val(data1);

  QByteArray data2 = QByteArray::fromHex(ui_->crcFinderInputData2PlainTextEdit->toPlainText().toStdString().c_str());

  crcFinderTab_.setData2Val(data2);

  QByteArray data3 = QByteArray::fromHex(ui_->crcFinderInputData3PlainTextEdit->toPlainText().toStdString().c_str());

  crcFinderTab_.setData3Val(data3);

  int minbytes = (crcFinderTab_.widthVal() + CHAR_BIT - 1) / CHAR_BIT + 1;
  int l1       = data1.size();
  int l2       = data2.size();
  int l3       = data3.size();

  ui_->crcFinderInputData1PlainTextEdit->setPlainText(data1.toHex(' ').toUpper());
  crcFinderTab_.setData1Val(data1);

  ui_->crcFinderInputData2PlainTextEdit->setPlainText(data2.toHex(' ').toUpper());
  crcFinderTab_.setData1Val(data2);

  ui_->crcFinderInputData3PlainTextEdit->setPlainText(data3.toHex(' ').toUpper());
  crcFinderTab_.setData1Val(data3);

  if (crcFinderTab_.searchPolyOnly())
  {
    if (  (l1 == 0)
       || (l2 == 0))
    {
      return;
    }

    // to search for a poly, need two data sets have same length
    if (  (l1 <= minbytes)
       || (l2 <= minbytes)
       || (l1 != l2))
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("No enough data for seaching CRC Algorithms:\n"
                                       "To search for polynominal, make sure both data sets:\n" "1. Have same length\n"
                                       "2. Have no less than %1 bytes").arg(minbytes)));
      return;
    }

    // check if data is valid
    if (  !crcFinderValidateInputData(data1, width, 1)
       || !crcFinderValidateInputData(data2, width, 2))
    {
      return;
    }

    if (!crcFinderValidateSameLenData(data1, data2, width, 1, 2))
    {
      return;
    }

    // it seems everything is ok now, clear previous results
    clearCrcFinderResultFields();

    // start the search process
    bool refin  = ui_->crcFinderRefinCheckBox->isChecked() ? true : false;
    bool refout = ui_->crcFinderRefoutCheckBox->isChecked() ? true : false;
    crcFinderTab_.setState(CrcSolverState::kSTATE_WORKING);
    runCrcSearchPolyThreads(data1,
                            data2,
                            crcFinderTab_.widthVal(),
                            crcFinderTab_.polyStartVal(),
                            crcFinderTab_.polyEndVal(),
                            refin,
                            refout);
  }
  else
  {
    if (  (l1 == 0)
       || (l2 == 0)
       || (l3 == 0))
    {
      return;
    }

    if (  (  (l1 < minbytes)
          || (l2 < minbytes)
          || (l3 < minbytes))
       || !(  (  (l1 == l2)
              && (l1 != l3))
           || (  (l1 == l3)
              && (l1 != l2))
           || (  (l2 == l3)
              && (l2 != l1))))
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("No enough data for seaching CRC Algorithms!\n"
                                       "To search for polynominal and other parameters, please input:\n"
                                       "1. Two data sets have same length AND has no less than %1 bytes,\n"
                                       "2. The third one has different length and has no less than %1 bytes").arg(
                                      minbytes)));
      return;
    }

    // check if data is valid
    if (  !crcFinderValidateInputData(data1, width, 1)
       || !crcFinderValidateInputData(data2, width, 2)
       || !crcFinderValidateInputData(data3, width, 3))
    {
      return;
    }

    // start the search process
    bool refin  = ui_->crcFinderRefinCheckBox->isChecked() ? true : false;
    bool refout = ui_->crcFinderRefoutCheckBox->isChecked() ? true : false;
    crcFinderTab_.setState(CrcSolverState::kSTATE_WORKING);

    if (l1 == l2)
    {
      if (!crcFinderValidateSameLenData(data1, data2, width, 1, 2))
      {
        return;
      }

      // it seems everything is ok now, clear previous results
      clearCrcFinderResultFields();
      runCrcSearchParamsThreads(data1,
                                data2,
                                data3,
                                crcFinderTab_.widthVal(),
                                crcFinderTab_.polyStartVal(),
                                crcFinderTab_.polyEndVal(),
                                crcFinderTab_.initVal(),
                                crcFinderTab_.xorVal(),
                                refin,
                                refout);
    }
    else if (l1 == l3)
    {
      if (!crcFinderValidateSameLenData(data1, data3, width, 1, 3))
      {
        return;
      }

      // it seems everything is ok now, clear previous results
      clearCrcFinderResultFields();
      runCrcSearchParamsThreads(data1,
                                data3,
                                data2,
                                crcFinderTab_.widthVal(),
                                crcFinderTab_.polyStartVal(),
                                crcFinderTab_.polyEndVal(),
                                crcFinderTab_.initVal(),
                                crcFinderTab_.xorVal(),
                                refin,
                                refout);
    }
    else if (l2 == l3)
    {
      if (!crcFinderValidateSameLenData(data2, data3, width, 2, 3))
      {
        return;
      }

      // it seems everything is ok now, clear previous results
      clearCrcFinderResultFields();
      runCrcSearchParamsThreads(data2,
                                data3,
                                data1,
                                crcFinderTab_.widthVal(),
                                crcFinderTab_.polyStartVal(),
                                crcFinderTab_.polyEndVal(),
                                crcFinderTab_.initVal(),
                                crcFinderTab_.xorVal(),
                                refin,
                                refout);
    }
  }
} // MainWindow::on_crcFinderStartPushButton_clicked


void
MainWindow::on_crcFinderSaveResultsPushButton_clicked()
{
  ui_->crcFinderInputData1PlainTextEdit->clear();
  ui_->crcFinderInputData2PlainTextEdit->clear();
  ui_->crcFinderInputData3PlainTextEdit->clear();
  ui_->crcFinderPolyStartValueLineEdit->clear();
  ui_->crcFinderPolyEndValueLineEdit->clear();
  ui_->crcFinderInitValueLineEdit->clear();
  ui_->crcFinderXorOutValueLineEdit->clear();
}


void
MainWindow::on_crcFinderSearchPolyRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui_->crcFinderInputData3PlainTextEdit->clear();
    // hide data3 input box and XorIn/XorOut field
    ui_->crcFinderInputData3PlainTextEdit->hide();
    ui_->crcFinderData3Line->hide();
    ui_->crcFinderData3Label->hide();

    ui_->crcFinderInitValueLineEdit->hide();
    ui_->crcFinderInitValueLabel->hide();

    ui_->crcFinderXorOutValueLineEdit->hide();
    ui_->crcFinderXorOutValueLabel->hide();

    ui_->crcFinderResultInitValueLineEdit->hide();
    ui_->crcFinderResultInitValueLabel->hide();

    ui_->crcFinderResultXorOutValueLineEdit->hide();
    ui_->crcFinderResultXorOutValueLabel->hide();

    crcFinderTab_.setSearchPolyOnly(true);
  }
} // MainWindow::on_crcFinderSearchPolyRadioButton_toggled


void
MainWindow::on_crcFinderSearchCompleted(int tag)
{
  // m_crcFinderMutex.tryLock();
  int mid   = tag & 0xFF;
  int total = tag >> 8;

  if (  (mid >= 0)
     && (mid < total))
  {
    crcFinderThreads_[mid]->quit();
    crcFinderThreads_[mid]->wait();

    crcFinderThreadsStatus_ &= (~(1 << mid));
    LOG_INFO("m_crcFinderSearchTasksStatus = 0x%02x, my id = %02d", crcFinderThreadsStatus_, mid);

    if (crcFinderThreadsStatus_ == 0)
    {
      ui_->crcFinderStartPushButton->setText(tr("Start"));

      if (m_crcFinderShowResultsDialog)
      {
        QString msg = QString(tr("Search Completed.\nFind %1 matched CRC model(s)")).arg(crcFinderResults_.size());
        QMessageBox::information(this, QCoreApplication::applicationName(), msg);
      }

      crcFinderTab_.setState(CrcSolverState::kSTATE_READY);
    }
  }
  else
  {
    LOG_ERROR("invalid tag: %x", tag);
  }

  // m_crcFinderMutex.unlock();
} // MainWindow::on_crcFinderSearchCompleted


void
MainWindow::on_crcFinderSearchParamsDone(int tag)
{
  UNUSED_VAR(tag);
}


void
MainWindow::on_crcFinderSearchPolyNewPoly(CrcParams param)
{
  LOG_INFO("%s: received signal poly: %llX,", __FUNCTION__, param.poly);

  for (int i = 0; i < crcFinderResults_.size(); i++)
  {
    if (  (param.width == crcFinderResults_[i].width)
       && (param.refin == crcFinderResults_[i].refin)
       && (param.refout == crcFinderResults_[i].refout)
       && (param.poly_h == crcFinderResults_[i].poly_h)
       && (param.poly == crcFinderResults_[i].poly))
    {
      return;
    }
  }

  crcFinderResults_.push_back(param);
  ui_->crcFinderResultComboBox->addItem(param.name);
  ui_->crcFinderResultComboBox->setCurrentText(param.name);
}


void
MainWindow::on_crcFinderSearchParamsNewParam(CrcParams param)
{
  LOG_INFO("%s: received signal model.width: %d, model.poly: %llX", __FUNCTION__, param.width, param.poly);
}


void
MainWindow::crcFinderSearchThreadsFinished()
{
  QObject *obj = QObject::sender();
  QThread *t   = dynamic_cast<QThread *>(obj);

  t->quit();
  t->wait();
}


void
MainWindow::on_crcFinderShowStatusPushButton_clicked()
{
  CrcSolver *solver = crcFinderSolvers_[0];
  QThread   *thread = crcFinderThreads_[0];

  if (  thread
     && thread->isRunning()
     && solver
     && (  (crcFinderTab_.state() == CrcSolverState::kSTATE_PAUSED)
        || (crcFinderTab_.state() == CrcSolverState::kSTATE_WORKING)))
  {
    WorkInProgressDialog *wipdialog = new (std::nothrow) WorkInProgressDialog(this);
    // need refactor this piece into a function

    if (wipdialog)
    {
      wipdialog->setAttribute(Qt::WA_DeleteOnClose);
      wipdialog->setWindowTitle("Searching for polynominal");
      connect(solver,
              &CrcSolver::updateWipGuiInfoSig,
              wipdialog,
              &WorkInProgressDialog::on_updateGuiInfo,
              Qt::UniqueConnection);

      connect(wipdialog,
              &WorkInProgressDialog::wipStopPushButtonClicked,
              this,
              &MainWindow::on_crcWipStopPushButtonClicked,
              Qt::UniqueConnection);

      connect(wipdialog,
              &WorkInProgressDialog::wipPausePushButtonClicked,
              this,
              &MainWindow::on_crcWipPausePushButtonClicked,
              Qt::UniqueConnection);

      connect(wipdialog,
              &WorkInProgressDialog::wipBackgroundPushButtonClicked,
              this,
              &MainWindow::crcWipBackgroundPushButtonClicked,
              Qt::UniqueConnection);

      connect(wipdialog, &WorkInProgressDialog::wipStopPushButtonClicked, wipdialog, &WorkInProgressDialog::close);
      wipdialog->on_updateGuiInfo("Searching for polynonimal ...",
                                  "waitting for update",
                                  0.0,
                                  "00:00:00",
                                  "00:00:00",
                                  "00:00:00",
                                  crcFinderTab_.state());
      wipdialog->showNormal();
      wipdialog->raise();
      wipdialog->activateWindow();
    }
  }
  else
  {
    QMessageBox::information(this,
                             QCoreApplication::applicationName(),
                             tr("Currently there is no searching task running."));
    return;
  }
} // MainWindow::on_crcFinderShowStatusPushButton_clicked


void
MainWindow::on_crcFinderResultComboBox_currentIndexChanged(const QString &arg1)
{
  for (int i = 0; i < crcFinderResults_.size(); i++)
  {
    CrcParams param = crcFinderResults_[i];

    if (param.name.contains(arg1, Qt::CaseInsensitive))
    {
      ui_->crcFinderResultWidthValueLineEdit->setText(QString::number(param.width, 10));
      ui_->crcFinderResultPolyValueLineEdit->setText(QString::number(param.poly, 16).toUpper());
      ui_->crcFinderResultInitValueLineEdit->setText(QString::number(param.init, 16).toUpper());
      ui_->crcFinderResultInitValueLineEdit->setText(QString::number(param.xorout, 16).toUpper());
      ui_->crcFinderResultRefinValueLineEdit->setText(param.refin ? "True" : "False");
      ui_->crcFinderResultRefoutValueLineEdit->setText(param.refout ? "True" : "False");
      return;
    }
  }
}


void
MainWindow::on_crcWipStopPushButtonClicked()
{
  for (int i = 0; i < crcFinderThreads_.size(); i++)
  {
    if (crcFinderThreads_[i]->isRunning())
    {
      crcFinderThreads_[i]->requestInterruption();
    }
  }
}


void
MainWindow::on_crcWipPausePushButtonClicked(bool paused)
{
  if (paused)
  {
    crcFinderTab_.setState(CrcSolverState::kSTATE_PAUSED);
  }
  else
  {
    crcFinderTab_.setState(CrcSolverState::kSTATE_WORKING);
  }

  emit pauseCrcPolySearchSig(paused);

  LOG_INFO("emit pauseCrcPolySearch(%d)", paused);
}


void
MainWindow::crcWipBackgroundPushButtonClicked()
{
}


bool
MainWindow::crcFinderValidateWidthStr(const QString &widthstr)
{
  ErrorCode status = crcFinderTab_.validateWidthStr(widthstr);

  if (status != ErrorCode::kERROR_NO_ERROR)
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          tr("CRC width input '%1' is invalid:\n%2").arg(widthstr).arg(ErrorCodeString(status)));
    return false;
  }

  return true;
}


void
MainWindow::crcFinderConfirmStopSearch()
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
  for (auto &thread: crcFinderThreads_)
  {
    if (  thread
       && thread->isRunning())
    {
      thread->requestInterruption();
    }
    else
    {
      LOG_INFO("thread is not running....");
    }
  }
} // MainWindow::crcFinderConfirmStopSearch


bool
MainWindow::crcFinderValidatePolyStr(const QString &polystr, bool start, int width)
{
  bool    res     = true;
  quint64 crcmask = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
  uint    dec     = polystr.toUInt(nullptr, 10);

  if (  polystr.isEmpty()
     || (dec == 0))
  {
    if (start)
    {
      ui_->crcFinderPolyStartValueLineEdit->setText(QString::number(1, 16).toUpper());
      crcFinderTab_.setPolyStartVal(1);
      res = true;
    }
    else
    {
      ui_->crcFinderPolyEndValueLineEdit->setText(QString::number(crcmask, 16).toUpper());
      crcFinderTab_.setPolyEndVal(crcmask);
      res = true;
    }
  }
  else
  {
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    if (start)
    {
      status = crcFinderTab_.validateStartPolyStr(polystr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui_->crcFinderPolyStartValueLineEdit->setText(QString::number(crcFinderTab_.polyStartVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
                QMessageBox::critical(this,
                                      QCoreApplication::applicationName(),
                                      QString(tr("Poly search start value '%1' is invalid:\n%2"))
                                          .arg(polystr)
                                          .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
    else
    {
      status = crcFinderTab_.validateEndPolyStr(polystr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui_->crcFinderPolyEndValueLineEdit->setText(QString::number(crcFinderTab_.polyEndVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
                QMessageBox::critical(this,
                                      QCoreApplication::applicationName(),
                                      QString(tr("Poly search end value '%1' is invalid:\n%2"))
                                          .arg(polystr)
                                          .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
  }

  return res;
} // MainWindow::crcFinderValidatePolyStr


bool
MainWindow::crcFinderValidateInitFinalStr(const QString &inputstr, bool init, int width)
{
  bool res = true;

  if (inputstr.isEmpty())
  {
    if (init)
    {
      ui_->crcFinderInitValueLineEdit->setText(QString::number(0, 16).toUpper());
      crcFinderTab_.setInitVal(0);
      res = true;
    }
    else
    {
      ui_->crcFinderXorOutValueLineEdit->setText(QString::number(0, 16).toUpper());
      crcFinderTab_.setXorVal(0);
      res = true;
    }
  }
  else
  {
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    if (init)
    {
      status = crcFinderTab_.validateInitStr(inputstr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui_->crcFinderInitValueLineEdit->setText(QString::number(crcFinderTab_.initVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
                QMessageBox::critical(this,
                                      QCoreApplication::applicationName(),
                                      QString(tr("Xor Initial Value '%1' is invalid:\n%2"))
                                        .arg(inputstr)
                                        .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
    else
    {
      status = crcFinderTab_.validateXorOutStr(inputstr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui_->crcFinderXorOutValueLineEdit->setText(QString::number(crcFinderTab_.xorVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
                QMessageBox::critical(this,
                                      QCoreApplication::applicationName(),
                                      QString(tr("XorOut Value '%1' is invalid:\n%2"))
                                          .arg(inputstr)
                                          .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
  }

  return res;
} // MainWindow::crcFinderValidateInitFinalStr


bool
MainWindow::crcFinderValidateSameLenData(QByteArray &data1, QByteArray &data2, int width, int id1, int id2)
{
  if (data1 == data2)
  {
    // INDENT_DISABLE
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("The same data found in data-%1 and data-%2\n"
                                         "Please input different data sets with same length.")
                                          .arg(QString::number(id1, 10), QString::number(id2, 10))));
    // INDENT_ENABLE
    return false;
  }

  int     crc1bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc1str   = data1.left(data1.size() - crc1bytes).toHex().toUpper();
  QString crc1hex   = data1.right(crc1bytes).toHex().toUpper();
  int     crc2bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc2str   = data2.left(data2.size() - crc2bytes).toHex().toUpper();
  QString crc2hex   = data2.right(crc2bytes).toHex().toUpper();

  if (sameDataDiffCrc(data1, data2, width))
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
} // MainWindow::crcFinderValidateSameLenData


void
MainWindow::createCrcSearchThreads()
{
}


void
MainWindow::destroyCrcSearchThreads()
{
}


bool
MainWindow::sameDataDiffCrc(QByteArray &data1, QByteArray &data2, int bits)
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  int     crcbytes  = (bits + CHAR_BIT - 1) / CHAR_BIT;
  int     databytes = data1.size();
  quint64 crc1      = utils::extractCrcValue(data1, bits);
  quint64 crc2      = utils::extractCrcValue(data2, bits);

  return (data1.left(databytes - crcbytes) == data2.left(databytes - crcbytes))
         && (crc1 != crc2);
}


bool
MainWindow::diffDataSameCrc(QByteArray &data1, QByteArray &data2, int bits)
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  int     crcbytes  = (bits + CHAR_BIT - 1) / CHAR_BIT;
  int     databytes = data1.size();
  quint64 crc1      = utils::extractCrcValue(data1, bits);
  quint64 crc2      = utils::extractCrcValue(data2, bits);

  return (data1.left(databytes - crcbytes) != data2.left(databytes - crcbytes))
         && (crc1 == crc2);
}


void
MainWindow::searchPolyOnly(QByteArray &data1,
                           QByteArray &data2,
                           int        width,
                           quint64    startpoly,
                           quint64    endpoly,
                           bool       refin,
                           bool       refout)
{
  Q_UNUSED(data1) Q_UNUSED(data2) Q_UNUSED(width) Q_UNUSED(startpoly) Q_UNUSED(endpoly) Q_UNUSED(refin) Q_UNUSED(refout)
}


void
MainWindow::searchCrcParams(QByteArray &data1,
                            QByteArray &data2,
                            QByteArray &data3,
                            int        width,
                            quint64    startpoly,
                            quint64    endpoly,
                            quint64    initval,
                            quint64    xorval,
                            bool       refin,
                            bool       refout)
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
  crcFinderResults_.clear();
  ui_->crcFinderResultComboBox->clear();
  ui_->crcFinderResultWidthValueLineEdit->clear();
  ui_->crcFinderResultInitValueLineEdit->clear();
  ui_->crcFinderResultPolyValueLineEdit->clear();
  ui_->crcFinderResultXorOutValueLineEdit->clear();
  ui_->crcFinderResultRefinValueLineEdit->clear();
  ui_->crcFinderResultRefoutValueLineEdit->clear();
  ui_->crcFinderResultCheckValueLineEdit->clear();
}


bool
MainWindow::crcFinderValidateInputData(QByteArray &data, const int &width, const int &dataid)
{
  // check if data is valid
  quint64 crcMask  = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
  quint64 crcVal   = utils::extractCrcValue(data, width);
  int     crcBytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  // QString crcStr    = QString("%1").arg(crcVal, crcBytes * 2, 16, QChar('0')).toUpper();
  QString crcStr    = data.right(crcBytes).toHex().toUpper();
  QString crcHexStr = data.right(crcBytes).toHex(' ').toUpper();     // QByteArray(data.data() + data.size() - crcBytes, crcBytes).toHex(' ').toUpper();

  if (crcVal != (crcVal & crcMask))
  {
    /*INDENT_DISABLE*/
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("CRC value 0x%1 ( %2 ) defined in the last %3 bytes of data-%4 is out of range (%5 bits)"))
                                  .arg(crcStr, crcHexStr, QString::number(crcBytes, 10), QString::number(dataid, 10), QString::number(width, 10)));
    /*INDENT_ENABLE*/

    return false;
  }

  return true;
} // MainWindow::crcFinderValidateInputData


void
MainWindow::runCrcSearchPolyThreads(const QByteArray &data1,
                                    const QByteArray &data2,
                                    const int        width,
                                    const quint64    polystart,
                                    const quint64    polyend,
                                    const bool       refin,
                                    const bool       refout)
{
  int total = crcFinderSolvers_.size();

  for (int i = 0; i < total; i++)
  {
    CrcSolver *solver = crcFinderSolvers_[i];
    solver->setId(i);
    QThread   *thread = crcFinderThreads_[i];
    thread->setObjectName(QString("polysearchthread%1").arg(i));
    solver->moveToThread(thread);
    thread->start();
    crcFinderThreadsStatus_ |= (1 << i);
    connect(this, &MainWindow::startCrcSearchPolySig, solver, &CrcSolver::on_startCrcPolySearch, Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::crcFinderSearchCompletedSig,
            this,
            &MainWindow::on_crcFinderSearchCompleted,
            Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::crcFinderSearchPolyNewPolySig,
            this,
            &MainWindow::on_crcFinderSearchPolyNewPoly,
            Qt::UniqueConnection);
    connect(this, &MainWindow::pauseCrcPolySearchSig, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
    connect(thread, &QThread::finished, this, &MainWindow::crcFinderSearchThreadsFinished, Qt::UniqueConnection);

    if (i == 0)
    {
      connect(solver, &CrcSolver::updateStatusBarMsgSig, this, &MainWindow::on_updateStatusBarMessage);
      WorkInProgressDialog *wipdialog = new (std::nothrow) WorkInProgressDialog(this);

      // need refactor this piece into a function
      if (wipdialog)
      {
        wipdialog->setType(wipDialogType::kWIP_DIALOG_CRC_POLY_SEARCH);
        wipdialog->setWindowTitle("Searching for polynominal");
        wipdialog->setAttribute(Qt::WA_DeleteOnClose, true);
        connect(solver,
                &CrcSolver::updateWipGuiInfoSig,
                wipdialog,
                &WorkInProgressDialog::on_updateGuiInfo,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipStopPushButtonClicked,
                this,
                &MainWindow::on_crcWipStopPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipPausePushButtonClicked,
                this,
                &MainWindow::on_crcWipPausePushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipBackgroundPushButtonClicked,
                this,
                &MainWindow::crcWipBackgroundPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog, &WorkInProgressDialog::wipStopPushButtonClicked, wipdialog, &WorkInProgressDialog::close);
        wipdialog->showNormal();
        wipdialog->raise();
        wipdialog->activateWindow();
      }
    }

    int  tag = (total << 8) | i;
    emit startCrcSearchPolySig(data1, data2, width, polystart, polyend, refin, refout, tag);
    ui_->crcFinderStartPushButton->setText("Pause");
    crcFinderTab_.setState(CrcSolverState::kSTATE_WORKING);
  }
} // MainWindow::runCrcSearchPolyThreads


void
MainWindow::runCrcSearchParamsThreads(const QByteArray &data1,
                                      const QByteArray &data2,
                                      const QByteArray &data3,
                                      const int        width,
                                      const quint64    polystart,
                                      const quint64    polyend,
                                      const quint64    init,
                                      const quint64    xorout,
                                      const bool       refin,
                                      const bool       refout)
{
  int total = crcFinderSolvers_.size();

  for (int i = 0; i < total; i++)
  {
    CrcSolver *solver = crcFinderSolvers_[i];
    solver->setId(i);
    QThread   *t = crcFinderThreads_[i];
    t->setObjectName(QString("polysearchthread%1").arg(i));
    solver->moveToThread(t);
    t->start();
    crcFinderThreadsStatus_ |= (1 << i);
    connect(this,
            &MainWindow::startCrcSearchParamsSig,
            solver,
            &CrcSolver::on_startCrcParamsSearch,
            Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::crcFinderSearchParamsDoneSig,
            this,
            &MainWindow::on_crcFinderSearchCompleted,
            Qt::UniqueConnection);

    connect(solver,
            &CrcSolver::crcFinderSearchParamsNewParamSig,
            this,
            &MainWindow::on_crcFinderSearchParamsNewParam,
            Qt::UniqueConnection);

    connect(this, &MainWindow::pauseCrcPolySearchSig, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
    connect(t, &QThread::finished, this, &MainWindow::crcFinderSearchThreadsFinished, Qt::UniqueConnection);

    if (i == 0)
    {
      // connect(solver, &CrcSolver::progressBarUpdated, this, &MainWindow::on_progressUpdated, Qt::UniqueConnection);
      connect(solver, &CrcSolver::updateStatusBarMsgSig, this, &MainWindow::on_updateStatusBarMessage);
      WorkInProgressDialog *wipdialog = new (std::nothrow) WorkInProgressDialog(this);

      // need refactor this piece into a function

      if (wipdialog)
      {
        wipdialog->setType(wipDialogType::kWIP_DIALOG_CRC_POLY_SEARCH);
        wipdialog->setWindowTitle("Searching for CRC Models");
        wipdialog->setAttribute(Qt::WA_DeleteOnClose, true);
        connect(solver,
                &CrcSolver::updateWipGuiInfoSig,
                wipdialog,
                &WorkInProgressDialog::on_updateGuiInfo,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipStopPushButtonClicked,
                this,
                &MainWindow::on_crcWipStopPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipPausePushButtonClicked,
                this,
                &MainWindow::on_crcWipPausePushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipBackgroundPushButtonClicked,
                this,
                &MainWindow::crcWipBackgroundPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog, &WorkInProgressDialog::wipStopPushButtonClicked, wipdialog, &WorkInProgressDialog::close);
        wipdialog->showNormal();
        wipdialog->raise();
        wipdialog->activateWindow();
      }
    }

    int  tag = (total << 8) | i;
    emit startCrcSearchParamsSig(data1, data2, data3, width, polystart, polyend, init, xorout, refin, refout, tag);
    crcFinderTab_.setState(CrcSolverState::kSTATE_WORKING);
  }
} // MainWindow::runCrcSearchParamsThreads


void
MainWindow::on_crcFinderResetPushButton_clicked()
{
  ui_->crcFinderInputData1PlainTextEdit->clear();
  ui_->crcFinderInputData2PlainTextEdit->clear();
  ui_->crcFinderInputData3PlainTextEdit->clear();

  ui_->crcFinderWidthValueComboBox->setCurrentIndex(0);
  ui_->crcFinderPolyStartValueLineEdit->clear();
  ui_->crcFinderPolyEndValueLineEdit->clear();
  ui_->crcFinderInitValueLineEdit->clear();
  ui_->crcFinderXorOutValueLineEdit->clear();
  ui_->crcFinderRefinCheckBox->setChecked(false);
  ui_->crcFinderRefoutCheckBox->setChecked(false);

  ui_->crcFinderResultComboBox->clear();
  ui_->crcFinderResultWidthValueLineEdit->clear();
  ui_->crcFinderResultInitValueLineEdit->clear();
  ui_->crcFinderResultXorOutValueLineEdit->clear();
  ui_->crcFinderResultPolyValueLineEdit->clear();
  ui_->crcFinderResultRefinValueLineEdit->clear();
  ui_->crcFinderResultRefoutValueLineEdit->clear();
  on_crcFinderWidthValueComboBox_currentIndexChanged(0);
} // MainWindow::on_crcFinderResetPushButton_clicked


void
MainWindow::on_crcFinderWidthValueComboBox_currentIndexChanged(int index)
{
  Q_UNUSED(index);
  bool ok    = false;
  int  width = ui_->crcFinderWidthValueComboBox->currentText().toInt(&ok, 10);

  if (ok)
  {
    quint64 minval = 1;
    quint64 maxval = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
    ui_->crcFinderPolyEndValueLineEdit->setText(QString::number(maxval, 16).toUpper());
    ui_->crcFinderPolyStartValueLineEdit->setText(QString::number(minval, 16).toUpper());
  }
}


void
MainWindow::on_crcFinderStopPushButton_clicked()
{
}
