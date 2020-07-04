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
MainWindow::on_crcCalcUpdatePreviewText(CrcDataType datatype, bool fromfile)
{
  Q_UNUSED(datatype) Q_UNUSED(fromfile)
}


void
MainWindow::on_crcCalcResultNumSysComboBox_currentIndexChanged(const QString &arg1)
{
  if (!arg1.compare("Hexadecimal", Qt::CaseSensitivity::CaseInsensitive))
  {
    ui_->crcCalcResultLineEdit->setText(crcCalcTab_.crcResultHexStr());
  }
  else if (!arg1.compare("Decimal", Qt::CaseSensitivity::CaseInsensitive))
  {
  }
  else if (!arg1.compare("Octal", Qt::CaseSensitivity::CaseInsensitive))
  {
  }
  else if (!arg1.compare("Binary", Qt::CaseSensitivity::CaseInsensitive))
  {
    ui_->crcCalcResultLineEdit->setText(crcCalcTab_.crcResultBinStr());
  }
}


void
MainWindow::on_crcGenerateSourceCodePushButton_clicked()
{
  if (crcCalcWidthInputIsValid())
  {
    if (crcCalcTab_.getParamWidthValue() > 64)
    {
      QMessageBox::critical(this, QCoreApplication::applicationName(), tr("CRC width should be 64 or less."));
      ui_->crcCalcParamWidthValueLineEdit->setFocus();
      return;
    }
  }
  else
  {
    return;
  }

  if (  !crcCalcPolyInputIsValid()
     || !crcCalcInitInputIsValid()
     || !crcCalcXorOutInputIsValid())
  {
    return;
  }

  // now the model parameters are validated.
  // update the model name
  if (ui_->predefinedAlgorithmsRadioButton->isChecked() == false)
  {
    crcCalcTab_.setAlgorithmName(crcCalcTab_.generateCustomAlgorithmName());
    crcCalcSolver_->setupCrcModel(crcCalcTab_.getAlgorithmParameters());
    uint128_t check = crcCalcSolver_->calculateCheck();
    ui_->paramCheckValueLineEdit->setText(utils::uint128ToHexString(check, crcCalcTab_.getParamWidthValue()));
    crcCalcTab_.setParamCheckValue(check);
  }

  crcCalcUpdateParamsGroupUI(crcCalcTab_.getAlgorithmParameters());

  QString defaultpath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  QString dirname     = QFileDialog::getExistingDirectory(this,
                                                          tr("Open Writable Directory"),
                                                          defaultpath,
                                                          QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

  if (dirname.isEmpty())
  {
    return;
  }

  QString algorithmname = crcCalcTab_.getAlgorithmName().toLower().replace("/", "_").replace("-", "_");

  crcCalcSolver_->setupCrcModel(crcCalcTab_.getAlgorithmParameters());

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
    crcCalcSolver_->setupCrcModel(crcCalcTab_.getAlgorithmParameters());
    crcCalcSolver_->generateSourceCodeToFile(dirname, algorithmname);
  }
} // MainWindow::on_crcGenerateSourceCodePushButton_clicked


void
MainWindow::on_crcCalcHexViewCheckBox_clicked(bool checked)
{
  if (  checked
     && !ui_->crcCalcInputFromFileRadioButton->isChecked())
  {
    ui_->crcCalcCalculatePushButton->setEnabled(false);
  }
  else
  {
    ui_->crcCalcCalculatePushButton->setEnabled(true);
  }

  if (ui_->crcCalcInputFromFileRadioButton->isChecked())
  {
    QString     filename = ui_->crcCalcInputFilePathLineEdit->text().trimmed();
    CrcDataType datatype = crcCalcGetCurrentDataTypeOption();
    QString     filemime = getFileMimeType(filename);
    bool        ignorews = ui_->crcCalcRemoveLineEndingsCheckBox->isChecked();
    bool        hexview  = checked;

    if (filename.isEmpty())
    {
      return;
    }

    ui_->crcCalcInputPlainTextEdit->setReadOnly(true);
    crcCalcUpdateFilePreview(filename, datatype, hexview, ignorews);
  }
  else
  {
    if (checked)
    {
      ui_->crcCalcInputDataComboBox->setEnabled(false);
      ui_->crcCalcInputPlainTextEdit->setReadOnly(true);
      QString text = ui_->crcCalcInputPlainTextEdit->toPlainText();

      if (text.isEmpty())
      {
        crcCalcTab_.setDirectInputData("");
        return;
      }

      CrcDataType datatype = crcCalcGetCurrentDataTypeOption();
      crcCalcTab_.setInputDataType(datatype);

      switch (datatype)
      {
        case CrcDataType::kDATATYPE_HEX_STRING:
          crcCalcTab_.setDirectInputData(QByteArray::fromHex(text.toUtf8()));
          break;

        case CrcDataType::kDATATYPE_ASCII_STRING:
          crcCalcTab_.setDirectInputData(text.toUtf8());
          break;

        case CrcDataType::kDATATYPE_BINARY_STRING:
        {
          QByteArray hexstr = utils::AsciiBinaryStr2HexStr(text.toUtf8());
          crcCalcTab_.setDirectInputData(QByteArray::fromHex(hexstr));
          break;
        }

        default:
          return;
      }

      QByteArray hexba;
      utils::hexdump2(crcCalcTab_.directInputData(), hexba);
      ui_->crcCalcInputPlainTextEdit->setPlainText(hexba.toStdString().c_str());
      QString statusmsg = QString("Data size: %1 bytes").arg(crcCalcTab_.directInputData().size());
      statusBar()->showMessage(statusmsg);
    }
    else
    {
      ui_->crcCalcInputDataComboBox->setEnabled(true);
      ui_->crcCalcInputPlainTextEdit->setReadOnly(false);

      QString text;

      switch (crcCalcTab_.getInputDataType())
      {
        case CrcDataType::kDATATYPE_HEX_STRING:
          text = crcCalcTab_.directInputData().toHex(' ').toUpper();
          break;

        case CrcDataType::kDATATYPE_ASCII_STRING:
          text = QString(crcCalcTab_.directInputData());
          break;

        case CrcDataType::kDATATYPE_BINARY_STRING:
          text = utils::Bytes2BinaryStr(crcCalcTab_.directInputData());
          break;

        default:
          return;
      }

      ui_->crcCalcInputPlainTextEdit->setPlainText(text.toStdString().c_str());
      QString statusmsg = QString("Data size: %1 bytes").arg(crcCalcTab_.directInputData().size());
      statusBar()->showMessage(statusmsg);
    }
  }
} // MainWindow::on_crcCalcHexViewCheckBox_clicked


void
MainWindow::on_crcCalcInputPlainTextEdit_textChanged()
{
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_crcFinderSearchAllRadioButton_toggled(bool checked)
{
  if (checked)
  {
    // show data3 input box and XorIn/XorOut field
    ui_->crcFinderInputData3PlainTextEdit->show();
    ui_->crcFinderData3Line->show();
    ui_->crcFinderData3Label->show();

    ui_->crcFinderInitValueLabel->show();
    ui_->crcFinderInitValueLineEdit->show();

    ui_->crcFinderXorOutValueLineEdit->show();
    ui_->crcFinderXorOutValueLabel->show();

    ui_->crcFinderResultInitValueLineEdit->show();
    ui_->crcFinderResultInitValueLabel->show();

    ui_->crcFinderResultXorOutValueLineEdit->show();
    ui_->crcFinderResultXorOutValueLabel->show();

    crcFinderTab_.setSearchPolyOnly(false);
  }
} // MainWindow::on_crcFinderSearchAllRadioButton_toggled


void
MainWindow::on_paramRefoutCheckBox_toggled(bool checked)
{
  crcCalcTab_.setRefout(checked);
}


void
MainWindow::on_crcTabs_currentChanged(int index)
{
  QString statusMsg;

  switch (index)
  {
    case 0:

      switch (crcCalcTab_.state())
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

      switch (crcFinderTab_.state())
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

      break;

    default:
      ui_->statusBar->showMessage(tr("Ready"));
  } // switch

  ui_->statusBar->showMessage(statusMsg);
} // MainWindow::on_crcTabs_currentChanged


void
MainWindow::on_crcCalcInputDataComboBox_currentIndexChanged(int index)
{
  Q_UNUSED(index)

  // if the input is from file and file name is non-empty
  if (  ui_->crcCalcInputFromFileRadioButton->isChecked()
     && !ui_->crcCalcInputFilePathLineEdit->text().isEmpty())
  {
    QString filename = ui_->crcCalcInputFilePathLineEdit->text();

    if (filename.isEmpty())
    {
      return;
    }

    CrcDataType type = crcCalcGetCurrentDataTypeOption();

    switch (type)
    {
      case CrcDataType::kDATATYPE_HEX_STRING:
        // uncheck removal line ending and disable it, but allow hex view
        ui_->crcCalcRemoveLineEndingsCheckBox->setChecked(false);
        ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(false);
        ui_->crcCalcHexViewCheckBox->setEnabled(true);
        break;

      case CrcDataType::kDATATYPE_BINARY_DATA:
        // disable removal line endings and only hex view allow by default
        ui_->crcCalcRemoveLineEndingsCheckBox->setChecked(false);
        ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(false);
        ui_->crcCalcHexViewCheckBox->setEnabled(false);
        ui_->crcCalcHexViewCheckBox->setChecked(true);
        break;

      case CrcDataType::kDATATYPE_ASCII_STRING:
        ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(true);
        ui_->crcCalcRemoveLineEndingsCheckBox->setChecked(false);
        ui_->crcCalcHexViewCheckBox->setEnabled(true);
        break;

      default:
        return;
    } // switch

    ui_->crcCalcInputPlainTextEdit->clear();
    bool hexview  = ui_->crcCalcHexViewCheckBox->isChecked();
    bool ignorews = ui_->crcCalcRemoveLineEndingsCheckBox->isChecked();
    crcCalcUpdateFilePreview(filename, type, hexview, ignorews);
  }
  else if (  ui_->crcCalcDirectInputRadioButton->isChecked()
          && !ui_->crcCalcInputPlainTextEdit->toPlainText().isEmpty())
  {
  }
} // MainWindow::on_crcCalcInputDataComboBox_currentIndexChanged


void
MainWindow::on_paramRefinCheckBox_toggled(bool checked)
{
  crcCalcTab_.setRefin(checked);
}


void
MainWindow::crcCalcUpdateInputDataCombox(bool isFileInput)
{
  if (isFileInput)
  {
    ui_->crcCalcInputDataComboBox->setItemText(1, constants::kInputDataTypeMap[CrcDataType::kDATATYPE_BINARY_DATA]);
  }
  else
  {
    ui_->crcCalcInputDataComboBox->setItemText(1, constants::kInputDataTypeMap[CrcDataType::kDATATYPE_BINARY_STRING]);
  }
}


QByteArray
MainWindow::processCrcCalcDirectInputText()
{
  QByteArray  res;
  CrcDataType type = crcCalcGetCurrentDataTypeOption();


  switch (type)
  {
    case CrcDataType::kDATATYPE_HEX_STRING:
      res = QByteArray::fromHex(ui_->crcCalcInputPlainTextEdit->toPlainText().toUtf8());
      ui_->crcCalcInputPlainTextEdit->setPlainText(res.toHex(' ').toUpper().toStdString().c_str());
      break;

    case CrcDataType::kDATATYPE_ASCII_STRING:
      res = ui_->crcCalcInputPlainTextEdit->toPlainText().toUtf8();
      break;

    case CrcDataType::kDATATYPE_BINARY_STRING:
    {
      QByteArray text    = ui_->crcCalcInputPlainTextEdit->toPlainText().toUtf8();
      QByteArray hextext = utils::AsciiBinaryStr2HexStr(text);
      res = QByteArray::fromHex(hextext);
      QString    formatedText = utils::Bytes2BinaryStr(res);
      ui_->crcCalcInputPlainTextEdit->setPlainText(formatedText.toStdString().c_str());
      break;
    }

    default:
      return res;
  } // switch

  crcCalcTab_.setInputDataType(type);
  crcCalcTab_.setDirectInputData(res);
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
MainWindow::on_crcCalculationDone(const uint128_t &result, std::size_t totalsize, std::size_t processed, bool cancelled)
{
  m_crcCalcThread.quit();
  m_crcCalcThread.wait();

  quint64 hi, low;

  utils::decompose128(result, hi, low);
  QString resultstr = utils::uint128ToHexString(result, crcCalcTab_.getParamWidthValue());

  crcCalcTab_.setCrcResultHexStr(resultstr);
  crcCalcTab_.setCrcResultBinStr(utils::HexString2BinaryStr(resultstr));

  if (ui_->crcCalcResultNumSysComboBox->currentIndex() == 0)
  {
    ui_->crcCalcResultLineEdit->setText(crcCalcTab_.crcResultHexStr());
  }
  else
  {
    ui_->crcCalcResultLineEdit->setText(crcCalcTab_.crcResultBinStr());
  }

  ui_->crcCalcResultLineEdit->setReadOnly(true);

  ui_->crcCalcCalculatePushButton->setEnabled(true);
  ui_->crcCalcInputPlainTextEdit->setEnabled(true);

  if (ui_->crcCalcDirectInputRadioButton->isChecked())
  {
    ui_->crcCalcInputPlainTextEdit->setReadOnly(false);
  }

  ui_->crcCalcCalculatePushButton->setText("Calculate");
  ui_->crcCalcResultNumSysComboBox->setEnabled(true);

  if (!cancelled)
  {
    statusBar()->showMessage(QString(tr("Completed! Processed %1 of %2 bytes")).arg(processed).arg(totalsize));
  }
  else
  {
    statusBar()->showMessage(QString(tr("Cancelled! Processed %1 of %2 bytes")).arg(processed).arg(totalsize));
  }

  crcCalcTab_.setState(CrcSolverState::kSTATE_READY);
  // enable the buttons
  ui_->crcInputGrpBox->setEnabled(true);
  ui_->crcTypesGrpBox->setEnabled(true);
  ui_->crcOutputGrpBox->setEnabled(true);

  if (ui_->customAlgorithmRadioButton->isChecked())
  {
    ui_->crcParamGrpBox->setEnabled(true);
  }

  ui_->crcCalcResetPushButton->setEnabled(true);
} // MainWindow::on_crcCalculationDone


void
MainWindow::on_crcCpToClpBtn_clicked()
{
  clipboard_->setText(ui_->crcCalcResultLineEdit->text());
}


#if 0
void
MainWindow::on_crcmodelInfoCTabChanged(const CrcParams &crcmodel)
{
  crcCalcSolver_->setupCrcModel(crcCalcTab_.getAlgorithmParameters());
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
MainWindow::crcCalcGetCurrentDataTypeOption() const
{
  QString text = ui_->crcCalcInputDataComboBox->currentText();

  return constants::kInputDataTypeMap.key(text);
}


bool
MainWindow::textFileHasMultipleLines(const QString &filename)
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
MainWindow::getFileMimeType(const QString &filename)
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
MainWindow::getTxtFilePreview(const QString &filename, const qint64 requestsize, const bool ignoreCRLF)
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
MainWindow::getHexStringFilePreview(const QString &filename, const qint64 requestsize)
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
MainWindow::getBinrayFilePreview(const QString &filename, const qint64 requestsize)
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
MainWindow::crcCalcUpdateParamsGroupUI(const CrcParams &params) // TODO: do we need update all the parameters?
{
  QString text;

  text = QString::number(params.width);
  ui_->crcCalcParamWidthValueLineEdit->setText(text);

  text = utils::uint128ToHexString(utils::compose128(params.poly_h, params.poly), params.width);
  ui_->crcCalcParamPolyValueLineEdit->setText(text);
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
} // MainWindow::crcCalcUpdateParamsGroupUI


void
MainWindow::polyReprentationRadioButtonClicked(const CrcPolyRepr &rep)
{
  QString     activepoly;
  CrcPolyRepr activerep;

  crcCalcTab_.getActiveParamPolyString(activepoly, activerep);
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  if (activerep != rep)
  {
    // validate width value first
    QString widthstr = ui_->crcCalcParamWidthValueLineEdit->text();
    status = crcCalcTab_.setParamWidthString(widthstr);

    if (status != ErrorCode::kERROR_NO_ERROR)
    {
      // INDENT_DISABLE
            QMessageBox::critical(this,
                                  QCoreApplication::applicationName(),
                                  QString(tr("CRC width input '%1' is invalid:\n%2"))
                                      .arg(widthstr)
                                      .arg(ErrorCodeString(status)));
      // INDENT_ENABLE
      ui_->crcCalcParamWidthValueLineEdit->setFocus();
      return;
    }

    QString polystr = ui_->crcCalcParamPolyValueLineEdit->text().trimmed();

    if (polystr.isEmpty())
    {
      crcCalcTab_.setActivePolyRep(rep);
      return;
    }

    status = crcCalcTab_.setParamPolyString(polystr, activerep);

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
      QString txt = crcCalcTab_.getParamPolyString(rep);
      ui_->crcCalcParamPolyValueLineEdit->setText(txt);
      crcCalcTab_.setActivePolyRep(rep);
      crcCalcTab_.setActivePolyStr(txt);
      crcCalcTab_.setParamPolyString(txt, rep);
    }
    else
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            tr("CRC polynomial input '%1' is invalid:\n%2").arg(polystr).arg(ErrorCodeString(status)));
      ui_->crcCalcParamPolyValueLineEdit->setFocus();
      setPolyRepRadioButtonChecked(crcCalcTab_.activePolyRep());
    }
  }
} // MainWindow::polyReprentationRadioButtonClicked


void
MainWindow::on_crcCalcResetPushButton_clicked()
{
  if (crcCalcTab_.algorithms().size() > 0)
  {     /* update the crc parameter field based on the first one */
    crcCalcTab_.setAlgorithmParameters(crcCalcTab_.algorithms()[0]);

    // set to use predefined crc models
    ui_->predefinedAlgorithmsRadioButton->setChecked(true);
    ui_->algorithmsComboBox->setCurrentIndex(0);
    crcCalcUpdateParamsGroupUI(crcCalcTab_.getAlgorithmParameters());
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
    crcCalcUpdateParamsGroupUI(t);
  }

  // reset all the values
  crcCalcTab_.setInputFileDir(".");
  crcCalcTab_.setInputFileName("");
  crcCalcTab_.clearInputData();
  crcCalcTab_.setCrcResultVal(0);
  crcCalcTab_.setCrcResultHexStr("");
  crcCalcTab_.setCrcResultBinStr("");

  ui_->crcCalcDirectInputRadioButton->setChecked(true);
  ui_->crcCalcInputFilePathLineEdit->clear();
  ui_->crcCalcResultLineEdit->clear();
  ui_->crcCalcInputPlainTextEdit->setReadOnly(false);
  ui_->crcCalcInputPlainTextEdit->setPlainText("123456789");
  ui_->crcCalcHexViewCheckBox->setChecked(false);
  ui_->crcCalcInputDataComboBox->setCurrentIndex(0);
  ui_->crcCalcInputDataComboBox->setEnabled(true);
  ui_->crcCalcCalculatePushButton->setEnabled(true);
  ui_->crcCalcResultNumSysComboBox->setCurrentIndex(0);
} // MainWindow::on_crcCalcResetPushButton_clicked


void
MainWindow::on_crcCalcSaveResultPushButton_clicked()
{
  if (ui_->crcCalcResultLineEdit->text().replace(" ", "").length() == 0)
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
  contents += "Width                     : " + QString::number(crcCalcTab_.widthValue()) + "\n";

  switch (crcCalcTab_.activePolyRep())
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      contents += "Polynomial                : 0x" + utils::uint128ToHexString(crcCalcTab_.normalPolyValue(),
                                                                               crcCalcTab_.widthValue()) + "\n";
      contents += "Polynomial representation : Normal\n";
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      contents += "Polynomial                : 0x" + utils::uint128ToHexString(crcCalcTab_.reversedPolyValue(),
                                                                               crcCalcTab_.widthValue()) + "\n";

      contents += "Polynomial representation : Reversed\n";

      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      contents += "Polynomial                : 0x" + utils::uint128ToHexString(crcCalcTab_.reciprocalPolyValue(),
                                                                               crcCalcTab_.widthValue()) + "\n";
      contents += "Polynomial representation : Reciprocal\n";

      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      contents += "Polynomial                : 0x" + utils::uint128ToHexString(crcCalcTab_.koopmanPolyValue(),
                                                                               crcCalcTab_.widthValue()) + "\n";
      contents += "Polynomial representation : Reversed reciprocal (Koopman notation)\n";

      break;

    default:
      contents += "Polynomial                : 0x" + utils::uint128ToHexString(crcCalcTab_.normalPolyValue(),
                                                                               crcCalcTab_.widthValue()) + "\n";
      contents += "Polynomial representation : Unknown\n";
  } // switch

  if (crcCalcTab_.activeInitIsDirect())
  {
    contents += "Initial Value             : 0x" + utils::uint128ToHexString(crcCalcTab_.directInitValue(),
                                                                             crcCalcTab_.widthValue()) + "\n";
    contents += "Initial Value type        : Direct\n";
  }
  else
  {
    contents += "Initial Value             : 0x" + utils::uint128ToHexString(crcCalcTab_.nondirectInitValue(),
                                                                             crcCalcTab_.widthValue()) + "\n";
    contents += "Initial Value type        : Non-direct\n";
  }

  contents += "Final Xor Value           : " + utils::uint128ToHexString(crcCalcTab_.xorOutValue(),
                                                                         crcCalcTab_.widthValue()) + "\n";

  if (crcCalcTab_.reflectInput())
  {
    contents += "Input reflected           : true\n";
  }
  else
  {
    contents += "Input reflected           : false\n";
  }

  if (crcCalcTab_.reflectOutput())
  {
    contents += "Output reflected          : true\n";
  }
  else
  {
    contents += "Output reflected          : false\n";
  }

  contents += "\n\n";


  contents += "Data:\n";

  if (crcCalcTab_.getInputDataFromFile())
  {
    contents += "Data File: " + crcCalcTab_.getInputFileName();
  }
  else
  {
    contents += "Data Input: ";

    switch (crcCalcTab_.getInputDataType())
    {
      case CrcDataType::kDATATYPE_ASCII_STRING:
        contents += QString(crcCalcTab_.directInputData().toStdString().c_str());
        break;

      case CrcDataType::kDATATYPE_BINARY_STRING:
        contents += utils::Bytes2BinaryStr(crcCalcTab_.directInputData());
        break;

      case CrcDataType::kDATATYPE_HEX_STRING:
        contents += crcCalcTab_.directInputData().toHex(' ').toUpper();
        break;

      default:
        break;
    }
  }

  contents += "\n";
  contents += "Data Type : " + constants::kInputDataTypeMap[crcCalcTab_.getInputDataType()] + "\n";
  contents += "\n";
  contents += "CRC Value (HEX): 0x" + crcCalcTab_.crcResultHexStr();
  contents += "\n";

  contents += "CRC Value (BIN): " + crcCalcTab_.crcResultBinStr();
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
} // MainWindow::on_crcCalcSaveResultPushButton_clicked


bool
MainWindow::crcCalcWidthInputIsValid()
{
  ErrorCode status   = ErrorCode::kERROR_NO_ERROR;
  QString   widthstr = ui_->crcCalcParamWidthValueLineEdit->text().trimmed();

  status = crcCalcTab_.setParamWidthString(widthstr);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    // rewrite the input
    ui_->crcCalcParamWidthValueLineEdit->setText(QString::number(crcCalcTab_.getParamWidthValue(), 10));
    return true;
  }
  else
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC width input '%1' is invalid:\n%2")).arg(widthstr).arg(ErrorCodeString(status)));
    ui_->crcCalcParamWidthValueLineEdit->setFocus();
    return false;
  }
}


bool
MainWindow::crcCalcPolyInputIsValid()
{
  QString     pstr = ui_->crcCalcParamPolyValueLineEdit->text().trimmed();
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

  status = crcCalcTab_.setParamPolyString(pstr, rep);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    QString txt = crcCalcTab_.getParamPolyString(rep);
    ui_->crcCalcParamPolyValueLineEdit->setText(txt);
    return true;
  }
  else
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC polynomial input '%1' is invalid:\n%2")).arg(pstr).arg(ErrorCodeString(
                                                                                                   status)));
    ui_->crcCalcParamPolyValueLineEdit->setFocus();
    return false;
  }
} // MainWindow::crcCalcPolyInputIsValid


bool
MainWindow::crcCalcInitInputIsValid()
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

  ErrorCode status = crcCalcTab_.setParamInitString(istr, isdirect);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    ui_->paramInitValueLineEdit->setText(crcCalcTab_.getParamInitString(isdirect));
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
} // MainWindow::crcCalcInitInputIsValid


bool
MainWindow::crcCalcXorOutInputIsValid()
{
  QString   xstr   = ui_->paramXorOutValueLineEdit->text();
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  status = crcCalcTab_.setParamXorOutString(xstr);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    ui_->paramXorOutValueLineEdit->setText(crcCalcTab_.getParamXorOutString());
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
MainWindow::on_crcCalcCalculatePushButton_clicked()
{
  if (crcCalcTab_.state() == CrcSolverState::kSTATE_WORKING)
  {
    if (m_crcCalcThread.isRunning())
    {
      m_crcCalcThread.requestInterruption();
    }

    return;
  }

  if (  !crcCalcWidthInputIsValid()
     || !crcCalcPolyInputIsValid()
     || !crcCalcInitInputIsValid()
     || !crcCalcXorOutInputIsValid())
  {
    return;
  }

  // now the model parameters are validated.
  // update the model name
  if (ui_->predefinedAlgorithmsRadioButton->isChecked() == false)
  {
    crcCalcTab_.setAlgorithmName(crcCalcTab_.generateCustomAlgorithmName());
    crcCalcSolver_->setupCrcModel(crcCalcTab_.getAlgorithmParameters());
    uint128_t check = crcCalcSolver_->calculateCheck();
    ui_->paramCheckValueLineEdit->setText(utils::uint128ToHexString(check, crcCalcTab_.getParamWidthValue()));
    crcCalcTab_.setParamCheckValue(check);
  }

  // updateCRCParamsGroupUI(m_crctab.getAlgorithmParameters());

  // data is from file
  std::size_t flag = 0;

  if (ui_->crcCalcInputFromFileRadioButton->isChecked())
  {
    if (!crcCalcValidateInputFilename())
    {
      return;
    }

    crcCalcTab_.setInputDataFromFile(true);
    crcCalcTab_.setInputFileName(ui_->crcCalcInputFilePathLineEdit->text().trimmed());
    crcCalcTab_.setInputDataType(ui_->crcCalcInputDataComboBox->currentText());
    flag |= constants::kFlagInputFromFile;
    LOG_TRACE("Input file %s is validated", ui_->crcCalcInputFilePathLineEdit->text().toStdString().c_str());

    // check if  we need ignore the newline characters
    if (ui_->crcCalcRemoveLineEndingsCheckBox->isChecked())
    {
      flag |= constants::kFlagRemoveLineEndings;
      LOG_INFO("set flag kFlagRemoveLineEndings");
    }

    ui_->crcCalcResultLineEdit->setText("calculating ...");

    // disable the GUI input
    ui_->crcCalcCalculatePushButton->setText("Stop");
    ui_->crcCalcInputPlainTextEdit->setReadOnly(true);
    ui_->crcCalcResultNumSysComboBox->setEnabled(false);

    // disable the buttons
    ui_->crcInputGrpBox->setEnabled(false);
    ui_->crcTypesGrpBox->setEnabled(false);
    ui_->crcOutputGrpBox->setEnabled(false);

    if (ui_->customAlgorithmRadioButton->isChecked())
    {
      ui_->crcParamGrpBox->setEnabled(false);
    }

    ui_->crcCalcResetPushButton->setEnabled(false);

    // start calculation
    runCrcCalculationThread(crcCalcTab_.getAlgorithmParameters(),
                            crcCalcTab_.getInputFileName(),
                            crcCalcTab_.getInputDataType(),
                            QByteArray(),
                            flag);
  }
  else
  {   // data is from direct input plaintextedit
    QByteArray text = processCrcCalcDirectInputText();

    if (crcCalcTab_.directInputData().size() == 0)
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

    ui_->crcCalcResetPushButton->setEnabled(false);

    runCrcCalculationThread(crcCalcTab_.getAlgorithmParameters(),
                            "",
                            CrcDataType::kDATATYPE_ASCII_STRING,
                            crcCalcTab_.directInputData(),
                            flag);
  }
} // MainWindow::on_crcCalcCalculatePushButton_clicked


void
MainWindow::on_predefinedAlgorithmsRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui_->crcParamGrpBox->setEnabled(false);
    ui_->algorithmsComboBox->setEnabled(true);
    ui_->crcCheckValueLabel->setEnabled(true);
    ui_->crcCalcResultLineEdit->clear();
    int index = ui_->algorithmsComboBox->currentIndex();

    if (crcCalcTab_.algorithms().size())
    {
      crcCalcTab_.setAlgorithmParameters(crcCalcTab_.algorithms()[index]);
      crcCalcUpdateParamsGroupUI(crcCalcTab_.getAlgorithmParameters());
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
  ui_->crcCalcResultLineEdit->clear();

  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
  }
}


void
MainWindow::on_polyReciprocalRepRadioButton_clicked(bool checked)
{
  ui_->crcCalcResultLineEdit->clear();

  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL);
  }
}


void
MainWindow::on_polyReversedRepRadioButton_clicked(bool checked)
{
  ui_->crcCalcResultLineEdit->clear();

  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_REVERSED);
  }
}


void
MainWindow::on_polyKoopmanRepRadioButton_clicked(bool checked)
{
  ui_->crcCalcResultLineEdit->clear();

  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN);
  }
}


void
MainWindow::on_algorithmsComboBox_currentIndexChanged(const int index)
{
  if (crcCalcTab_.algorithms().size())
  {
    crcCalcTab_.setAlgorithmParameters(crcCalcTab_.algorithms()[index]);
    crcCalcUpdateParamsGroupUI(crcCalcTab_.getAlgorithmParameters());
    // clear current calculation result
    ui_->crcCalcResultLineEdit->clear();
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
    ui_->crcCalcResultLineEdit->clear();
    crcCalcTab_.setAlgorithmName(QString("custom"));
    crcCalcTab_.setParamCheckString(QString("0"));
  }
}


void
MainWindow::initValueTypeRadioButtonClicked(const bool &isdirect)
{
  ErrorCode status     = ErrorCode::kERROR_NO_ERROR;
  bool      currentint = crcCalcTab_.activeInitIsDirect();

  if (currentint != isdirect)
  {
    // validate width value
    QString widthstr = ui_->crcCalcParamWidthValueLineEdit->text();

    status = crcCalcTab_.setParamWidthString(widthstr);

    if (status != ErrorCode::kERROR_NO_ERROR)
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC width input '%1' is invalid:\n%1")).arg(widthstr).arg(ErrorCodeString(
                                                                                                    status)));
      ui_->crcCalcParamWidthValueLineEdit->setFocus();
      setCrcCalcInitRadioButtonChecked(currentint);
      return;
    }

    // validate polynominal value
    QString polystr = ui_->crcCalcParamPolyValueLineEdit->text();

    if (crcCalcTab_.setParamPolyString(polystr, getCurrentSelectedPolyRep()) != ErrorCode::kERROR_NO_ERROR)
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC polynominal input '%1' is invalid!")).arg(polystr));
      ui_->crcCalcParamPolyValueLineEdit->setFocus();
      setCrcCalcInitRadioButtonChecked(currentint);
      return;
    }

    // validate the initial value now
    QString   initstr = ui_->paramInitValueLineEdit->text().trimmed();
    ErrorCode status  = crcCalcTab_.setParamInitString(initstr, crcCalcTab_.activeInitIsDirect());

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
      QString txt = crcCalcTab_.getParamInitString(isdirect);
      ui_->paramInitValueLineEdit->setText(txt);
      crcCalcTab_.setParamInitString(txt, isdirect);
    }
    else
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC init input '%1' is invalid:\n%2")).arg(initstr).arg(ErrorCodeString(status)));
      ui_->paramInitValueLineEdit->setFocus();
      setCrcCalcInitRadioButtonChecked(currentint);
    }
  }
} // MainWindow::initValueTypeRadioButtonClicked


void
MainWindow::on_nondirectInitRadioButton_clicked(bool checked)
{
  ui_->crcCalcResultLineEdit->clear();

  if (checked)
  {
    initValueTypeRadioButtonClicked(false);
  }
}


void
MainWindow::on_directInitRadioButton_clicked(bool checked)
{
  ui_->crcCalcResultLineEdit->clear();

  if (checked)
  {
    initValueTypeRadioButtonClicked(true);
  }
}


bool
MainWindow::crcCalcValidateInputFilename()
{
  /* check the file exists or not */
  QString fileName = ui_->crcCalcInputFilePathLineEdit->text();

  if (fileName.isEmpty())
  {
    QMessageBox::critical(this, QCoreApplication::applicationName(), tr("Input File Name Is Empty!"));
    return false;
  }

  if (QFileInfo(fileName).exists())
  {
    crcCalcTab_.setInputFileDir(QFileInfo(fileName).path());
    crcCalcTab_.setInputFileName(fileName);
  }
  else
  {
    crcCalcTab_.setInputFileDir(".");
    crcCalcTab_.setInputFileName("");
    QString msg = QString("File Does Not Exist: ") + fileName;

    QMessageBox::critical(this, QCoreApplication::applicationName(), tr(msg.toStdString().c_str()));
    return false;
  }

  return true;
} // MainWindow::crcCalcValidateInputFilename


void
MainWindow::crcCalcUpdateFilePreview(const QString     &filename,
                                     const CrcDataType type,
                                     const bool        hexview,
                                     const bool        ignorews)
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
    ui_->crcCalcInputPlainTextEdit->setPlainText(oba.toStdString().c_str());
  }
  else
  {
    ui_->crcCalcInputPlainTextEdit->setPlainText(outputstring.toStdString().c_str());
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
} // MainWindow::crcCalcUpdateFilePreview


void
MainWindow::runCrcCalculationThread(const CrcParams   &model,
                                    const QString     &filename,
                                    const CrcDataType filetype,
                                    const QByteArray  &data,
                                    const std::size_t flag)
{
  //// enable the progress bar
  // m_progressBar->hide();
  // m_progressBar->setRange(0, 100);
  // m_progressBar->setValue(0);
  // m_progressBar->showNormal();

  crcCalcSolver_->setupCrcModel(model);
  crcCalcSolver_->moveToThread(&m_crcCalcThread);
  m_crcCalcThread.start();
  crcCalcTab_.setState(CrcSolverState::kSTATE_WORKING);
  emit startCrcCalculationSig(filename, filetype, data, flag);
}


void
MainWindow::on_crcCalcInputFromFileRadioButton_toggled(bool checked)
{
  if (checked)
  {
    crcCalcTab_.setInputFileDir("");
    crcCalcTab_.setInputFileName("");
    crcCalcTab_.setInputFileBaseDir("");
    crcCalcTab_.setInputDataFromFile(true);
    // reset input data type combox
    crcCalcUpdateInputDataCombox(true);
    ui_->crcCalcInputDataComboBox->setCurrentIndex(0);
    ui_->crcCalcInputDataComboBox->setEnabled(true);

    // enable file input related gadgets
    ui_->crcCalcOpenFilePushButton->setEnabled(true);
    ui_->crcCalcInputFilePathLineEdit->setEnabled(true);
    ui_->crcCalcInputFilePathLineEdit->setReadOnly(true);
    ui_->crcCalcInputFilePathLineEdit->clear();

    // clean previous review text
    ui_->crcCalcInputPlainTextEdit->clear();
    ui_->crcCalcInputPlainTextEdit->setReadOnly(true);

    ui_->crcCalcHexViewCheckBox->setEnabled(true);
    ui_->crcCalcHexViewCheckBox->setChecked(false);

    // enable this gadget
    ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(true);
    ui_->crcCalcCalculatePushButton->setEnabled(true);

    // clear the status bar message
    statusBar()->clearMessage();
  }
} // MainWindow::on_crcCalcInputFromFileRadioButton_toggled


void
MainWindow::on_crcCalcDirectInputRadioButton_toggled(bool checked)
{
  if (checked)
  {
    // disable the file input options
    crcCalcUpdateInputDataCombox(false);
    ui_->crcCalcInputFilePathLineEdit->setDisabled(true);
    ui_->crcCalcOpenFilePushButton->setDisabled(true);
    ui_->crcCalcInputFilePathLineEdit->clear();
    ui_->crcCalcInputDataComboBox->setEnabled(true);
    ui_->crcCalcInputDataComboBox->setCurrentIndex(0);

    // clear the input area
    ui_->crcCalcInputPlainTextEdit->clear();
    ui_->crcCalcInputPlainTextEdit->setReadOnly(false);
    ui_->crcCalcInputPlainTextEdit->setEnabled(true);

    // clear the input data
    crcCalcTab_.setInputFileName("");
    crcCalcTab_.setDirectInputData("");
    crcCalcTab_.setDirectInputPreviewData("");
    crcCalcTab_.setInputDataFromFile(false);

    // clear the result fields
    ui_->crcCalcResultLineEdit->clear();

    // clear the status bar message
    statusBar()->clearMessage();

    // disable this gadget
    ui_->crcCalcRemoveLineEndingsCheckBox->setChecked(false);
    ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(false);

    // enable hex review
    ui_->crcCalcHexViewCheckBox->setEnabled(true);
    ui_->crcCalcHexViewCheckBox->setChecked(false);
  }
} // MainWindow::on_crcCalcDirectInputRadioButton_toggled


void
MainWindow::on_crcCalcOpenFilePushButton_clicked()
{
  QString filename = QFileDialog::getOpenFileName(this, tr("Open a File"), crcCalcTab_.getInputFileDir());

  crcCalcTab_.setInputFileName(filename);

  if (!filename.isEmpty())
  {
    LOG_TRACE("opening file %s", filename.toStdString().c_str());
    crcCalcTab_.setInputFileDir(QFileInfo(crcCalcTab_.getInputFileName()).path());
    ui_->crcCalcInputFilePathLineEdit->setText(filename);

    CrcDataType datatype   = crcCalcGetCurrentDataTypeOption();
    bool        ignoreCRLF = ui_->crcCalcRemoveLineEndingsCheckBox->isChecked();
    bool        hexview    = ui_->crcCalcHexViewCheckBox->isChecked();

    ui_->crcCalcInputPlainTextEdit->clear();

    switch (datatype)
    {
      case CrcDataType::kDATATYPE_HEX_STRING:
        ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(false);
        ui_->crcCalcHexViewCheckBox->setEnabled(true);
        break;

      case CrcDataType::kDATATYPE_BINARY_DATA:
        ui_->crcCalcRemoveLineEndingsCheckBox->setEnabled(false);
        ui_->crcCalcHexViewCheckBox->setChecked(true);
        ui_->crcCalcHexViewCheckBox->setEnabled(false);
        break;

      case CrcDataType::kDATATYPE_ASCII_STRING:
        ui_->crcCalcHexViewCheckBox->setEnabled(true);
        break;

      default:
        return;
    }

    LOG_TRACE("calling crcCalcUpdateFilePreview");
    crcCalcUpdateFilePreview(filename, datatype, hexview, ignoreCRLF);
  }
  else
  {
    qDebug("there is no file opened");
  }
} // MainWindow::on_crcCalcOpenFilePushButton_clicked


void
MainWindow::on_crcCalcRemoveLineEndingsCheckBox_clicked(bool checked)
{
  QString     filename = ui_->crcCalcInputFilePathLineEdit->text().trimmed();
  CrcDataType datatype = crcCalcGetCurrentDataTypeOption();
  QString     filemime = getFileMimeType(filename);
  bool        ignorews = checked;
  bool        hexview  = ui_->crcCalcHexViewCheckBox->isChecked();

  // if input is from file, do preview first
  qDebug("on_crcCalcRemoveLineEndingsCheckBox_clicked");

  if (ui_->crcCalcInputFromFileRadioButton->isChecked())
  {
    if (filename.isEmpty())
    {
      return;
    }

    LOG_TRACE("checked = %d", checked);
    crcCalcUpdateFilePreview(filename, datatype, hexview, ignorews);
  }
} // MainWindow::on_crcCalcRemoveLineEndingsCheckBox_clicked


void
MainWindow::on_crcCalcParamWidthValueLineEdit_textChanged(const QString &arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_crcCalcParamPolyValueLineEdit_textChanged(const QString &arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_paramInitValueLineEdit_textChanged(const QString &arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_paramXorOutValueLineEdit_textChanged(const QString &arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_paramCheckValueLineEdit_textChanged(const QString &arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_crcCalcInputFilePathLineEdit_textChanged(const QString &arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_paramRefinCheckBox_stateChanged(int arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}


void
MainWindow::on_paramRefoutCheckBox_stateChanged(int arg1)
{
  Q_UNUSED(arg1);
  ui_->crcCalcResultLineEdit->clear();
}
