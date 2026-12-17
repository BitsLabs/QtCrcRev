// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <QFileDialog>
#include <QMessageBox>
#include <QRegularExpression>

#include "crccalctab.h"

#include "crc_utils.h"
#include "constants.h"
#include "error_code.h"

using uint128_t = boost::multiprecision::uint128_t;

CrcCalcTab::CrcCalcTab()
{
  solver_ = new (std::nothrow) CrcSolver;
  Q_ASSERT(solver_);

  thread_ = new (std::nothrow) QThread;
  Q_ASSERT(thread_);
  thread_->setObjectName("crc_calulator_thread");
  solver_->moveToThread(thread_);
}


CrcCalcTab::~CrcCalcTab()
{
  thread_->requestInterruption();
  thread_->quit();
  thread_->wait();
  delete solver_;
  delete thread_;
}


ErrorCode
CrcCalcTab::setParamWidthString(const QString& widthstr)
{
  QString ws = normalizeHexString(widthstr, true);
  bool ok = false;
  auto width = static_cast<qint32>(ws.toInt(&ok, 10));
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  if (ok)
  {
    if ((width <= 128) && (width >= 2))
    {
      widthStr_ = ws;
      inputParams_.width = static_cast<quint8>(width);
      widthValue_ = static_cast<quint8>(width);

      const quint8 w = width;

      setMaskAndHighBitValue(w);
      status = ErrorCode::kERROR_NO_ERROR;
    }
    else
    {
      status = ErrorCode::kERROR_CRC_CALCULATOR_WIDTH_VALUE_IS_OUT_OF_RANGE;
    }
  }
  else
  {
    status = ErrorCode::kERROR_CRC_WIDTH_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  return status;
} // CrcCalcTab::setParamWidthString


ErrorCode
CrcCalcTab::setParamPolyString(const QString& polystr, const CrcPolyRepr& rep)
{
  bool ok = false;
  QString pstr = normalizeHexString(polystr, true);
  uint128_t poly = utils::hexStringtoUint128(ok, pstr);

  if (ok)
  {
    if (!poly)
    {
      return ErrorCode::kERROR_CRC_POLYNOMIAL_HAS_EMPTY_VALUE;
    }

    if (poly != (poly & crcMask_))
    {
      return ErrorCode::kERROR_CRC_POLYNOMIAL_VALUE_IS_OUT_OF_RANGE;
    }

    updateAllPolynomials(poly, rep);

    if ((normalPolyValue_ & 0x01) == 0)
    {
      return ErrorCode::kERROR_CRC_POLYNOMIAL_NORMAL_LAST_BIT_IS_NOT_SET;
    }

    activePolyStr_ = pstr;
    activePolyValue_ = poly;
    activePolyRep_ = rep;
    inputParams_.poly = static_cast<quint64>(normalPolyValue_ & (~Q_UINT64_C(0)));
    inputParams_.poly_h = static_cast<quint64>(normalPolyValue_ >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_POLYNOMIAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
} // CrcCalcTab::setParamPolyString


ErrorCode
CrcCalcTab::setParamInitString(const QString& initstr, bool isdirect)
{
  QString istr = normalizeHexString(initstr, true);
  bool ok = false;
  uint128_t initvalue = utils::hexStringtoUint128(ok, istr);

  if (ok)
  {
    if (initvalue != (initvalue & crcMask_))
    {
      return ErrorCode::kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE;
    }

    updateAllInitialsValue(initvalue, isdirect);
    activeInitValue_ = initvalue;
    activeInitStr_ = istr;
    activeInitIsDirect_ = isdirect;
    inputParams_.init = static_cast<quint64>(directInitValue_ & (~Q_UINT64_C(0)));
    inputParams_.init_h = static_cast<quint64>(directInitValue_ >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
} // CrcCalcTab::setParamInitString


ErrorCode
CrcCalcTab::setParamXorOutString(const QString& xorstr)
{
  QString xstr = normalizeHexString(xorstr, true);
  bool ok = false;
  uint128_t xorval = utils::hexStringtoUint128(ok, xstr);

  if (ok)
  {
    if (xorval != (xorval & crcMask_))
    {
      return ErrorCode::kERROR_CRC_XOROUT_VALUE_IS_OUT_OF_RANGE;
    }

    xorOutValue_ = xorval;
    xorOutStr_ = xstr;
    inputParams_.xorout = static_cast<quint64>(xorOutValue_ & (~Q_UINT64_C(0)));
    inputParams_.xorout_h = static_cast<quint64>(xorOutValue_ >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
} // CrcCalcTab::setParamXorOutString


void
CrcCalcTab::setInputDataType(const CrcDataType type)
{
  inputDataType_ = type;
}


void
CrcCalcTab::setInputDataType(const QString& dataType)
{
  inputDataType_ = constants::kInputDataTypeMap.key(dataType, CrcDataType::kDATATYPE_UNKNOWN);
}


void
CrcCalcTab::setInputDataFromFile(bool fromfile)
{
  inputDataFromFile_ = fromfile;
}


bool
CrcCalcTab::getInputDataFromFile() const
{
  return inputDataFromFile_;
}


void
CrcCalcTab::setInputFileName(const QString& file_name)
{
  inputFileName_ = file_name;
}


void
CrcCalcTab::setInputFileName(const char *file_name)
{
  inputFileName_ = QString(file_name);
}


QString
CrcCalcTab::getInputFileName() const
{
  return inputFileName_;
}


void
CrcCalcTab::setAlgorithmName(const QString& name)
{
  inputParams_.name = name;
}


QString
CrcCalcTab::generateCustomAlgorithmName() const
{
  return "CRC-" + widthStr_ + "-poly-" + getParamPolyString(activePolyRep_);
}


void
CrcCalcTab::setAlgorithmParameters(const CrcInputParams& params)
{
  inputParams_ = params;
  widthStr_ = QString::number(params.width, 10);
  widthValue_ = params.width;
  setMaskAndHighBitValue(widthValue_);
  reflectInput_ = params.refin;
  reflectOutput_ = params.refout;

  activePolyValue_ = utils::compose128(params.poly_h, params.poly);
  activePolyRep_ = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
  updateAllPolynomials(activePolyValue_, CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
  activeInitValue_ = utils::compose128(params.init_h, params.init);
  activeInitIsDirect_ = true;
  updateAllInitialsValue(activeInitValue_, true);

  xorOutValue_ = utils::compose128(params.xorout_h, params.xorout);
}


void
CrcCalcTab::setParamCheckString(const QString& str)
{
  checkStr_ = str;

  bool ok = false;

  checkValue_ = utils::hexStringtoUint128(ok, str);
  utils::decompose128(checkValue_, inputParams_.check_h, inputParams_.check);
}


void
CrcCalcTab::setInputParamCheckValue(const uint128_t& check)
{
  checkStr_ = utils::uint128ToHexString(check, widthValue_);
  utils::decompose128(check, inputParams_.check_h, inputParams_.check);
}


void
CrcCalcTab::clearInputData()
{
  directInputPreviewData_.clear();
}


CrcInputParams
CrcCalcTab::getInputParams() const
{
  return inputParams_;
}


quint8
CrcCalcTab::getParamWidthValue() const
{
  return widthValue_;
}


void
CrcCalcTab::updateAllPolynomials(uint128_t& poly, const CrcPolyRepr& rep)
{
  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      normalPolyValue_ = poly;
      reversedPolyValue_ = utils::polyNormal2Reversed128(normalPolyValue_, inputParams_.width);
      reciprocalPolyValue_ = utils::polyNormal2Reciprocal128(normalPolyValue_, inputParams_.width);
      koopmanPolyValue_ = utils::polyNormal2Koopman128(normalPolyValue_, inputParams_.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      reversedPolyValue_ = poly;
      normalPolyValue_ = utils::polyReversed2Normal128(reversedPolyValue_, inputParams_.width);
      reciprocalPolyValue_ = utils::polyNormal2Reciprocal128(normalPolyValue_, inputParams_.width);
      koopmanPolyValue_ = utils::polyNormal2Koopman128(normalPolyValue_, inputParams_.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      reciprocalPolyValue_ = poly;
      normalPolyValue_ = utils::polyReciprocal2Normal128(reciprocalPolyValue_, inputParams_.width);
      reversedPolyValue_ = utils::polyNormal2Reversed128(normalPolyValue_, inputParams_.width);
      koopmanPolyValue_ = utils::polyNormal2Koopman128(normalPolyValue_, inputParams_.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      koopmanPolyValue_ = poly;
      normalPolyValue_ = utils::polyKoopman2Normal128(koopmanPolyValue_, inputParams_.width);
      reversedPolyValue_ = utils::polyNormal2Reversed128(normalPolyValue_, inputParams_.width);
      reciprocalPolyValue_ = utils::polyNormal2Reciprocal128(normalPolyValue_, inputParams_.width);
      break;

    default:
      return;
  }   // switch
} // CrcCalcTab::updateAllPolynomials


void
CrcCalcTab::setMaskAndHighBitValue(const quint8& width)
{
  if ((width <= 1) || (width > constants::kMaxCrcAlgorithmWidth))
  {
    crcMask_ = 0;
    highBit_ = 0;
    return;
  }

  crcMask_ = (((static_cast<uint128_t>(1) << (width - 1)) - 1) << 1) | 1;
  highBit_ = static_cast<uint128_t>(1) << (width - 1);
}


QString
CrcCalcTab::getParamPolyString(const CrcPolyRepr& rep) const
{
  uint128_t poly;

  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      poly = normalPolyValue_;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      poly = reversedPolyValue_;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      poly = reciprocalPolyValue_;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      poly = koopmanPolyValue_;
      break;

    default:
      poly = 0;
  }

  return utils::uint128ToHexString(poly, inputParams_.width);
} // CrcCalcTab::getParamPolyString


void
CrcCalcTab::updateAllInitialsValue(uint128_t& init, bool isdirect)
{
  if (isdirect)
  {
    directInitValue_ = init;
    nondirectInitValue_ = utils::DirectInit2NondirectInit128(normalPolyValue_, directInitValue_, inputParams_.width);
  }
  else
  {
    nondirectInitValue_ = init;
    directInitValue_ = utils::NondirectInit2DirectInit128(normalPolyValue_, nondirectInitValue_, inputParams_.width);
  }
}


QString
CrcCalcTab::normalizeHexString(const QString& hexstr, bool removeleadingzero) const
{
  QRegularExpression re;
  QString res = hexstr;

  if (removeleadingzero)
  {
    re.setPattern("^0+|0x| ");
  }
  else
  {
    re.setPattern("0x| ");
  }

  re.setPatternOptions(QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
  res.replace(re, "");
  return res;
}


QThread *
CrcCalcTab::thread() const
{
  return thread_;
}


CrcSolver *
CrcCalcTab::solver() const
{
  return solver_;
}


QString
CrcCalcTab::inputFileBaseDir() const
{
  return inputFileBaseDir_;
}


void
CrcCalcTab::setInputFileBaseDir(const QString& inputFileBaseDir)
{
  inputFileBaseDir_ = inputFileBaseDir;
}


quint8
CrcCalcTab::widthValue() const
{
  return widthValue_;
}


uint128_t
CrcCalcTab::reversedPolyValue() const
{
  return reversedPolyValue_;
}


uint128_t
CrcCalcTab::reciprocalPolyValue() const
{
  return reciprocalPolyValue_;
}


uint128_t
CrcCalcTab::koopmanPolyValue() const
{
  return koopmanPolyValue_;
}


uint128_t
CrcCalcTab::directInitValue() const
{
  return directInitValue_;
}


uint128_t
CrcCalcTab::nondirectInitValue() const
{
  return nondirectInitValue_;
}


uint128_t
CrcCalcTab::xorOutValue() const
{
  return xorOutValue_;
}


uint128_t
CrcCalcTab::checkValue() const
{
  return checkValue_;
}


void
CrcCalcTab::setCheckValue(const uint128_t& checkValue)
{
  checkValue_ = checkValue;
}


uint128_t
CrcCalcTab::crcMask() const
{
  return crcMask_;
}


uint128_t
CrcCalcTab::highBit() const
{
  return highBit_;
}


uint128_t
CrcCalcTab::normalPolyValue() const
{
  return normalPolyValue_;
}


uint128_t
CrcCalcTab::activePolyValue() const
{
  return activePolyValue_;
}


CrcInputParams
CrcCalcTab::inputParams() const
{
  return inputParams_;
}


bool
CrcCalcTab::activeInitIsDirect() const
{
  return activeInitIsDirect_;
}


bool
CrcCalcTab::reflectOutput() const
{
  return reflectOutput_;
}


bool
CrcCalcTab::reflectInput() const
{
  return reflectInput_;
}


QString
CrcCalcTab::checkStr() const
{
  return checkStr_;
}


QString
CrcCalcTab::xorOutStr() const
{
  return xorOutStr_;
}


QString
CrcCalcTab::activeInitStr() const
{
  return activeInitStr_;
}


QString
CrcCalcTab::widthStr() const
{
  return widthStr_;
}


QByteArray
CrcCalcTab::directInputData() const
{
  return directInputData_;
}


void
CrcCalcTab::setDirectInputData(const QByteArray& directInputData)
{
  directInputData_ = directInputData;
}


QByteArray
CrcCalcTab::directInputPreviewData() const
{
  return directInputPreviewData_;
}


void
CrcCalcTab::setDirectInputPreviewData(const QByteArray& directInputPreviewData)
{
  directInputPreviewData_ = directInputPreviewData;
}


QString
CrcCalcTab::crcResultBinStr() const
{
  return crcResultBinStr_;
}


void
CrcCalcTab::setCrcResultBinStr(const QString& crcResultBinStr)
{
  crcResultBinStr_ = crcResultBinStr;
}


QString
CrcCalcTab::crcResultHexStr() const
{
  return crcResultHexStr_;
}


void
CrcCalcTab::setCrcResultHexStr(const QString& crcResultHexStr)
{
  crcResultHexStr_ = crcResultHexStr;
}


CrcPolyRepr
CrcCalcTab::activePolyRep() const
{
  return activePolyRep_;
}


void
CrcCalcTab::setActivePolyRep(const CrcPolyRepr& activePolyRep)
{
  activePolyRep_ = activePolyRep;
}


QString
CrcCalcTab::activePolyStr() const
{
  return activePolyStr_;
}


void
CrcCalcTab::setActivePolyStr(const QString& activePolyStr)
{
  activePolyStr_ = activePolyStr;
}


QString
CrcCalcTab::getParamInitString(const bool isdirect) const
{
  uint128_t i;

  isdirect ? (i = directInitValue_) : (i = nondirectInitValue_);
  return utils::uint128ToHexString(i, widthValue_);
}


QString
CrcCalcTab::getParamXorOutString() const
{
  return utils::uint128ToHexString(xorOutValue_, widthValue_);
}


QString
CrcCalcTab::getAlgorithmName() const
{
  return inputParams_.name;
}


void
CrcCalcTab::setRefin(const bool refin)
{
  reflectInput_ = refin;
  inputParams_.refin = refin;
}


void
CrcCalcTab::setRefout(const bool refout)
{
  reflectOutput_ = refout;
  inputParams_.refout = refout;
}


uint128_t
CrcCalcTab::getParamPolyValue(const CrcPolyRepr& rep) const
{
  uint128_t poly;

  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      poly = normalPolyValue_;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      poly = reversedPolyValue_;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      poly = reciprocalPolyValue_;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      poly = koopmanPolyValue_;
      break;

    default:
      poly = 0;
  }

  return poly;
} // CrcCalcTab::getParamPolyValue


void
CrcCalcTab::setInputFileDir(const char *dir)
{
  inputFileBaseDir_ = QString(dir);
}


void
CrcCalcTab::setInputFileDir(const QString& dir)
{
  inputFileBaseDir_ = dir;
}


QString
CrcCalcTab::getInputFileDir() const
{
  return inputFileBaseDir_;
}


CrcDataType
CrcCalcTab::getInputDataType() const
{
  return inputDataType_;
}


void
CrcCalcTab::getActiveParamPolyString(QString& polystr, CrcPolyRepr& rep) const
{
  polystr = utils::uint128ToHexString(activePolyValue_, widthValue_);
  rep = activePolyRep_;
}
