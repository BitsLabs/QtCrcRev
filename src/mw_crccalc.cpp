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
#include <QCursor>
#include <QDateTime>
#include <iostream>
#include <memory>
#include <type_traits>
#include "settingkeys.h"
#include "version.h"
#include "stylesheet.h"
#include "tooltips.h"
#include "crc_utils.h"
#include "logger.h"
#include "constants.h"


void
MainWindow::on_ccUpdatePreviewText(CrcDataType datatype, bool fromfile)
{
    Q_UNUSED(datatype) Q_UNUSED(fromfile)
}


void
MainWindow::on_ccResultNumSysComboBox_currentIndexChanged(const QString& arg1)
{
    if (!arg1.compare("Hexadecimal", Qt::CaseSensitivity::CaseInsensitive))
    {
        ui_->ccResultLineEdit->setText(ccTab_.crcResultHexStr());
    }
    else if (!arg1.compare("Decimal", Qt::CaseSensitivity::CaseInsensitive))
    {
    }
    else if (!arg1.compare("Octal", Qt::CaseSensitivity::CaseInsensitive))
    {
    }
    else if (!arg1.compare("Binary", Qt::CaseSensitivity::CaseInsensitive))
    {
        ui_->ccResultLineEdit->setText(ccTab_.crcResultBinStr());
    }
}


void
MainWindow::on_crcGenerateSourceCodePushButton_clicked()
{
    if (ccWidthInputIsValid())
    {
        if (ccTab_.getParamWidthValue() > 64)
        {
            QMessageBox::critical(this, QCoreApplication::applicationName(), tr("CRC width should be 64 or less."));
            ui_->ccParamWidthValueLineEdit->setFocus();
            return;
        }
    }
    else
    {
        return;
    }

    if (  !ccPolyInputIsValid()
       || !ccInitInputIsValid()
       || !ccXorOutInputIsValid())
    {
        return;
    }

    // now the model parameters are validated.
    // update the model name
    if (ui_->predefinedAlgorithmsRadioButton->isChecked() == false)
    {
        ccTab_.setAlgorithmName(ccTab_.generateCustomAlgorithmName());
        ccTab_.solver()->setupCrcModel(ccTab_.getAlgorithmParameters());
        uint128_t check = ccTab_.solver()->calculateCheck();
        ui_->paramCheckValueLineEdit->setText(utils::uint128ToHexString(check, ccTab_.getParamWidthValue()));
        ccTab_.setParamCheckValue(check);
    }

    ccUpdateParamsGroupUI(ccTab_.getAlgorithmParameters());

    QString defaultpath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString dirname     = QFileDialog::getExistingDirectory(this,
                                                            tr("Open Writable Directory"),
                                                            defaultpath,
                                                            QFileDialog::ShowDirsOnly |
                                                            QFileDialog::DontResolveSymlinks);

    if (dirname.isEmpty())
    {
        return;
    }

    QString algorithmname = ccTab_.getAlgorithmName().toLower().replace("/", "_").replace("-", "_");

    ccTab_.solver()->setupCrcModel(ccTab_.getAlgorithmParameters());

    QString cfilename    = QDir(dirname).filePath(algorithmname + QString(".c"));
    QString hfilename    = QDir(dirname).filePath(algorithmname + QString(".h"));
    QString testfilename = QDir(dirname).filePath(algorithmname + QString("_test.c"));


    // check if files exist and allow to overwrite
    QVector<QString> existingfiles;

    if (QFile::exists(cfilename))
    {
        QFileInfo fileinfo(cfilename);
        existingfiles.push_back(fileinfo.fileName());
    }

    if (QFile::exists(hfilename))
    {
        QFileInfo fileinfo(hfilename);
        existingfiles.push_back(fileinfo.fileName());
    }

    if (QFile::exists(testfilename))
    {
        QFileInfo fileinfo(testfilename);
        existingfiles.push_back(fileinfo.fileName());
    }

    bool needToGenerate = false;

    if (existingfiles.size())
    {
        QMessageBox::StandardButton reply;
        QString msg;

        if (existingfiles.size() == 1)
        {
            msg  = tr("Overwrite following existing file in current directory?\n\n");
            msg += existingfiles[0];
            msg += "\n";
        }
        else
        {
            msg = tr("Overwrite following existing files in current directory?\n\n");

            for (int i = 0; i < existingfiles.size(); i++)
            {
                msg += existingfiles[i];
                msg += "\n";
            }
        }

        reply = QMessageBox::question(this, tr("Overwrite existing files"), msg, QMessageBox::Yes | QMessageBox::No);

        if (reply == QMessageBox::Yes)
        {
            needToGenerate = true;
        }
        else
        {
            needToGenerate = false;
        }
    }
    else
    {
        needToGenerate = true;
    }

    if (needToGenerate)
    {
        ccTab_.solver()->setupCrcModel(ccTab_.getAlgorithmParameters());
        ccTab_.solver()->generateSourceCodeToFile(dirname, algorithmname);
    }
} // MainWindow::on_crcGenerateSourceCodePushButton_clicked


void
MainWindow::on_ccHexViewCheckBox_clicked(bool checked)
{
    if (  checked
       && !ui_->ccInputFromFileRadioButton->isChecked())
    {
        ui_->ccCalculatePushButton->setEnabled(false);
    }
    else
    {
        ui_->ccCalculatePushButton->setEnabled(true);
    }

    if (ui_->ccInputFromFileRadioButton->isChecked())
    {
        QString     filename = ui_->ccInputFilePathLineEdit->text().trimmed();
        CrcDataType datatype = ccGetCurrentDataTypeOption();
        QString     filemime = getFileMimeType(filename);
        bool        ignorews = ui_->ccRemoveLineEndingsCheckBox->isChecked();
        bool        hexview  = checked;

        if (filename.isEmpty())
        {
            return;
        }

        ui_->ccInputPlainTextEdit->setReadOnly(true);
        ccUpdateFilePreview(filename, datatype, hexview, ignorews);
    }
    else
    {
        if (checked)
        {
            ui_->ccInputDataComboBox->setEnabled(false);
            ui_->ccInputPlainTextEdit->setReadOnly(true);
            QString text = ui_->ccInputPlainTextEdit->toPlainText();

            if (text.isEmpty())
            {
                ccTab_.setDirectInputData("");
                return;
            }

            CrcDataType datatype = ccGetCurrentDataTypeOption();
            ccTab_.setInputDataType(datatype);

            switch (datatype)
            {
              case CrcDataType::kDATATYPE_HEX_STRING:
                  ccTab_.setDirectInputData(QByteArray::fromHex(text.toUtf8()));
                  break;

              case CrcDataType::kDATATYPE_ASCII_STRING:
                  ccTab_.setDirectInputData(text.toUtf8());
                  break;

              case CrcDataType::kDATATYPE_BINARY_STRING:
              {
                  QByteArray hexstr = utils::AsciiBinaryStr2HexStr(text.toUtf8());
                  ccTab_.setDirectInputData(QByteArray::fromHex(hexstr));
                  break;
              }

              default:
                  return;
            }

            QByteArray hexba;
            utils::hexdump2(ccTab_.directInputData(), hexba);
            ui_->ccInputPlainTextEdit->setPlainText(hexba.toStdString().c_str());
            QString statusmsg = QString("Data size: %1 bytes").arg(ccTab_.directInputData().size());
            statusBar()->showMessage(statusmsg);
        }
        else
        {
            ui_->ccInputDataComboBox->setEnabled(true);
            ui_->ccInputPlainTextEdit->setReadOnly(false);

            QString text;

            switch (ccTab_.getInputDataType())
            {
              case CrcDataType::kDATATYPE_HEX_STRING:
                  text = ccTab_.directInputData().toHex(' ').toUpper();
                  break;

              case CrcDataType::kDATATYPE_ASCII_STRING:
                  text = QString(ccTab_.directInputData());
                  break;

              case CrcDataType::kDATATYPE_BINARY_STRING:
                  text = utils::Bytes2BinaryStr(ccTab_.directInputData());
                  break;

              default:
                  return;
            }

            ui_->ccInputPlainTextEdit->setPlainText(text.toStdString().c_str());
            QString statusmsg = QString("Data size: %1 bytes").arg(ccTab_.directInputData().size());
            statusBar()->showMessage(statusmsg);
        }
    }
} // MainWindow::on_ccHexViewCheckBox_clicked


void
MainWindow::on_ccInputPlainTextEdit_textChanged()
{
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_cfSearchAllRadioButton_toggled(bool checked)
{
    if (checked)
    {
        // show data3 input box and XorIn/XorOut field
        ui_->cfInputData3PlainTextEdit->show();
        ui_->cfData3Line->show();
        ui_->cfData3Label->show();

        ui_->cfInitValueLabel->show();
        ui_->cfInitValueLineEdit->show();

        ui_->cfXorOutValueLineEdit->show();
        ui_->cfXorOutValueLabel->show();

        ui_->cfResultInitValueLineEdit->show();
        ui_->cfResultInitValueLabel->show();

        ui_->cfResultXorOutValueLineEdit->show();
        ui_->cfResultXorOutValueLabel->show();

        cfTab_.setSearchPolyOnly(false);
    }
} // MainWindow::on_cfSearchAllRadioButton_toggled


void
MainWindow::on_paramRefoutCheckBox_toggled(bool checked)
{
    ccTab_.setRefout(checked);
}


void
MainWindow::on_crcTabs_currentChanged(int index)
{
    QString statusMsg;

    switch (index)
    {
      case 0:

          switch (ccTab_.solver()->state())
          {
            case CrcSolverState::kSTATE_PAUSED:
                statusMsg = tr("CRC Calculator is paused");
                break;

            case CrcSolverState::kSTATE_WORKING:
                statusMsg = tr("CRC Calulator is calculating ...");
                break;

            default:
                statusMsg = tr("CRC Caluator is ready");
          }

          break;

      case 1:

          if (cfTab_.solvers().size())
          {
              switch (cfTab_.solvers()[0]->state())
              {
                case CrcSolverState::kSTATE_PAUSED:
                    statusMsg = tr("CRC Search Engine is paused");
                    break;

                case CrcSolverState::kSTATE_WORKING:
                    statusMsg = tr("CRC Search Engine is searching for matched algorithems ...");
                    break;

                default:
                    statusMsg = tr("CRC Search Engine is ready");
              }
          }
          else
          {
              statusMsg = tr("CRC Search Engine is ready");
          }

          break;

      default:
          ui_->statusBar->showMessage(tr("Ready"));
    } // switch

    ui_->statusBar->showMessage(statusMsg);
} // MainWindow::on_crcTabs_currentChanged


void
MainWindow::on_ccInputDataComboBox_currentIndexChanged(int index)
{
    Q_UNUSED(index)

    // if the input is from file and file name is non-empty
    if (  ui_->ccInputFromFileRadioButton->isChecked()
       && !ui_->ccInputFilePathLineEdit->text().isEmpty())
    {
        QString filename = ui_->ccInputFilePathLineEdit->text();

        if (filename.isEmpty())
        {
            return;
        }

        CrcDataType type = ccGetCurrentDataTypeOption();

        switch (type)
        {
          case CrcDataType::kDATATYPE_HEX_STRING:
              // uncheck removal line ending and disable it, but allow hex view
              ui_->ccRemoveLineEndingsCheckBox->setChecked(false);
              ui_->ccRemoveLineEndingsCheckBox->setEnabled(false);
              ui_->ccHexViewCheckBox->setEnabled(true);
              break;

          case CrcDataType::kDATATYPE_BINARY_DATA:
              // disable removal line endings and only hex view allow by default
              ui_->ccRemoveLineEndingsCheckBox->setChecked(false);
              ui_->ccRemoveLineEndingsCheckBox->setEnabled(false);
              ui_->ccHexViewCheckBox->setEnabled(false);
              ui_->ccHexViewCheckBox->setChecked(true);
              break;

          case CrcDataType::kDATATYPE_ASCII_STRING:
              ui_->ccRemoveLineEndingsCheckBox->setEnabled(true);
              ui_->ccRemoveLineEndingsCheckBox->setChecked(false);
              ui_->ccHexViewCheckBox->setEnabled(true);
              break;

          default:
              return;
        } // switch

        ui_->ccInputPlainTextEdit->clear();
        bool hexview  = ui_->ccHexViewCheckBox->isChecked();
        bool ignorews = ui_->ccRemoveLineEndingsCheckBox->isChecked();
        ccUpdateFilePreview(filename, type, hexview, ignorews);
    }
    else if (  ui_->ccDirectInputRadioButton->isChecked()
            && !ui_->ccInputPlainTextEdit->toPlainText().isEmpty())
    {
    }
} // MainWindow::on_ccInputDataComboBox_currentIndexChanged


void
MainWindow::on_paramRefinCheckBox_toggled(bool checked)
{
    ccTab_.setRefin(checked);
}


void
MainWindow::ccUpdateInputDataCombox(bool isFileInput)
{
    if (isFileInput)
    {
        ui_->ccInputDataComboBox->setItemText(1, constants::kInputDataTypeMap[CrcDataType::kDATATYPE_BINARY_DATA]);
    }
    else
    {
        ui_->ccInputDataComboBox->setItemText(1, constants::kInputDataTypeMap[CrcDataType::kDATATYPE_BINARY_STRING]);
    }
}


QByteArray
MainWindow::processCrcCalcDirectInputText()
{
    QByteArray  res;
    CrcDataType type = ccGetCurrentDataTypeOption();


    switch (type)
    {
      case CrcDataType::kDATATYPE_HEX_STRING:
          res = QByteArray::fromHex(ui_->ccInputPlainTextEdit->toPlainText().toUtf8());
          ui_->ccInputPlainTextEdit->setPlainText(res.toHex(' ').toUpper().toStdString().c_str());
          break;

      case CrcDataType::kDATATYPE_ASCII_STRING:
          res = ui_->ccInputPlainTextEdit->toPlainText().toUtf8();
          break;

      case CrcDataType::kDATATYPE_BINARY_STRING:
      {
          QByteArray text    = ui_->ccInputPlainTextEdit->toPlainText().toUtf8();
          QByteArray hextext = utils::AsciiBinaryStr2HexStr(text);
          res = QByteArray::fromHex(hextext);
          QString    formatedText = utils::Bytes2BinaryStr(res);
          ui_->ccInputPlainTextEdit->setPlainText(formatedText.toStdString().c_str());
          break;
      }

      default:
          return res;
    } // switch

    ccTab_.setInputDataType(type);
    ccTab_.setDirectInputData(res);
    return res;
} // MainWindow::processCrcCalcDirectInputText


void
MainWindow::setCrcCalcInitRadioButtonChecked(bool direct)
{
    if (direct)
    {
        ui_->directInitRadioButton->setChecked(true);
    }
    else
    {
        ui_->nondirectInitRadioButton->setChecked(true);
    }
}


void
MainWindow::on_ccCalculateDone(const uint128_t& result, std::size_t totalsize, std::size_t processed, bool cancelled)
{
    ccTab_.thread()->quit();
    ccTab_.thread()->wait();
    ccTab_.solver()->setState(CrcSolverState::kSTATE_READY);
    quint64 hi, low;

    utils::decompose128(result, hi, low);
    QString resultstr = utils::uint128ToHexString(result, ccTab_.getParamWidthValue());

    ccTab_.setCrcResultHexStr(resultstr);
    ccTab_.setCrcResultBinStr(utils::HexString2BinaryStr(resultstr));

    if (ui_->ccResultNumSysComboBox->currentIndex() == 0)
    {
        ui_->ccResultLineEdit->setText(ccTab_.crcResultHexStr());
    }
    else
    {
        ui_->ccResultLineEdit->setText(ccTab_.crcResultBinStr());
    }

    ui_->ccResultLineEdit->setReadOnly(true);

    ui_->ccCalculatePushButton->setEnabled(true);
    ui_->ccInputPlainTextEdit->setEnabled(true);

    if (ui_->ccDirectInputRadioButton->isChecked())
    {
        ui_->ccInputPlainTextEdit->setReadOnly(false);
    }

    ui_->ccCalculatePushButton->setText("Calculate");
    ui_->ccResultNumSysComboBox->setEnabled(true);

    if (!cancelled)
    {
        statusBar()->showMessage(QString(tr("Completed! Processed %1 of %2 bytes")).arg(processed).arg(totalsize));
    }
    else
    {
        statusBar()->showMessage(QString(tr("Cancelled! Processed %1 of %2 bytes")).arg(processed).arg(totalsize));
    }

    ccTab_.solver()->setState(CrcSolverState::kSTATE_READY);
    // enable the buttons
    ui_->crcInputGrpBox->setEnabled(true);
    ui_->crcTypesGrpBox->setEnabled(true);
    ui_->crcOutputGrpBox->setEnabled(true);

    if (ui_->customAlgorithmRadioButton->isChecked())
    {
        ui_->crcParamGrpBox->setEnabled(true);
    }

    ui_->ccResetPushButton->setEnabled(true);
} // MainWindow::on_ccCalculateDone


void
MainWindow::on_crcCpToClpBtn_clicked()
{
    clipboard_->setText(ui_->ccResultLineEdit->text());
}


#if 0
void
MainWindow::on_crcmodelInfoCTabChanged(const CrcParams& crcmodel)
{
    ccTab_.solver()->setupCrcModel(ccTab_.getAlgorithmParameters());
}


#endif

CrcPolyRepr
MainWindow::getCurrentSelectedPolyRep() const
{
    if (ui_->polyNormalRepRadioButton->isChecked())
    {
        return CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
    }
    else if (ui_->polyReversedRepRadioButton->isChecked())
    {
        return CrcPolyRepr::kCRC_POLY_REPR_REVERSED;
    }
    else if (ui_->polyReciprocalRepRadioButton->isChecked())
    {
        return CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL;
    }
    else if (ui_->polyKoopmanRepRadioButton->isChecked())
    {
        return CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN;
    }
    else
    {
        ui_->polyNormalRepRadioButton->setChecked(true);
        return CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN;
    }
} // MainWindow::getCurrentGuiPolyRep


bool
MainWindow::isCurrentGuiInitDirect() const
{
    if (ui_->directInitRadioButton->isChecked())
    {
        return true;
    }
    else if (ui_->nondirectInitRadioButton->isChecked())
    {
        return false;
    }
    else
    {
        ui_->directInitRadioButton->setChecked(true);
        return true;
    }
}


CrcDataType
MainWindow::ccGetCurrentDataTypeOption() const
{
    QString text = ui_->ccInputDataComboBox->currentText();

    return constants::kInputDataTypeMap.key(text);
}


bool
MainWindow::textFileHasMultipleLines(const QString& filename)
{
    if (filename.isEmpty())
    {
        return false;
    }

    QFile inputfile(filename);

    if (inputfile.open(QIODevice::ReadOnly))
    {
        QTextStream in(&inputfile);
        int         linecounter = 0;

        while (!in.atEnd())
        {
            QString line = in.readLine();
            Q_UNUSED(line) linecounter++;

            if (linecounter > 1)
            {
                inputfile.close();
                return true;
            }
        }

        inputfile.close();

        if (linecounter <= 1)
        {
            return false;
        }
        else
        {
            return true;
        }
    }
    else
    {
        return false;
    }
} // MainWindow::textFileHasMultipleLines


QString
MainWindow::getFileMimeType(const QString& filename)
{
    if (filename.isEmpty())
    {
        return "";
    }

    QMimeDatabase   mimeDatabase;
    const QFileInfo fi(filename);
    const QMimeType mimeType = mimeDatabase.mimeTypeForFile(fi);

    return mimeType.name();
}


QByteArray
MainWindow::getTxtFilePreview(const QString& filename, const qint64 requestsize, const bool ignoreCRLF)
{
    QByteArray contents;

    if (  filename.isEmpty()
       || (requestsize == 0))
    {
        return contents;
    }

    QFile inputfile(filename);
    QFile::OpenMode flag;

    if (ignoreCRLF)
    {
        // LOG_TRACE("read as text file");
        flag = (QIODevice::ReadOnly | QIODevice::Text);
    }
    else
    {
        // LOG_TRACE("read as binary file");
        flag = QIODevice::ReadOnly;
    }

    QByteArray content;

    if (inputfile.open(flag))
    {
        qint64 filesize = inputfile.size();
        // LOG_DEBUG("filesize = %lld", filesize);

        if (filesize == 0)
        {
            inputfile.close();
            LOG_ERROR("cannot read file %s", filename.toStdString().c_str());
            return contents;
        }

        qint64 leftsize = requestsize > filesize ? filesize : requestsize;


        if (ignoreCRLF)
        {
            // LOG_TRACE("start to read line by line");

            while (leftsize > 0)
            {
                QByteArray lines = inputfile.readLine();
                leftsize -= lines.size();
                // LOG_TRACE("read %d bytes, left %lld bytes", lines.size(), leftsize);

                if (lines.size() == 0)
                {
                    break;
                }

                if (lines.endsWith("\r\n"))
                {
                    lines.chop(2);
                }
                else if (lines.endsWith("\n"))
                {
                    lines.chop(1);
                }

                contents.append(lines);
            }
        }
        else
        {
            LOG_TRACE("start to read blocks");
            contents = inputfile.read(std::min(requestsize, filesize));
        }
    }

    inputfile.close();
    return contents;
} // MainWindow::getTxtFilePreview


QByteArray
MainWindow::getHexStringFilePreview(const QString& filename, const qint64 requestsize)
{
    QByteArray contents;

    if (  filename.isEmpty()
       || (requestsize == 0))
    {
        return contents;
    }

    QFile           inputfile(filename);
    QFile::OpenMode flag = QIODevice::ReadOnly;
    QByteArray      content;

    if (inputfile.open(flag))
    {
        qint64 filesize = inputfile.size();

        if (filesize == 0)
        {
            inputfile.close();
            return contents;
        }

        QByteArray ba = inputfile.read(std::min(requestsize, filesize));
        contents = QByteArray::fromHex(ba);
    }

    inputfile.close();
    return contents;
} // MainWindow::getHexStringFilePreview


QByteArray
MainWindow::getBinrayFilePreview(const QString& filename, const qint64 requestsize)
{
    QByteArray contents;

    if (  (filename.size() == 0)
       || (requestsize == 0))
    {
        return contents;
    }

    QFile           inputfile(filename);
    QFile::OpenMode flag = QIODevice::ReadOnly;
    QByteArray      content;

    if (inputfile.open(flag))
    {
        qint64 filesize = inputfile.size();

        if (filesize == 0)
        {
            inputfile.close();
            return contents;
        }

        contents = inputfile.read(std::min(requestsize, filesize));
    }
    else
    {
        LOG_ERROR("open %s failed", filename.toStdString().c_str());
    }

    inputfile.close();
    return contents;
} // MainWindow::getBinrayFilePreview


void
MainWindow::setPolyRepRadioButtonChecked(CrcPolyRepr rep)
{
    switch (rep)
    {
      case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
          ui_->polyNormalRepRadioButton->setChecked(true);
          break;

      case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
          ui_->polyReversedRepRadioButton->setChecked(true);

          break;

      case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
          ui_->polyReciprocalRepRadioButton->setChecked(true);

          break;

      case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
          ui_->polyKoopmanRepRadioButton->setChecked(true);

          break;

      default:
          break;
    } // switch
} // MainWindow::setPolyRepRadioButtonChecked


void
MainWindow::ccUpdateParamsGroupUI(const CrcParams& params) // TODO: do we need update all the parameters?
{
    QString text;

    text = QString::number(params.width);
    ui_->ccParamWidthValueLineEdit->setText(text);

    text = utils::uint128ToHexString(utils::compose128(params.poly_h, params.poly), params.width);
    ui_->ccParamPolyValueLineEdit->setText(text);
    ui_->polyNormalRepRadioButton->setChecked(true);

    text = utils::uint128ToHexString(utils::compose128(params.init_h, params.init), params.width);
    ui_->paramInitValueLineEdit->setText(text);
    ui_->directInitRadioButton->setChecked(true);

    text = utils::uint128ToHexString(utils::compose128(params.xorout_h, params.xorout), params.width);
    ui_->paramXorOutValueLineEdit->setText(text);

    text = utils::uint128ToHexString(utils::compose128(params.check_h, params.check), params.width);
    ui_->paramCheckValueLineEdit->setText(text);

    if (params.refin)
    {
        ui_->paramRefinCheckBox->setCheckState(Qt::CheckState::Checked);
    }
    else
    {
        ui_->paramRefinCheckBox->setCheckState(Qt::CheckState::Unchecked);
    }

    if (params.refout)
    {
        ui_->paramRefoutCheckBox->setCheckState(Qt::CheckState::Checked);
    }
    else
    {
        ui_->paramRefoutCheckBox->setCheckState(Qt::CheckState::Unchecked);
    }
} // MainWindow::ccUpdateParamsGroupUI


void
MainWindow::polyReprentationRadioButtonClicked(const CrcPolyRepr& rep)
{
    QString     activepoly;
    CrcPolyRepr activerep;

    ccTab_.getActiveParamPolyString(activepoly, activerep);
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    if (activerep != rep)
    {
        // validate width value first
        QString widthstr = ui_->ccParamWidthValueLineEdit->text();
        status = ccTab_.setParamWidthString(widthstr);

        if (status != ErrorCode::kERROR_NO_ERROR)
        {
            // INDENT_DISABLE
            QMessageBox::critical(this,
                                  QCoreApplication::applicationName(),
                                  QString(tr("CRC width input '%1' is invalid:\n%2"))
                                      .arg(widthstr)
                                      .arg(ErrorCodeString(status)));
            // INDENT_ENABLE
            ui_->ccParamWidthValueLineEdit->setFocus();
            return;
        }

        QString polystr = ui_->ccParamPolyValueLineEdit->text().trimmed();

        if (polystr.isEmpty())
        {
            ccTab_.setActivePolyRep(rep);
            return;
        }

        status = ccTab_.setParamPolyString(polystr, activerep);

        if (status == ErrorCode::kERROR_NO_ERROR)
        {
            QString txt = ccTab_.getParamPolyString(rep);
            ui_->ccParamPolyValueLineEdit->setText(txt);
            ccTab_.setActivePolyRep(rep);
            ccTab_.setActivePolyStr(txt);
            ccTab_.setParamPolyString(txt, rep);
        }
        else
        {
            QMessageBox::critical(this,
                                  QCoreApplication::applicationName(),
                                  tr("CRC polynomial input '%1' is invalid:\n%2").arg(polystr).arg(ErrorCodeString(
                                                                                                       status)));
            ui_->ccParamPolyValueLineEdit->setFocus();
            setPolyRepRadioButtonChecked(ccTab_.activePolyRep());
        }
    }
} // MainWindow::polyReprentationRadioButtonClicked


void
MainWindow::on_ccResetPushButton_clicked()
{
    if (ccTab_.algorithms().size() > 0)
    {   /* update the crc parameter field based on the first one */
        ccTab_.setAlgorithmParameters(ccTab_.algorithms()[0]);

        // set to use predefined crc models
        ui_->predefinedAlgorithmsRadioButton->setChecked(true);
        ui_->algorithmsComboBox->setCurrentIndex(0);
        ccUpdateParamsGroupUI(ccTab_.getAlgorithmParameters());
    }
    else
    {
        ui_->customAlgorithmRadioButton->setChecked(true);
        // *INDENT_DISABLE*
        CrcParams t =
            {
                "CRC-32/MPEG-2",
                32,
                false,
                false,
                0x0,
                0x04c11db7,
                0x0,
                0xffffffff,
                0x0,
                0x00000000,
                0x0,
                0x0376e6e7,
                "123456789"
            };
        // *INDENT_ENABLE*
        ccUpdateParamsGroupUI(t);
    }

    // reset all the values
    ccTab_.setInputFileDir(".");
    ccTab_.setInputFileName("");
    ccTab_.clearInputData();
    ccTab_.setCrcResultVal(0);
    ccTab_.setCrcResultHexStr("");
    ccTab_.setCrcResultBinStr("");

    ui_->ccDirectInputRadioButton->setChecked(true);
    ui_->ccInputFilePathLineEdit->clear();
    ui_->ccResultLineEdit->clear();
    ui_->ccInputPlainTextEdit->setReadOnly(false);
    ui_->ccInputPlainTextEdit->setPlainText("123456789");
    ui_->ccHexViewCheckBox->setChecked(false);
    ui_->ccInputDataComboBox->setCurrentIndex(0);
    ui_->ccInputDataComboBox->setEnabled(true);
    ui_->ccCalculatePushButton->setEnabled(true);
    ui_->ccResultNumSysComboBox->setCurrentIndex(0);
} // MainWindow::on_ccResetPushButton_clicked


void
MainWindow::on_ccSaveResultPushButton_clicked()
{
    if (ui_->ccResultLineEdit->text().replace(" ", "").length() == 0)
    {
        QMessageBox::information(this, QCoreApplication::applicationName(), tr("Empty CRC result!"));
        return;
    }

    QString contents;

#if 0
    Width  : 16 Poly   : 8005 Init   : 0000 RefIn: True RefOut: True XorOut : 0000 Check: BB3D
#endif
    contents += "################  ";
    contents += QDateTime::currentDateTime().toString("ddd MMMM d yyyy hh:mm:ss");
    contents += "  ################  \n\n";

    contents += "CRC Parameters:\n";
    contents += "Width                     : " + QString::number(ccTab_.widthValue()) + "\n";

    switch (ccTab_.activePolyRep())
    {
      case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
          contents += "Polynomial                : 0x" + utils::uint128ToHexString(ccTab_.normalPolyValue(),
                                                                                   ccTab_.widthValue()) + "\n";
          contents += "Polynomial representation : Normal\n";
          break;

      case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
          contents += "Polynomial                : 0x" + utils::uint128ToHexString(ccTab_.reversedPolyValue(),
                                                                                   ccTab_.widthValue()) + "\n";

          contents += "Polynomial representation : Reversed\n";

          break;

      case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
          contents += "Polynomial                : 0x" + utils::uint128ToHexString(ccTab_.reciprocalPolyValue(),
                                                                                   ccTab_.widthValue()) + "\n";
          contents += "Polynomial representation : Reciprocal\n";

          break;

      case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
          contents += "Polynomial                : 0x" + utils::uint128ToHexString(ccTab_.koopmanPolyValue(),
                                                                                   ccTab_.widthValue()) + "\n";
          contents += "Polynomial representation : Reversed reciprocal (Koopman notation)\n";

          break;

      default:
          contents += "Polynomial                : 0x" + utils::uint128ToHexString(ccTab_.normalPolyValue(),
                                                                                   ccTab_.widthValue()) + "\n";
          contents += "Polynomial representation : Unknown\n";
    } // switch

    if (ccTab_.activeInitIsDirect())
    {
        contents += "Initial Value             : 0x" + utils::uint128ToHexString(ccTab_.directInitValue(),
                                                                                 ccTab_.widthValue()) + "\n";
        contents += "Initial Value type        : Direct\n";
    }
    else
    {
        contents += "Initial Value             : 0x" + utils::uint128ToHexString(ccTab_.nondirectInitValue(),
                                                                                 ccTab_.widthValue()) + "\n";
        contents += "Initial Value type        : Non-direct\n";
    }

    contents += "Final Xor Value           : " +
                utils::uint128ToHexString(ccTab_.xorOutValue(), ccTab_.widthValue()) + "\n";

    if (ccTab_.reflectInput())
    {
        contents += "Input reflected           : true\n";
    }
    else
    {
        contents += "Input reflected           : false\n";
    }

    if (ccTab_.reflectOutput())
    {
        contents += "Output reflected          : true\n";
    }
    else
    {
        contents += "Output reflected          : false\n";
    }

    contents += "\n\n";


    contents += "Data:\n";

    if (ccTab_.getInputDataFromFile())
    {
        contents += "Data File: " + ccTab_.getInputFileName();
    }
    else
    {
        contents += "Data Input: ";

        switch (ccTab_.getInputDataType())
        {
          case CrcDataType::kDATATYPE_ASCII_STRING:
              contents += QString(ccTab_.directInputData().toStdString().c_str());
              break;

          case CrcDataType::kDATATYPE_BINARY_STRING:
              contents += utils::Bytes2BinaryStr(ccTab_.directInputData());
              break;

          case CrcDataType::kDATATYPE_HEX_STRING:
              contents += ccTab_.directInputData().toHex(' ').toUpper();
              break;

          default:
              break;
        }
    }

    contents += "\n";
    contents += "Data Type : " + constants::kInputDataTypeMap[ccTab_.getInputDataType()] + "\n";
    contents += "\n";
    contents += "CRC Value (HEX): 0x" + ccTab_.crcResultHexStr();
    contents += "\n";

    contents += "CRC Value (BIN): " + ccTab_.crcResultBinStr();
    contents += "\n";

    contents += "\n######################## END ########################\n";

    QString fileName =
        QFileDialog::getSaveFileName(this,
                                     tr("Save CRC Result As"),
                                     "untitled.txt",
                                     tr("Text files (*.txt);;All files (*.*)"));

    if (fileName.isEmpty())
    {
        return;
    }
    else
    {
        QFile file(fileName);

        if (!file.open(QIODevice::WriteOnly))
        {
            QMessageBox::critical(this, tr("Unable to open file"), file.errorString());
            return;
        }

        file.write(contents.toUtf8());
        file.close();
    }
} // MainWindow::on_ccSaveResultPushButton_clicked


bool
MainWindow::ccWidthInputIsValid()
{
    ErrorCode status   = ErrorCode::kERROR_NO_ERROR;
    QString   widthstr = ui_->ccParamWidthValueLineEdit->text().trimmed();

    status = ccTab_.setParamWidthString(widthstr);

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
        // rewrite the input
        ui_->ccParamWidthValueLineEdit->setText(QString::number(ccTab_.getParamWidthValue(), 10));
        return true;
    }
    else
    {
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("CRC width input '%1' is invalid:\n%2")).arg(widthstr).arg(ErrorCodeString(
                                                                                                        status)));
        ui_->ccParamWidthValueLineEdit->setFocus();
        return false;
    }
}


bool
MainWindow::ccPolyInputIsValid()
{
    QString     pstr = ui_->ccParamPolyValueLineEdit->text().trimmed();
    CrcPolyRepr rep  = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;

    if (ui_->polyKoopmanRepRadioButton->isChecked())
    {
        rep = CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN;
    }
    else if (ui_->polyNormalRepRadioButton->isChecked())
    {
        rep = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
    }
    else if (ui_->polyReciprocalRepRadioButton->isChecked())
    {
        rep = CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL;
    }
    else if (ui_->polyReversedRepRadioButton->isChecked())
    {
        rep = CrcPolyRepr::kCRC_POLY_REPR_REVERSED;
    }
    else
    {
        ui_->polyNormalRepRadioButton->setChecked(true);
        rep = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
    }

    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    status = ccTab_.setParamPolyString(pstr, rep);

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
        QString txt = ccTab_.getParamPolyString(rep);
        ui_->ccParamPolyValueLineEdit->setText(txt);
        return true;
    }
    else
    {
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("CRC polynomial input '%1' is invalid:\n%2")).arg(pstr).arg(ErrorCodeString(
                                                                                                         status)));
        ui_->ccParamPolyValueLineEdit->setFocus();
        return false;
    }
} // MainWindow::ccPolyInputIsValid


bool
MainWindow::ccInitInputIsValid()
{
    QString istr     = ui_->paramInitValueLineEdit->text().trimmed();
    bool    isdirect = false;

    if (ui_->directInitRadioButton->isChecked())
    {
        isdirect = true;
    }
    else if (ui_->nondirectInitRadioButton->isChecked())
    {
        isdirect = false;
    }
    else
    {
        ui_->directInitRadioButton->setChecked(true);
        isdirect = true;
    }

    ErrorCode status = ccTab_.setParamInitString(istr, isdirect);

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
        ui_->paramInitValueLineEdit->setText(ccTab_.getParamInitString(isdirect));
        return true;
    }
    else
    {
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("CRC init input '%1' is invalid:\n%2")).arg(istr).arg(ErrorCodeString(status)));
        ui_->paramInitValueLineEdit->setFocus();
        setCrcCalcInitRadioButtonChecked(isdirect);
        return false;
    }
} // MainWindow::ccInitInputIsValid


bool
MainWindow::ccXorOutInputIsValid()
{
    QString   xstr   = ui_->paramXorOutValueLineEdit->text();
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    status = ccTab_.setParamXorOutString(xstr);

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
        ui_->paramXorOutValueLineEdit->setText(ccTab_.getParamXorOutString());
        return true;
    }
    else
    {
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("CRC xor input '%1' is invalid:\n%2")).arg(xstr).arg(ErrorCodeString(status)));
        ui_->paramXorOutValueLineEdit->setFocus();
        return false;
    }
}


void
MainWindow::on_ccCalculatePushButton_clicked()
{
    if (ccTab_.solver()->state() == CrcSolverState::kSTATE_WORKING)
    {
        if (ccTab_.thread()->isRunning())
        {
            ccTab_.thread()->requestInterruption();
        }

        return;
    }

    if (  !ccWidthInputIsValid()
       || !ccPolyInputIsValid()
       || !ccInitInputIsValid()
       || !ccXorOutInputIsValid())
    {
        return;
    }

    // now the model parameters are validated.
    // update the model name
    if (ui_->predefinedAlgorithmsRadioButton->isChecked() == false)
    {
        ccTab_.setAlgorithmName(ccTab_.generateCustomAlgorithmName());
        ccTab_.solver()->setupCrcModel(ccTab_.getAlgorithmParameters());
        uint128_t check = ccTab_.solver()->calculateCheck();
        ui_->paramCheckValueLineEdit->setText(utils::uint128ToHexString(check, ccTab_.getParamWidthValue()));
        ccTab_.setParamCheckValue(check);
    }

    // updateCRCParamsGroupUI(m_crctab.getAlgorithmParameters());

    // data is from file
    std::size_t flag = 0;

    if (ui_->ccInputFromFileRadioButton->isChecked())
    {
        if (!ccValidateInputFilename())
        {
            return;
        }

        ccTab_.setInputDataFromFile(true);
        ccTab_.setInputFileName(ui_->ccInputFilePathLineEdit->text().trimmed());
        ccTab_.setInputDataType(ui_->ccInputDataComboBox->currentText());
        flag |= constants::kFlagInputFromFile;
        LOG_TRACE("Input file %s is validated", ui_->ccInputFilePathLineEdit->text().toStdString().c_str());

        // check if  we need ignore the newline characters
        if (ui_->ccRemoveLineEndingsCheckBox->isChecked())
        {
            flag |= constants::kFlagRemoveLineEndings;
            LOG_INFO("set flag kFlagRemoveLineEndings");
        }

        ui_->ccResultLineEdit->setText("calculating ...");

        // disable the GUI input
        ui_->ccCalculatePushButton->setText("Stop");
        ui_->ccInputPlainTextEdit->setReadOnly(true);
        ui_->ccResultNumSysComboBox->setEnabled(false);

        // disable the buttons
        ui_->crcInputGrpBox->setEnabled(false);
        ui_->crcTypesGrpBox->setEnabled(false);
        ui_->crcOutputGrpBox->setEnabled(false);

        if (ui_->customAlgorithmRadioButton->isChecked())
        {
            ui_->crcParamGrpBox->setEnabled(false);
        }

        ui_->ccResetPushButton->setEnabled(false);

        // start calculation
        runCrcCalculationThread(ccTab_.getAlgorithmParameters(),
                                ccTab_.getInputFileName(),
                                ccTab_.getInputDataType(),
                                QByteArray(),
                                flag);
    }
    else
    { // data is from direct input plaintextedit
        QByteArray text = processCrcCalcDirectInputText();

        if (ccTab_.directInputData().size() == 0)
        {
            return;
        }

        // disable the buttons
        ui_->crcInputGrpBox->setEnabled(false);
        ui_->crcTypesGrpBox->setEnabled(false);
        ui_->crcOutputGrpBox->setEnabled(false);

        if (ui_->customAlgorithmRadioButton->isChecked())
        {
            ui_->crcParamGrpBox->setEnabled(false);
        }

        ui_->ccResetPushButton->setEnabled(false);

        runCrcCalculationThread(ccTab_.getAlgorithmParameters(),
                                "",
                                CrcDataType::kDATATYPE_ASCII_STRING,
                                ccTab_.directInputData(),
                                flag);
    }
} // MainWindow::on_ccCalculatePushButton_clicked


void
MainWindow::on_predefinedAlgorithmsRadioButton_toggled(bool checked)
{
    if (checked)
    {
        ui_->crcParamGrpBox->setEnabled(false);
        ui_->algorithmsComboBox->setEnabled(true);
        ui_->crcCheckValueLabel->setEnabled(true);
        ui_->ccResultLineEdit->clear();
        int index = ui_->algorithmsComboBox->currentIndex();

        if (ccTab_.algorithms().size())
        {
            ccTab_.setAlgorithmParameters(ccTab_.algorithms()[index]);
            ccUpdateParamsGroupUI(ccTab_.getAlgorithmParameters());
        }
    }
    else
    {
        ui_->crcParamGrpBox->setEnabled(true);
        ui_->algorithmsComboBox->setEnabled(false);
    }
} // MainWindow::on_predefinedAlgorithmsRadioButton_toggled


void
MainWindow::on_polyNormalRepRadioButton_clicked(bool checked)
{
    ui_->ccResultLineEdit->clear();

    if (checked)
    {
        polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
    }
}


void
MainWindow::on_polyReciprocalRepRadioButton_clicked(bool checked)
{
    ui_->ccResultLineEdit->clear();

    if (checked)
    {
        polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL);
    }
}


void
MainWindow::on_polyReversedRepRadioButton_clicked(bool checked)
{
    ui_->ccResultLineEdit->clear();

    if (checked)
    {
        polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_REVERSED);
    }
}


void
MainWindow::on_polyKoopmanRepRadioButton_clicked(bool checked)
{
    ui_->ccResultLineEdit->clear();

    if (checked)
    {
        polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN);
    }
}


void
MainWindow::on_algorithmsComboBox_currentIndexChanged(const int index)
{
    if (ccTab_.algorithms().size())
    {
        ccTab_.setAlgorithmParameters(ccTab_.algorithms()[index]);
        ccUpdateParamsGroupUI(ccTab_.getAlgorithmParameters());
        // clear current calculation result
        ui_->ccResultLineEdit->clear();
    }
}


void
MainWindow::on_customAlgorithmRadioButton_toggled(bool checked)
{
    if (checked)
    {
        ui_->crcParamGrpBox->setEnabled(true);
        /* disable the predefined ones */
        ui_->algorithmsComboBox->setEnabled(false);
        ui_->paramCheckValueLineEdit->setEnabled(false);
        ui_->paramCheckValueLineEdit->setText("0");
        ui_->crcCheckValueLabel->setEnabled(false);
        ui_->ccResultLineEdit->clear();
        ccTab_.setAlgorithmName(QString("custom"));
        ccTab_.setParamCheckString(QString("0"));
    }
}


void
MainWindow::initValueTypeRadioButtonClicked(const bool& isdirect)
{
    ErrorCode status     = ErrorCode::kERROR_NO_ERROR;
    bool      currentint = ccTab_.activeInitIsDirect();

    if (currentint != isdirect)
    {
        // validate width value
        QString widthstr = ui_->ccParamWidthValueLineEdit->text();

        status = ccTab_.setParamWidthString(widthstr);

        if (status != ErrorCode::kERROR_NO_ERROR)
        {
            QMessageBox::critical(this,
                                  QCoreApplication::applicationName(),
                                  QString(tr("CRC width input '%1' is invalid:\n%1")).arg(widthstr).arg(ErrorCodeString(
                                                                                                            status)));
            ui_->ccParamWidthValueLineEdit->setFocus();
            setCrcCalcInitRadioButtonChecked(currentint);
            return;
        }

        // validate polynominal value
        QString polystr = ui_->ccParamPolyValueLineEdit->text();

        if (ccTab_.setParamPolyString(polystr, getCurrentSelectedPolyRep()) != ErrorCode::kERROR_NO_ERROR)
        {
            QMessageBox::critical(this,
                                  QCoreApplication::applicationName(),
                                  QString(tr("CRC polynominal input '%1' is invalid!")).arg(polystr));
            ui_->ccParamPolyValueLineEdit->setFocus();
            setCrcCalcInitRadioButtonChecked(currentint);
            return;
        }

        // validate the initial value now
        QString   initstr = ui_->paramInitValueLineEdit->text().trimmed();
        ErrorCode status  = ccTab_.setParamInitString(initstr, ccTab_.activeInitIsDirect());

        if (status == ErrorCode::kERROR_NO_ERROR)
        {
            QString txt = ccTab_.getParamInitString(isdirect);
            ui_->paramInitValueLineEdit->setText(txt);
            ccTab_.setParamInitString(txt, isdirect);
        }
        else
        {
            QMessageBox::critical(this,
                                  QCoreApplication::applicationName(),
                                  QString(tr("CRC init input '%1' is invalid:\n%2")).arg(initstr).arg(ErrorCodeString(
                                                                                                          status)));
            ui_->paramInitValueLineEdit->setFocus();
            setCrcCalcInitRadioButtonChecked(currentint);
        }
    }
} // MainWindow::initValueTypeRadioButtonClicked


void
MainWindow::on_nondirectInitRadioButton_clicked(bool checked)
{
    ui_->ccResultLineEdit->clear();

    if (checked)
    {
        initValueTypeRadioButtonClicked(false);
    }
}


void
MainWindow::on_directInitRadioButton_clicked(bool checked)
{
    ui_->ccResultLineEdit->clear();

    if (checked)
    {
        initValueTypeRadioButtonClicked(true);
    }
}


bool
MainWindow::ccValidateInputFilename()
{
    /* check the file exists or not */
    QString fileName = ui_->ccInputFilePathLineEdit->text();

    if (fileName.isEmpty())
    {
        QMessageBox::critical(this, QCoreApplication::applicationName(), tr("Input File Name Is Empty!"));
        return false;
    }

    if (QFileInfo(fileName).exists())
    {
        ccTab_.setInputFileDir(QFileInfo(fileName).path());
        ccTab_.setInputFileName(fileName);
    }
    else
    {
        ccTab_.setInputFileDir(".");
        ccTab_.setInputFileName("");
        QString msg = QString("File Does Not Exist: ") + fileName;

        QMessageBox::critical(this, QCoreApplication::applicationName(), tr(msg.toStdString().c_str()));
        return false;
    }

    return true;
} // MainWindow::ccValidateInputFilename


void
MainWindow::setupCcConnections(const CrcCalcTab& cctab)
{
    connect(cctab.solver(),
            &CrcSolver::openFileWriteFailedSig,
            this,
            &MainWindow::on_openFileWriteFailed,
            Qt::UniqueConnection);
    connect(cctab.solver(),
            &CrcSolver::openFileReadFailedSig,
            this,
            &MainWindow::on_openFileReadFailed,
            Qt::UniqueConnection);
    connect(cctab.solver(),
            &CrcSolver::ccCalculateDoneSig,
            this,
            &MainWindow::on_ccCalculateDone,
            Qt::UniqueConnection);
    connect(cctab.solver(),
            &CrcSolver::progressBarUpdatedSig,
            this,
            &MainWindow::on_progressUpdated,
            Qt::UniqueConnection);
    connect(cctab.solver(),
            &CrcSolver::crcDataUpdateSig,
            this,
            &MainWindow::on_updateDirectInputPlainTextEditContent,
            Qt::UniqueConnection);
    connect(cctab.solver(),
            &CrcSolver::updateProcessedBytesSig,
            this,
            &MainWindow::on_updateBytesProcessed,
            Qt::UniqueConnection);
    connect(this,
            &MainWindow::startCrcCalculationSig,
            cctab.solver(),
            &CrcSolver::on_startCrcCalculation,
            Qt::UniqueConnection);
    connect(this, &MainWindow::ccUpdatePreviewText, this, &MainWindow::on_ccUpdatePreviewText, Qt::UniqueConnection);
}


void
MainWindow::setupCfConnections(const CrcFinderTab& cftab)
{
    UNUSED_VAR(cftab);
}


void
MainWindow::ccUpdateFilePreview(const QString& filename, const CrcDataType type, const bool hexview,
                                const bool ignorews)
{
    QByteArray ba;
    QString    outputstring;
    QCursor    cursor;

    // LOG_TRACE("file: %s, type: %d hexview: %d, ws: %d", filename.toStdString().c_str(), type, hexview, ignorews);
    cursor.setShape(Qt::WaitCursor);

    switch (type)
    {
      case CrcDataType::kDATATYPE_HEX_STRING:
          ba = getHexStringFilePreview(filename, constants::kOneKiloBytes * 512);

          if (ba.size())
          {
              outputstring = QString(ba.toHex(' ').toUpper());
          }

          break;

      case CrcDataType::kDATATYPE_BINARY_DATA:
          ba = getBinrayFilePreview(filename, constants::kOneKiloBytes * 512);

          if (ba.size())
          {
              outputstring = QString(ba);
          }

          break;

      case CrcDataType::kDATATYPE_ASCII_STRING:
          ba = getTxtFilePreview(filename, constants::kOneKiloBytes * 512, ignorews);

          if (ba.size())
          {
              outputstring = QString(ba.toStdString().c_str());
          }
          else
          {
              LOG_TRACE("cannot read as ascii string");
          }

          break;

      default:
          LOG_WARN("unsupported data type :%d", int(type));
    } // switch

    if (hexview)
    {
        QByteArray oba;
        utils::hexdump2(ba, oba);
        ui_->ccInputPlainTextEdit->setPlainText(oba.toStdString().c_str());
    }
    else
    {
        ui_->ccInputPlainTextEdit->setPlainText(outputstring.toStdString().c_str());
    }

    QFileInfo fileinfo(filename);
    qint64    totalsize = fileinfo.size();
    QString   mimetype  = getFileMimeType(filename);
    QString   statusmsg;

    if (hexview)
    {
        statusmsg = QString("File type: %1, size: %2 bytes, pre-reviewing %3 bytes")
                      .arg(mimetype)
                      .arg(totalsize)
                      .arg(ba.size());
    }
    else
    {
        statusmsg = QString("File type: %1, size: %2 bytes")
                      .arg(mimetype)
                      .arg(totalsize);
    }

    statusBar()->showMessage(statusmsg, 0);
    cursor.setShape(Qt::ArrowCursor);
} // MainWindow::ccUpdateFilePreview


void
MainWindow::runCrcCalculationThread(const CrcParams&  model,
                                    const QString&    filename,
                                    const CrcDataType filetype,
                                    const QByteArray& data,
                                    const std::size_t flag)
{
    //// enable the progress bar
    // m_progressBar->hide();
    // m_progressBar->setRange(0, 100);
    // m_progressBar->setValue(0);
    // m_progressBar->showNormal();

    ccTab_.solver()->setupCrcModel(model);
    ccTab_.solver()->moveToThread(ccTab_.thread());
    ccTab_.thread()->start();
    emit startCrcCalculationSig(filename, filetype, data, flag);
}


void
MainWindow::on_ccInputFromFileRadioButton_toggled(bool checked)
{
    if (checked)
    {
        ccTab_.setInputFileDir("");
        ccTab_.setInputFileName("");
        ccTab_.setInputFileBaseDir("");
        ccTab_.setInputDataFromFile(true);
        // reset input data type combox
        ccUpdateInputDataCombox(true);
        ui_->ccInputDataComboBox->setCurrentIndex(0);
        ui_->ccInputDataComboBox->setEnabled(true);

        // enable file input related gadgets
        ui_->ccOpenFilePushButton->setEnabled(true);
        ui_->ccInputFilePathLineEdit->setEnabled(true);
        ui_->ccInputFilePathLineEdit->setReadOnly(true);
        ui_->ccInputFilePathLineEdit->clear();

        // clean previous review text
        ui_->ccInputPlainTextEdit->clear();
        ui_->ccInputPlainTextEdit->setReadOnly(true);

        ui_->ccHexViewCheckBox->setEnabled(true);
        ui_->ccHexViewCheckBox->setChecked(false);

        // enable this gadget
        ui_->ccRemoveLineEndingsCheckBox->setEnabled(true);
        ui_->ccCalculatePushButton->setEnabled(true);

        // clear the status bar message
        statusBar()->clearMessage();
    }
} // MainWindow::on_ccInputFromFileRadioButton_toggled


void
MainWindow::on_ccDirectInputRadioButton_toggled(bool checked)
{
    if (checked)
    {
        // disable the file input options
        ccUpdateInputDataCombox(false);
        ui_->ccInputFilePathLineEdit->setDisabled(true);
        ui_->ccOpenFilePushButton->setDisabled(true);
        ui_->ccInputFilePathLineEdit->clear();
        ui_->ccInputDataComboBox->setEnabled(true);
        ui_->ccInputDataComboBox->setCurrentIndex(0);

        // clear the input area
        ui_->ccInputPlainTextEdit->clear();
        ui_->ccInputPlainTextEdit->setReadOnly(false);
        ui_->ccInputPlainTextEdit->setEnabled(true);

        // clear the input data
        ccTab_.setInputFileName("");
        ccTab_.setDirectInputData("");
        ccTab_.setDirectInputPreviewData("");
        ccTab_.setInputDataFromFile(false);

        // clear the result fields
        ui_->ccResultLineEdit->clear();

        // clear the status bar message
        statusBar()->clearMessage();

        // disable this gadget
        ui_->ccRemoveLineEndingsCheckBox->setChecked(false);
        ui_->ccRemoveLineEndingsCheckBox->setEnabled(false);

        // enable hex review
        ui_->ccHexViewCheckBox->setEnabled(true);
        ui_->ccHexViewCheckBox->setChecked(false);
    }
} // MainWindow::on_ccDirectInputRadioButton_toggled


void
MainWindow::on_ccOpenFilePushButton_clicked()
{
    QString filename = QFileDialog::getOpenFileName(this, tr("Open a File"), ccTab_.getInputFileDir());

    ccTab_.setInputFileName(filename);

    if (!filename.isEmpty())
    {
        LOG_TRACE("opening file %s", filename.toStdString().c_str());
        ccTab_.setInputFileDir(QFileInfo(ccTab_.getInputFileName()).path());
        ui_->ccInputFilePathLineEdit->setText(filename);

        CrcDataType datatype   = ccGetCurrentDataTypeOption();
        bool        ignoreCRLF = ui_->ccRemoveLineEndingsCheckBox->isChecked();
        bool        hexview    = ui_->ccHexViewCheckBox->isChecked();

        ui_->ccInputPlainTextEdit->clear();

        switch (datatype)
        {
          case CrcDataType::kDATATYPE_HEX_STRING:
              ui_->ccRemoveLineEndingsCheckBox->setEnabled(false);
              ui_->ccHexViewCheckBox->setEnabled(true);
              break;

          case CrcDataType::kDATATYPE_BINARY_DATA:
              ui_->ccRemoveLineEndingsCheckBox->setEnabled(false);
              ui_->ccHexViewCheckBox->setChecked(true);
              ui_->ccHexViewCheckBox->setEnabled(false);
              break;

          case CrcDataType::kDATATYPE_ASCII_STRING:
              ui_->ccHexViewCheckBox->setEnabled(true);
              break;

          default:
              return;
        }

        LOG_TRACE("calling ccUpdateFilePreview");
        ccUpdateFilePreview(filename, datatype, hexview, ignoreCRLF);
    }
    else
    {
        qDebug("there is no file opened");
    }
} // MainWindow::on_ccOpenFilePushButton_clicked


void
MainWindow::on_ccRemoveLineEndingsCheckBox_clicked(bool checked)
{
    QString     filename = ui_->ccInputFilePathLineEdit->text().trimmed();
    CrcDataType datatype = ccGetCurrentDataTypeOption();
    QString     filemime = getFileMimeType(filename);
    bool        ignorews = checked;
    bool        hexview  = ui_->ccHexViewCheckBox->isChecked();

    // if input is from file, do preview first
    qDebug("on_ccRemoveLineEndingsCheckBox_clicked");

    if (ui_->ccInputFromFileRadioButton->isChecked())
    {
        if (filename.isEmpty())
        {
            return;
        }

        LOG_TRACE("checked = %d", checked);
        ccUpdateFilePreview(filename, datatype, hexview, ignorews);
    }
} // MainWindow::on_ccRemoveLineEndingsCheckBox_clicked


void
MainWindow::on_ccParamWidthValueLineEdit_textChanged(const QString& arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_ccParamPolyValueLineEdit_textChanged(const QString& arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_paramInitValueLineEdit_textChanged(const QString& arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_paramXorOutValueLineEdit_textChanged(const QString& arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_paramCheckValueLineEdit_textChanged(const QString& arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_ccInputFilePathLineEdit_textChanged(const QString& arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_paramRefinCheckBox_stateChanged(int arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}


void
MainWindow::on_paramRefoutCheckBox_stateChanged(int arg1)
{
    Q_UNUSED(arg1);
    ui_->ccResultLineEdit->clear();
}
