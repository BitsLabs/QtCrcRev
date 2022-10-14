#include <QFileDialog>
#include <QMessageBox>
#include <QRegularExpression>

#include "crccalctab.h"
#include "tooltips.h"
#include "crc_utils.h"
#include "constants.h"
#include "error_code.h"
#include "logger.h"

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
  if (thread_)
  {
    if (thread_->isRunning())
    {
      thread_->requestInterruption();
    }

    thread_->deleteLater();
  }

  if (solver_)
  {
    solver_->deleteLater();
  }
}


ErrorCode
CrcCalcTab::setParamWidthString(const QString& widthstr)
{
  QString   ws     = normalizeHexString(widthstr, true);
  bool      ok     = false;
  qint32    width  = static_cast<qint32>(ws.toInt(&ok, 10));
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  if (ok)
  {
    if ((width <= 128)
        && (width >= 2))
    {
      widthStr_ = ws;
      inputParams_.width = static_cast<quint8>(width);
      widthValue_        = static_cast<quint8>(width);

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
  bool      ok   = false;
  QString   pstr = normalizeHexString(polystr, true);
  uint128_t poly = utils::hexStringtoUint128(ok, pstr);

  if (ok)
  {
    if (!poly)
    {
      return ErrorCode::kERROR_CRC_POLYNOMINAL_HAS_EMPTY_VALUE;
    }

    if (poly != (poly & crcMask_))
    {
      return ErrorCode::kERROR_CRC_POLYNOMINAL_VALUE_IS_OUT_OF_RANGE;
    }

    updateAllPolynominalsValue(poly, rep);

    if ((normalPolyValue_ & 0x01) == 0)
    {
      return ErrorCode::kERROR_CRC_POLYNOMINAL_NORMAL_LAST_BIT_IS_NOT_SET;
    }

    activePolyStr_      = pstr;
    activePolyValue_    = poly;
    activePolyRep_      = rep;
    inputParams_.poly   = static_cast<quint64>(normalPolyValue_ & (~Q_UINT64_C(0)));
    inputParams_.poly_h = static_cast<quint64>(normalPolyValue_ >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
} // CrcCalcTab::setParamPolyString


ErrorCode
CrcCalcTab::setParamInitString(const QString& initstr, bool isdirect)
{
  QString   istr      = normalizeHexString(initstr, true);
  bool      ok        = false;
  uint128_t initvalue = utils::hexStringtoUint128(ok, istr);

  if (ok)
  {
    if (initvalue != (initvalue & crcMask_))
    {
      return ErrorCode::kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE;
    }

    updateAllInitialsValue(initvalue, isdirect);
    activeInitValue_    = initvalue;
    activeInitStr_      = istr;
    activeInitIsDirect_ = isdirect;
    inputParams_.init   = static_cast<quint64>(directInitValue_ & (~Q_UINT64_C(0)));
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
  QString   xstr   = normalizeHexString(xorstr, true);
  bool      ok     = false;
  uint128_t xorval = utils::hexStringtoUint128(ok, xstr);

  if (ok)
  {
    if (xorval != (xorval & crcMask_))
    {
      return ErrorCode::kERROR_CRC_XOROUT_VALUE_IS_OUT_OF_RANGE;
    }

    xorOutValue_          = xorval;
    xorOutStr_            = xstr;
    inputParams_.xorout   = static_cast<quint64>(xorOutValue_ & (~Q_UINT64_C(0)));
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
CrcCalcTab::setInputFileName(const QString& filename)
{
  inputFileName_ = filename;
}


void
CrcCalcTab::setInputFileName(const char *filename)
{
  inputFileName_ = QString(filename);
}


QString
CrcCalcTab::getInputFileName() const
{
  return inputFileName_;
}


#if 0
void
CrcCalcTab::setPreviewData(const QByteArray& ba)
{
  directInputPreviewData_ = ba;
}


#endif

void
CrcCalcTab::setAlgorithmName(const QString& name)
{
  inputParams_.name = name;
}


QString
CrcCalcTab::generateCustomAlgorithmName()
{
  return "CRC-" + widthStr_ + "-poly-" + getParamPolyString(activePolyRep_);
}


void
CrcCalcTab::setAlgorithmParameters(const CrcInputParams& params)
{
  inputParams_ = params;
  widthStr_    = QString::number(params.width, 10);
  widthValue_  = params.width;

  activePolyValue_ = utils::compose128(params.poly_h, params.poly);
  activePolyRep_   = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
  updateAllPolynominalsValue(activePolyValue_, CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
  activeInitValue_    = utils::compose128(params.init_h, params.init);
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
CrcCalcTab::updateAllPolynominalsValue(uint128_t& poly, const CrcPolyRepr& rep)
{
  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      normalPolyValue_     = poly;
      reversedPolyValue_   = utils::polyNormal2Reversed128(normalPolyValue_, inputParams_.width);
      reciprocalPolyValue_ = utils::polyNormal2Reciprocal128(normalPolyValue_, inputParams_.width);
      koopmanPolyValue_    = utils::polyNormal2Koopman128(normalPolyValue_, inputParams_.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      reversedPolyValue_   = poly;
      normalPolyValue_     = utils::polyReversed2Normal128(reversedPolyValue_, inputParams_.width);
      reciprocalPolyValue_ = utils::polyNormal2Reciprocal128(normalPolyValue_, inputParams_.width);
      koopmanPolyValue_    = utils::polyNormal2Koopman128(normalPolyValue_, inputParams_.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      reciprocalPolyValue_ = poly;
      normalPolyValue_     = utils::polyReciprocal2Normal128(reciprocalPolyValue_, inputParams_.width);
      reversedPolyValue_   = utils::polyNormal2Reversed128(normalPolyValue_, inputParams_.width);
      koopmanPolyValue_    = utils::polyNormal2Koopman128(normalPolyValue_, inputParams_.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      koopmanPolyValue_    = poly;
      normalPolyValue_     = utils::polyKoopman2Normal128(koopmanPolyValue_, inputParams_.width);
      reversedPolyValue_   = utils::polyNormal2Reversed128(normalPolyValue_, inputParams_.width);
      reciprocalPolyValue_ = utils::polyNormal2Reciprocal128(normalPolyValue_, inputParams_.width);
      break;

    default:
      return;
  }   // switch
} // CrcCalcTab::updateAllPolynominalsValue


void
CrcCalcTab::setMaskAndHighBitValue(const quint8& width)
{
  if ((width <= 1)
      || (width > constants::kMaxCrcAlgorithmWidth))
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
    directInitValue_    = init;
    nondirectInitValue_ = utils::DirectInit2NondirectInit128(normalPolyValue_, directInitValue_, inputParams_.width);
  }
  else
  {
    nondirectInitValue_ = init;
    directInitValue_    = utils::NondirectInit2DirectInit128(normalPolyValue_, nondirectInitValue_, inputParams_.width);
  }
}


QString
CrcCalcTab::normalizeHexString(const QString& hexstr, bool removeleadingzero)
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


const QString &
CrcCalcTab::crcDefinitions() const
{
  return crcDefinitions_;
}


void
CrcCalcTab::setCrcDefinitions(const QString &newCrcDefinitions)
{
  crcDefinitions_ = newCrcDefinitions;
}


QThread *
CrcCalcTab::thread() const
{
  return thread_;
}


void
CrcCalcTab::setThread(QThread *thread)
{
  thread_ = thread;
}



QString
CrcCalcTab::genCrcDefintions(const CrcInputParams& params)
{
  QString res;

  if (params.width <= 64)
  {
    res = QString("width=%1 poly=0x%2 init=0x%3 refin=%4 refout=%5 xorout=0x%6 check=0x%7 residue=0x%8 name=\"%9\"")
            .arg(params.width)
            .arg(params.poly, 0, 16)
            .arg(params.init, 0, 16)
            .arg(params.refin ? "true" : "false")
            .arg(params.refout ? "true" : "false")
            .arg(params.xorout, 0, 16)
            .arg(params.check, 0, 16)
            .arg(0)
            .arg(params.name);
  }
  else if (params.width <= 128)
  {
    res = QString("width=%1 poly=0x%2 init=0x%3 refin=%4 refout=%5 xorout=0x%6 check=0x%7 residue=0x%8 name=\"%9\"")
            .arg(params.width)
            .arg(utils::uint128ToHexString(utils::compose128(params.poly_h, params.poly), params.width))
            .arg(utils::uint128ToHexString(utils::compose128(params.init_h, params.init), params.width))
            .arg(params.refin ? "true" : "false")
            .arg(params.refout ? "true" : "false")
            .arg(utils::uint128ToHexString(utils::compose128(params.xorout_h, params.xorout), params.width))
            .arg(utils::uint128ToHexString(utils::compose128(params.check_h, params.check), params.width))
            .arg(0)
            .arg(params.name);
  }

  return res;
}


CrcSolver *
CrcCalcTab::solver() const
{
  return solver_;
}


void
CrcCalcTab::setSolver(CrcSolver *solver)
{
  solver_ = solver;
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


void
CrcCalcTab::setWidthValue(const quint8& widthValue)
{
  widthValue_ = widthValue;
}


uint128_t
CrcCalcTab::reversedPolyValue() const
{
  return reversedPolyValue_;
}


void
CrcCalcTab::setReversedPolyValue(const uint128_t& reversedPolyValue)
{
  reversedPolyValue_ = reversedPolyValue;
}


uint128_t
CrcCalcTab::reciprocalPolyValue() const
{
  return reciprocalPolyValue_;
}


void
CrcCalcTab::setReciprocalPolyValue(const uint128_t& reciprocalPolyValue)
{
  reciprocalPolyValue_ = reciprocalPolyValue;
}


uint128_t
CrcCalcTab::koopmanPolyValue() const
{
  return koopmanPolyValue_;
}


void
CrcCalcTab::setKoopmanPolyValue(const uint128_t& koopmanPolyValue)
{
  koopmanPolyValue_ = koopmanPolyValue;
}


uint128_t
CrcCalcTab::directInitValue() const
{
  return directInitValue_;
}


void
CrcCalcTab::setDirectInitValue(const uint128_t& directInitValue)
{
  directInitValue_ = directInitValue;
}


uint128_t
CrcCalcTab::nondirectInitValue() const
{
  return nondirectInitValue_;
}


void
CrcCalcTab::setNondirectInitValue(const uint128_t& nondirectInitValue)
{
  nondirectInitValue_ = nondirectInitValue;
}


uint128_t
CrcCalcTab::xorOutValue() const
{
  return xorOutValue_;
}


void
CrcCalcTab::setXorOutValue(const uint128_t& xorOutValue)
{
  xorOutValue_ = xorOutValue;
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


void
CrcCalcTab::setCrcMask(const uint128_t& crcMask)
{
  crcMask_ = crcMask;
}


uint128_t
CrcCalcTab::highBit() const
{
  return highBit_;
}


void
CrcCalcTab::setHighBit(const uint128_t& highBit)
{
  highBit_ = highBit;
}


QString
CrcCalcTab::crcResultDecStr() const
{
  return crcResultDecStr_;
}


void
CrcCalcTab::setCrcResultDecStr(const QString& crcResultDecStr)
{
  crcResultDecStr_ = crcResultDecStr;
}


uint128_t
CrcCalcTab::normalPolyValue() const
{
  return normalPolyValue_;
}


void
CrcCalcTab::setNormalPolyValue(const uint128_t& normalPolyValue)
{
  normalPolyValue_ = normalPolyValue;
}


uint128_t
CrcCalcTab::activePolyValue() const
{
  return activePolyValue_;
}


void
CrcCalcTab::setActivePolyValue(const uint128_t& activePolyValue)
{
  activePolyValue_ = activePolyValue;
}


CrcInputParams
CrcCalcTab::inputParams() const
{
  return inputParams_;
}


void
CrcCalcTab::setInputParams(const CrcInputParams& inputParams)
{
  inputParams_ = inputParams;
}


bool
CrcCalcTab::activeInitIsDirect() const
{
  return activeInitIsDirect_;
}


void
CrcCalcTab::setActiveInitIsDirect(bool activeInitIsDirect)
{
  activeInitIsDirect_ = activeInitIsDirect;
}


bool
CrcCalcTab::reflectOutput() const
{
  return reflectOutput_;
}


void
CrcCalcTab::setReflectOutput(bool reflectOutput)
{
  reflectOutput_ = reflectOutput;
}


bool
CrcCalcTab::reflectInput() const
{
  return reflectInput_;
}


void
CrcCalcTab::setReflectInput(bool reflectInput)
{
  reflectInput_ = reflectInput;
}


QString
CrcCalcTab::checkStr() const
{
  return checkStr_;
}


void
CrcCalcTab::setCheckStr(const QString& checkStr)
{
  checkStr_ = checkStr;
}


QString
CrcCalcTab::xorOutStr() const
{
  return xorOutStr_;
}


void
CrcCalcTab::setXorOutStr(const QString& xorOutStr)
{
  xorOutStr_ = xorOutStr;
}


QString
CrcCalcTab::activeInitStr() const
{
  return activeInitStr_;
}


void
CrcCalcTab::setActiveInitStr(const QString& activeInitStr)
{
  activeInitStr_ = activeInitStr;
}


QString
CrcCalcTab::widthStr() const
{
  return widthStr_;
}


void
CrcCalcTab::setWidthStr(const QString& widthStr)
{
  widthStr_ = widthStr;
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


QByteArray
CrcCalcTab::inputRawData() const
{
  return directInputPreviewData_;
}


void
CrcCalcTab::setInputRawData(const QByteArray& inputRawData)
{
  directInputPreviewData_ = inputRawData;
}


void
CrcCalcTab::clearInputRawData()
{
  directInputPreviewData_.clear();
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
CrcCalcTab::crcResultOctStr() const
{
  return crcResultOctStr_;
}


void
CrcCalcTab::setCrcResultOctStr(const QString& crcResultOctStr)
{
  crcResultOctStr_ = crcResultOctStr;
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


uint128_t
CrcCalcTab::crcResultVal() const
{
  return crcResultVal_;
}


void
CrcCalcTab::setCrcResultVal(const uint128_t& crcResultVal)
{
  crcResultVal_ = crcResultVal;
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


CrcDataType
CrcCalcTab::rawDirectInputDataType() const
{
  return rawDirectInputDataType_;
}


void
CrcCalcTab::setRawDirectInputDataType(CrcDataType rawDirectInputDataType)
{
  rawDirectInputDataType_ = rawDirectInputDataType;
}


QString
CrcCalcTab::rawDirectInputString() const
{
  return rawDirectInputString_;
}


void
CrcCalcTab::setRawDirectInputString(const QString& rawDirectInputString)
{
  rawDirectInputString_ = rawDirectInputString;
}


QString
CrcCalcTab::hexDumpStr() const
{
  return hexDumpStr_;
}


void
CrcCalcTab::setHexDumpStr(const QString& hexDumpStr)
{
  hexDumpStr_ = hexDumpStr;
}


const std::vector<CrcInputParams>&
CrcCalcTab::algorithms() const
{
  return algorithms_;
}


void
CrcCalcTab::setAlgorithms(const std::vector<CrcInputParams>& algorithms)
{
  algorithms_ = algorithms;
}


std::shared_ptr<QMap<QString, CrcInputParams>>
CrcCalcTab::algorithmsMap() const
{
  return algorithmsMap_;
}


void
CrcCalcTab::setAlgorithmsMap(const std::shared_ptr<QMap<QString, CrcInputParams>>
                             & algorithmsMap)
{
  algorithmsMap_ = algorithmsMap;

  // sort by width first, then by name string
  auto comparefunc = [] (const CrcInputParams& a, const CrcInputParams& b)
  {
    if (a.width == b.width)
    {
      return a.name < b.name;
    }
    else
    {
      return a.width < b.width;
    }
  };

  for (auto item : (*algorithmsMap_))
  {
    algorithms_.push_back(item);
  }

  sort(algorithms_.begin(), algorithms_.end(), comparefunc);
} // CrcCalcTab::setAlgorithmsMap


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
CrcCalcTab::getInputDataStr() const
{
  return QString(directInputPreviewData_);
}


QString
CrcCalcTab::getAlgorithmName() const
{
  return inputParams_.name;
}


void
CrcCalcTab::setRefin(const bool refin)
{
  reflectInput_      = refin;
  inputParams_.refin = refin;
}


bool
CrcCalcTab::isRefin() const
{
  return reflectInput_;
}


void
CrcCalcTab::setRefout(const bool refout)
{
  reflectOutput_      = refout;
  inputParams_.refout = refout;
}


bool
CrcCalcTab::isRefout() const
{
  return reflectOutput_;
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


uint128_t
CrcCalcTab::getParamInitValue(const bool direct) const
{
  if (direct)
  {
    return directInitValue_;
  }
  else
  {
    return nondirectInitValue_;
  }
}


uint128_t
CrcCalcTab::getParamXorOutValue() const
{
  return xorOutValue_;
}


uint128_t
CrcCalcTab::getParamCheckValue() const
{
  return utils::compose128(inputParams_.check_h, inputParams_.check);
}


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


QString
CrcCalcTab::getCurrentInputDataTypeStr() const
{
  return constants::kInputDataTypeMap[inputDataType_];
}


void
CrcCalcTab::getActiveParamPolyString(QString& polystr, CrcPolyRepr& rep) const
{
  polystr = utils::uint128ToHexString(activePolyValue_, widthValue_);
  rep     = activePolyRep_;
}


void
CrcCalcTab::getActiveParamPolyValue(uint128_t& polyval, CrcPolyRepr& rep) const
{
  polyval = activePolyValue_;
  rep     = activePolyRep_;
}
