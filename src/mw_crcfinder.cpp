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
MainWindow::on_cfWidthValueComboBox_currentIndexChanged(const QString& arg1)
{
    bool ok;
    int  width = arg1.toInt(&ok, 10);

    if (ok)
    {
        cfTab_.setWidthVal(static_cast<quint8>(width));
    }
}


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

    // check width is valid
    if (!cfValidateWidthStr(ui_->cfWidthValueComboBox->currentText()))
    {
        return;
    }

    if (!cfValidatePolyStr(ui_->cfPolyStartValueLineEdit->text(), 1, cfTab_.widthVal()))
    {
        return;
    }

    if (!cfValidatePolyStr(ui_->cfPolyEndValueLineEdit->text(), 0, cfTab_.widthVal()))
    {
        return;
    }

    if (!cfValidateInitFinalStr(ui_->cfInitValueLineEdit->text(), 1, cfTab_.widthVal()))
    {
        return;
    }

    if (!cfValidateInitFinalStr(ui_->cfXorOutValueLineEdit->text(), 0, cfTab_.widthVal()))
    {
        return;
    }

    // adjust the start/end value in right order
    quint64 startval = cfTab_.polyStartVal();
    quint64 endval   = cfTab_.polyEndVal();

    if (startval > endval)
    {
        ui_->cfPolyEndValueLineEdit->setText(QString::number(startval, 16).toUpper());
        cfTab_.setPolyEndVal(startval);

        ui_->cfPolyStartValueLineEdit->setText(QString::number(endval, 16).toUpper());
        cfTab_.setPolyStartVal(endval);
    }

    // reform the input hex string
    quint8     width = cfTab_.widthVal();
    QByteArray data1 = QByteArray::fromHex(ui_->cfInputData1PlainTextEdit->toPlainText().toStdString().c_str());

    cfTab_.setData1Val(data1);

    QByteArray data2 = QByteArray::fromHex(ui_->cfInputData2PlainTextEdit->toPlainText().toStdString().c_str());

    cfTab_.setData2Val(data2);

    QByteArray data3 = QByteArray::fromHex(ui_->cfInputData3PlainTextEdit->toPlainText().toStdString().c_str());

    cfTab_.setData3Val(data3);

    int minbytes = (cfTab_.widthVal() + CHAR_BIT - 1) / CHAR_BIT + 1;
    int l1       = data1.size();
    int l2       = data2.size();
    int l3       = data3.size();

    ui_->cfInputData1PlainTextEdit->setPlainText(data1.toHex(' ').toUpper());
    cfTab_.setData1Val(data1);

    ui_->cfInputData2PlainTextEdit->setPlainText(data2.toHex(' ').toUpper());
    cfTab_.setData1Val(data2);

    ui_->cfInputData3PlainTextEdit->setPlainText(data3.toHex(' ').toUpper());
    cfTab_.setData1Val(data3);

    if (cfTab_.searchPolyOnly())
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
                                             "To search for polynominal, make sure both data sets:\n"
                                             "1. Have same length\n"
                                             "2. Have no less than %1 bytes").arg(minbytes)));
            return;
        }

        // check if data is valid
        if (  !cfValidateInputData(data1, width, 1)
           || !cfValidateInputData(data2, width, 2))
        {
            return;
        }

        if (!cfValidateSameLenData(data1, data2, width, 1, 2))
        {
            return;
        }

        // it seems everything is ok now, clear previous results
        clearCrcFinderResultFields();

        // start the search process
        bool refin  = ui_->cfRefinCheckBox->isChecked() ? true : false;
        bool refout = ui_->cfRefoutCheckBox->isChecked() ? true : false;
        runCrcSearchPolyThreads(data1,
                                data2,
                                cfTab_.widthVal(),
                                cfTab_.polyStartVal(),
                                cfTab_.polyEndVal(),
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
        if (  !cfValidateInputData(data1, width, 1)
           || !cfValidateInputData(data2, width, 2)
           || !cfValidateInputData(data3, width, 3))
        {
            return;
        }

        // start the search process
        bool refin  = ui_->cfRefinCheckBox->isChecked() ? true : false;
        bool refout = ui_->cfRefoutCheckBox->isChecked() ? true : false;

        if (cfTab_.solvers().size())
        {
            cfTab_.solvers()[0]->setState(CrcSolverState::kSTATE_WORKING);
        }

        if (l1 == l2)
        {
            if (!cfValidateSameLenData(data1, data2, width, 1, 2))
            {
                return;
            }

            // it seems everything is ok now, clear previous results
            clearCrcFinderResultFields();
            runCrcSearchParamsThreads(data1,
                                      data2,
                                      data3,
                                      cfTab_.widthVal(),
                                      cfTab_.polyStartVal(),
                                      cfTab_.polyEndVal(),
                                      cfTab_.initVal(),
                                      cfTab_.xorVal(),
                                      refin,
                                      refout);
        }
        else if (l1 == l3)
        {
            if (!cfValidateSameLenData(data1, data3, width, 1, 3))
            {
                return;
            }

            // it seems everything is ok now, clear previous results
            clearCrcFinderResultFields();
            runCrcSearchParamsThreads(data1,
                                      data3,
                                      data2,
                                      cfTab_.widthVal(),
                                      cfTab_.polyStartVal(),
                                      cfTab_.polyEndVal(),
                                      cfTab_.initVal(),
                                      cfTab_.xorVal(),
                                      refin,
                                      refout);
        }
        else if (l2 == l3)
        {
            if (!cfValidateSameLenData(data2, data3, width, 2, 3))
            {
                return;
            }

            // it seems everything is ok now, clear previous results
            clearCrcFinderResultFields();
            runCrcSearchParamsThreads(data2,
                                      data3,
                                      data1,
                                      cfTab_.widthVal(),
                                      cfTab_.polyStartVal(),
                                      cfTab_.polyEndVal(),
                                      cfTab_.initVal(),
                                      cfTab_.xorVal(),
                                      refin,
                                      refout);
        }
    }
} // MainWindow::on_cfStartPushButton_clicked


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
    // m_cfMutex.tryLock();
    int mid   = tag & 0xFF;
    int total = tag >> 8;

    if (  (mid >= 0)
       && (mid < total))
    {
        cfTab_.threads()[mid]->quit();
        cfTab_.threads()[mid]->wait();

        cfThreadsStatus_ &= (~(1 << mid));
        LOG_INFO("m_cfSearchTasksStatus = 0x%02x, my id = %02d", cfThreadsStatus_, mid);

        if (cfThreadsStatus_ == 0)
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

    // m_cfMutex.unlock();
} // MainWindow::on_cfSearchCompleted


void
MainWindow::on_cfSearchParamsDone(int tag)
{
    UNUSED_VAR(tag);
}


void
MainWindow::on_cfSearchPolyNewPoly(CrcParams param)
{
    LOG_INFO("%s: received signal poly: %llX,", __FUNCTION__, param.poly);

    for (int i = 0; i < cfResults_.size(); i++)
    {
        if (  (param.width == cfResults_[i].width)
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
MainWindow::on_cfSearchParamsNewParam(CrcParams param)
{
    LOG_INFO("%s: received signal model.width: %d, model.poly: %llX", __FUNCTION__, param.width, param.poly);
}


void
MainWindow::cfSearchThreadsFinished()
{
    QObject* obj = QObject::sender();
    QThread* t   = dynamic_cast<QThread*>(obj);

    t->quit();
    t->wait();
}


void
MainWindow::on_cfShowStatusPushButton_clicked()
{
    CrcSolver* solver = cfTab_.solvers()[0];
    QThread*   thread = cfTab_.threads()[0];

    if (  thread
       && thread->isRunning()
       && solver
       && (  (solver->state() == CrcSolverState::kSTATE_PAUSED)
          || (solver->state() == CrcSolverState::kSTATE_WORKING)))
    {
        WorkInProgressDialog* wipdialog = new (std::nothrow) WorkInProgressDialog(this);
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

            connect(wipdialog,
                    &WorkInProgressDialog::wipStopPushButtonClicked,
                    wipdialog,
                    &WorkInProgressDialog::close);
            wipdialog->on_updateGuiInfo("Searching for polynonimal ...",
                                        "waitting for update",
                                        0.0,
                                        "00:00:00",
                                        "00:00:00",
                                        "00:00:00",
                                        solver->state());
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
} // MainWindow::on_cfShowStatusPushButton_clicked


void
MainWindow::on_cfResultComboBox_currentIndexChanged(const QString& arg1)
{
    for (int i = 0; i < cfResults_.size(); i++)
    {
        CrcParams param = cfResults_[i];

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


void
MainWindow::on_crcWipStopPushButtonClicked()
{
    for (auto& t: cfTab_.threads())
    {
        if (  t
           && t->isRunning())
        {
            t->requestInterruption();
        }
    }
}


void
MainWindow::on_crcWipPausePushButtonClicked(bool paused)
{
    emit pauseCrcPolySearchSig(paused);

    LOG_INFO("emit pauseCrcPolySearch(%d)", paused);
}


void
MainWindow::crcWipBackgroundPushButtonClicked()
{
}


bool
MainWindow::cfValidateWidthStr(const QString& widthstr)
{
    ErrorCode status = cfTab_.validateWidthStr(widthstr);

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
        if (  t
           && t->isRunning())
        {
            t->requestInterruption();
        }
        else
        {
            LOG_INFO("thread is not running....");
        }
    }
} // MainWindow::cfConfirmStopSearch


bool
MainWindow::cfValidatePolyStr(const QString& polystr, bool start, int width)
{
    bool    res     = true;
    quint64 crcmask = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
    uint    dec     = polystr.toUInt(nullptr, 10);

    if (  polystr.isEmpty()
       || (dec == 0))
    {
        if (start)
        {
            ui_->cfPolyStartValueLineEdit->setText(QString::number(1, 16).toUpper());
            cfTab_.setPolyStartVal(1);
            res = true;
        }
        else
        {
            ui_->cfPolyEndValueLineEdit->setText(QString::number(crcmask, 16).toUpper());
            cfTab_.setPolyEndVal(crcmask);
            res = true;
        }
    }
    else
    {
        ErrorCode status = ErrorCode::kERROR_NO_ERROR;

        if (start)
        {
            status = cfTab_.validateStartPolyStr(polystr, width);

            if (status == ErrorCode::kERROR_NO_ERROR)
            {
                ui_->cfPolyStartValueLineEdit->setText(QString::number(cfTab_.polyStartVal(), 16).toUpper());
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
            status = cfTab_.validateEndPolyStr(polystr, width);

            if (status == ErrorCode::kERROR_NO_ERROR)
            {
                ui_->cfPolyEndValueLineEdit->setText(QString::number(cfTab_.polyEndVal(), 16).toUpper());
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
} // MainWindow::cfValidatePolyStr


bool
MainWindow::cfValidateInitFinalStr(const QString& inputstr, bool init, int width)
{
    bool res = true;

    if (inputstr.isEmpty())
    {
        if (init)
        {
            ui_->cfInitValueLineEdit->setText(QString::number(0, 16).toUpper());
            cfTab_.setInitVal(0);
            res = true;
        }
        else
        {
            ui_->cfXorOutValueLineEdit->setText(QString::number(0, 16).toUpper());
            cfTab_.setXorVal(0);
            res = true;
        }
    }
    else
    {
        ErrorCode status = ErrorCode::kERROR_NO_ERROR;

        if (init)
        {
            status = cfTab_.validateInitStr(inputstr, width);

            if (status == ErrorCode::kERROR_NO_ERROR)
            {
                ui_->cfInitValueLineEdit->setText(QString::number(cfTab_.initVal(), 16).toUpper());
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
            status = cfTab_.validateXorOutStr(inputstr, width);

            if (status == ErrorCode::kERROR_NO_ERROR)
            {
                ui_->cfXorOutValueLineEdit->setText(QString::number(cfTab_.xorVal(), 16).toUpper());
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
} // MainWindow::cfValidateInitFinalStr


bool
MainWindow::cfValidateSameLenData(QByteArray& data1, QByteArray& data2, int width, int id1, int id2)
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
} // MainWindow::cfValidateSameLenData


void
MainWindow::createCrcSearchThreads()
{
}


void
MainWindow::destroyCrcSearchThreads()
{
}


bool
MainWindow::sameDataDiffCrc(QByteArray& data1, QByteArray& data2, int bits)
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
MainWindow::diffDataSameCrc(QByteArray& data1, QByteArray& data2, int bits)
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
MainWindow::cfValidateInputData(QByteArray& data, const int& width, const int& dataid)
{
    // check if data is valid
    quint64 crcMask  = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
    quint64 crcVal   = utils::extractCrcValue(data, width);
    int     crcBytes = (width + CHAR_BIT - 1) / CHAR_BIT;
    // QString crcStr    = QString("%1").arg(crcVal, crcBytes * 2, 16, QChar('0')).toUpper();
    QString crcStr    = data.right(crcBytes).toHex().toUpper();
    QString crcHexStr = data.right(crcBytes).toHex(' ').toUpper();   // QByteArray(data.data() + data.size() - crcBytes, crcBytes).toHex(' ').toUpper();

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
} // MainWindow::cfValidateInputData


void
MainWindow::runCrcSearchPolyThreads(const QByteArray& data1,
                                    const QByteArray& data2,
                                    const int         width,
                                    const quint64     polystart,
                                    const quint64     polyend,
                                    const bool        refin,
                                    const bool        refout)
{
    int total = cfTab_.solvers().size();

    for (int i = 0; i < total; i++)
    {
        CrcSolver* solver = cfTab_.solvers()[i];
        solver->setId(i);
        QThread*   thread = cfTab_.threads()[i];
        thread->setObjectName(QString("polysearchthread_%1").arg(i));
        solver->moveToThread(thread);
        cfThreadsStatus_ |= (1 << i);
        connect(this,
                &MainWindow::startCrcSearchPolySig,
                solver,
                &CrcSolver::on_startCrcPolySearch,
                Qt::UniqueConnection);
        connect(solver,
                &CrcSolver::cfSearchCompletedSig,
                this,
                &MainWindow::on_cfSearchCompleted,
                Qt::UniqueConnection);
        connect(solver,
                &CrcSolver::cfSearchPolyNewPolySig,
                this,
                &MainWindow::on_cfSearchPolyNewPoly,
                Qt::UniqueConnection);
        connect(this, &MainWindow::pauseCrcPolySearchSig, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
        connect(thread, &QThread::finished, this, &MainWindow::cfSearchThreadsFinished, Qt::UniqueConnection);
        thread->start();

        if (i == 0)
        {
            connect(solver, &CrcSolver::updateStatusBarMsgSig, this, &MainWindow::on_updateStatusBarMessage);
            WorkInProgressDialog* wipdialog = new (std::nothrow) WorkInProgressDialog(this);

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

                connect(wipdialog,
                        &WorkInProgressDialog::wipStopPushButtonClicked,
                        wipdialog,
                        &WorkInProgressDialog::close);
                wipdialog->showNormal();
                wipdialog->raise();
                wipdialog->activateWindow();
            }
        }

        int  tag = (total << 8) | i;
        emit startCrcSearchPolySig(data1, data2, width, polystart, polyend, refin, refout, tag);
        ui_->cfStartPushButton->setText("Pause");
    }
} // MainWindow::runCrcSearchPolyThreads


void
MainWindow::runCrcSearchParamsThreads(const QByteArray& data1,
                                      const QByteArray& data2,
                                      const QByteArray& data3,
                                      const int         width,
                                      const quint64     polystart,
                                      const quint64     polyend,
                                      const quint64     init,
                                      const quint64     xorout,
                                      const bool        refin,
                                      const bool        refout)
{
    int total = cfTab_.solvers().size();

    for (int i = 0; i < total; i++)
    {
        CrcSolver* solver = cfTab_.solvers()[i];
        solver->setId(i);
        QThread*   t = cfTab_.threads()[i];
        t->setObjectName(QString("polysearchthread%1").arg(i));
        solver->moveToThread(t);
        t->start();
        cfThreadsStatus_ |= (1 << i);
        connect(this,
                &MainWindow::startCrcSearchParamsSig,
                solver,
                &CrcSolver::on_startCrcParamsSearch,
                Qt::UniqueConnection);
        connect(solver,
                &CrcSolver::cfSearchParamsDoneSig,
                this,
                &MainWindow::on_cfSearchCompleted,
                Qt::UniqueConnection);

        connect(solver,
                &CrcSolver::cfSearchParamsNewParamSig,
                this,
                &MainWindow::on_cfSearchParamsNewParam,
                Qt::UniqueConnection);

        connect(this, &MainWindow::pauseCrcPolySearchSig, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
        connect(t, &QThread::finished, this, &MainWindow::cfSearchThreadsFinished, Qt::UniqueConnection);

        if (i == 0)
        {
            // connect(solver, &CrcSolver::progressBarUpdated, this, &MainWindow::on_progressUpdated, Qt::UniqueConnection);
            connect(solver, &CrcSolver::updateStatusBarMsgSig, this, &MainWindow::on_updateStatusBarMessage);
            WorkInProgressDialog* wipdialog = new (std::nothrow) WorkInProgressDialog(this);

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

                connect(wipdialog,
                        &WorkInProgressDialog::wipStopPushButtonClicked,
                        wipdialog,
                        &WorkInProgressDialog::close);
                wipdialog->showNormal();
                wipdialog->raise();
                wipdialog->activateWindow();
            }
        }

        int  tag = (total << 8) | i;
        emit startCrcSearchParamsSig(data1, data2, data3, width, polystart, polyend, init, xorout, refin, refout, tag);
    }
} // MainWindow::runCrcSearchParamsThreads


void
MainWindow::on_cfResetPushButton_clicked()
{
    if (  (cfTab_.solvers()[0]->state() == CrcSolverState::kSTATE_PAUSED)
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
} // MainWindow::on_cfResetPushButton_clicked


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
}
