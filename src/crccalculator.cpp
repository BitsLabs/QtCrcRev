#include <QFileDialog>
#include <QMessageBox>
#include <QRegularExpression>

#include "crccalculator.h"
#include "tooltips.h"
#include "crc_utils.h"
#include "constants.h"
#include "error_code.h"

CrcCalculator::CrcCalculator()
{
}


CrcCalculator::~CrcCalculator()
{
}


ErrorCode
CrcCalculator::setParamWidthString(const QString &widthstr)
{
  QString   ws     = normalizeHexString(widthstr, true);
  bool      ok     = false;
  qint32    width  = static_cast<qint32>(ws.toInt(&ok, 10));
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  if (ok)
  {
    if (  (width <= 128)
       && (width > 0))
    {
      m_widthStr = ws;
      m_inputParams.width = width;
      m_widthValue        = width;
      setMaskAndHighBitValue(width);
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
}


ErrorCode
CrcCalculator::setParamPolyString(const QString &polystr, const PolyRep &rep)
{
  bool    ok   = false;
  QString pstr = normalizeHexString(polystr, true);
  boost::multiprecision::uint128_t poly = utils::hexStringtoUint128(ok, pstr);

  if (ok)
  {
    if (!poly)
    {
      return ErrorCode::kERROR_CRC_POLYNOMINAL_HAS_EMPTY_VALUE;
    }

    if (poly != (poly & m_crcMask))
    {
      return ErrorCode::kERROR_CRC_POLYNOMINAL_VALUE_IS_OUT_OF_RANGE;
    }

    updateAllPolynominalsValue(poly, rep);

    if ((m_normalPolyValue & 0x01) == 0)
    {
      return ErrorCode::kERROR_CRC_POLYNOMINAL_NORMAL_LAST_BIT_IS_NOT_SET;
    }

    m_activePolyStr      = pstr;
    m_activePolyValue    = poly;
    m_activePolyRep      = rep;
    m_inputParams.poly   = static_cast<quint64>(m_normalPolyValue & (~Q_UINT64_C(0)));
    m_inputParams.poly_h = static_cast<quint64>(m_normalPolyValue >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
}


ErrorCode
CrcCalculator::setParamInitString(const QString &initstr, bool isdirect)
{
  QString istr = normalizeHexString(initstr, true);
  bool    ok   = false;
  boost::multiprecision::uint128_t initvalue = utils::hexStringtoUint128(ok, istr);

  if (ok)
  {
    if (initvalue != (initvalue & m_crcMask))
    {
      return ErrorCode::kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE;
    }

    updateAllInitialsValue(initvalue, isdirect);
    m_activeInitValue    = initvalue;
    m_activeInitStr      = istr;
    m_activeInitIsDirect = isdirect;
    m_inputParams.init   = static_cast<quint64>(m_directInitValue & (~Q_UINT64_C(0)));
    m_inputParams.init_h = static_cast<quint64>(m_directInitValue >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
}


ErrorCode
CrcCalculator::setParamXoroutString(const QString &xorstr)
{
  QString xstr = normalizeHexString(xorstr, true);
  bool    ok   = false;
  boost::multiprecision::uint128_t xorval = utils::hexStringtoUint128(ok, xstr);

  if (ok)
  {
    if (xorval != (xorval & m_crcMask))
    {
      return ErrorCode::kERROR_CRC_XOROUT_VALUE_IS_OUT_OF_RANGE;
    }

    m_xoroutValue          = xorval;
    m_xoroutStr            = xstr;
    m_inputParams.xorout   = static_cast<quint64>(m_xoroutValue & (~Q_UINT64_C(0)));
    m_inputParams.xorout_h = static_cast<quint64>(m_xoroutValue >> 64);
    return ErrorCode::kERROR_NO_ERROR;
  }
  else
  {
    return ErrorCode::kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }
}


void
CrcCalculator::setInputDataTypeByIndex(const int index)
{
  switch (index)
  {
    case 1:
      m_inputDataType = DataType::kDATATYPE_HEX_ENCODED;
      break;

    case 0:
      m_inputDataType = DataType::kDATATYPE_REGULAR_ENCODED;
      break;

    default:
      m_inputDataType = DataType::kDATATYPE_UNKNOWN;
  }
}


void
CrcCalculator::setInputDataTypeByType(const DataType type)
{
  m_inputDataType = type;
}


void
CrcCalculator::setInputDataTypeStr(const QString &dataType)
{
  if (dataType.startsWith(constants::kDataTypeHexEncodedDataStr, Qt::CaseInsensitive))
  {
    m_inputDataType = DataType::kDATATYPE_HEX_ENCODED;
  }
  else if (dataType.startsWith(constants::kDataTypeRegularEncodedDataStr, Qt::CaseInsensitive))
  {
    m_inputDataType = DataType::kDATATYPE_REGULAR_ENCODED;
  }
  else
  {
    m_inputDataType = DataType::kDATATYPE_UNKNOWN;
  }
}


void
CrcCalculator::setInputDataFromFile(bool fromfile)
{
  m_inputFromFile = fromfile;
}


bool
CrcCalculator::getInputDataFromFile() const
{
  return m_inputFromFile;
}


void
CrcCalculator::setInputFileName(const QString &filename)
{
  m_inputFileName = filename;
}


void
CrcCalculator::setInputFileName(const char *filename)
{
  m_inputFileName = QString(filename);
}


QString
CrcCalculator::getInputFileName() const
{
  return m_inputFileName;
}


void
CrcCalculator::setInputData(const QString &data, const DataType datatype)
{
  if (datatype == DataType::kDATATYPE_REGULAR_ENCODED)
  {
    m_inputData = QByteArray::fromStdString(data.toStdString());
  }
  else if (datatype == DataType::kDATATYPE_HEX_ENCODED)
  {
    m_inputData = QByteArray::fromHex(data.toStdString().c_str());
  }
  else if (datatype == DataType::kDATATYPE_UNKNOWN)
  {
    m_inputData.clear();
  }
}


void
CrcCalculator::setInputDataBytes(QByteArray &bytes)
{
  m_inputData = bytes;
}


void
CrcCalculator::setAlgorithmName(const QString &name)
{
  m_inputParams.name = name;
}


QString
CrcCalculator::generateCustomAlgorithmName()
{
  return "CRC-" + m_widthStr + "/" + getParamPolyString(PolyRep::kPOLYREP_NORMAL);
}


void
CrcCalculator::setAlgorithmParameters(const CrcParams &params)
{
  m_inputParams = params;
  m_widthStr    = QString::number(params.width, 10);
  m_widthValue  = params.width;

  m_activePolyValue = utils::compose128(params.poly_h, params.poly);
  m_activePolyRep   = PolyRep::kPOLYREP_NORMAL;
  updateAllPolynominalsValue(m_activePolyValue, PolyRep::kPOLYREP_NORMAL);
  m_activeInitValue    = utils::compose128(params.init_h, params.init);
  m_activeInitIsDirect = true;
  updateAllInitialsValue(m_activeInitValue, true);

  m_xoroutValue = utils::compose128(params.xorout_h, params.xorout);
}


void
CrcCalculator::setParamCheckString(const QString &str)
{
  m_checkStr = str;
  bool ok = false;
  m_checkValue = utils::hexStringtoUint128(ok, str);
  utils::decompose128(m_checkValue, m_inputParams.check_h, m_inputParams.check);
}


void
CrcCalculator::setParamCheckValue(const boost::multiprecision::uint128_t &check)
{
  m_checkStr = utils::uint128ToHexString(check, m_widthValue);
  utils::decompose128(check, m_inputParams.check_h, m_inputParams.check);
}


void
CrcCalculator::clearInputData()
{
  m_inputData.clear();
}


CrcParams
CrcCalculator::getAlgorithmParameters() const
{
  return m_inputParams;
}


quint8
CrcCalculator::getParamWidthValue()
{
  return m_widthValue;
}


void
CrcCalculator::updateAllPolynominalsValue(boost::multiprecision::uint128_t &poly, const PolyRep &rep)
{
  switch (rep)
  {
    case PolyRep::kPOLYREP_NORMAL:
      m_normalPolyValue     = poly;
      m_reversedPolyValue   = utils::polyNormal2Reversed128(m_normalPolyValue, m_inputParams.width);
      m_reciprocalPolyValue = utils::polyNormal2Reciprocal128(m_normalPolyValue, m_inputParams.width);
      m_koopmanPolyValue    = utils::polyNormal2Koopman128(m_normalPolyValue, m_inputParams.width);
      break;

    case PolyRep::kPOLYREP_REVERSED:
      m_reversedPolyValue   = poly;
      m_normalPolyValue     = utils::polyReversed2Normal128(m_reversedPolyValue, m_inputParams.width);
      m_reciprocalPolyValue = utils::polyNormal2Reciprocal128(m_normalPolyValue, m_inputParams.width);
      m_koopmanPolyValue    = utils::polyNormal2Koopman128(m_normalPolyValue, m_inputParams.width);
      break;

    case PolyRep::kPOLYREP_RECIPROCAL:
      m_reciprocalPolyValue = poly;
      m_normalPolyValue     = utils::polyReciprocal2Normal128(m_reciprocalPolyValue, m_inputParams.width);
      m_reversedPolyValue   = utils::polyNormal2Reversed128(m_normalPolyValue, m_inputParams.width);
      m_koopmanPolyValue    = utils::polyNormal2Koopman128(m_normalPolyValue, m_inputParams.width);
      break;

    case PolyRep::kPOLYREP_KOOPMAN:
      m_koopmanPolyValue    = poly;
      m_normalPolyValue     = utils::polyKoopman2Normal128(m_koopmanPolyValue, m_inputParams.width);
      m_reversedPolyValue   = utils::polyNormal2Reversed128(m_normalPolyValue, m_inputParams.width);
      m_reciprocalPolyValue = utils::polyNormal2Reciprocal128(m_normalPolyValue, m_inputParams.width);
      break;

    default:
      return;
  }
}


void
CrcCalculator::setMaskAndHighBitValue(const quint8 &width)
{
  if (  (width <= 0)
     || (width > constants::kMaxCrcAlgorithmWidth))
  {
    m_crcMask = 0;
    m_highBit = 0;
    return;
  }

  m_crcMask = (((static_cast<boost::multiprecision::uint128_t>(1) << (width - 1)) - 1) << 1) | 1;
  m_highBit = static_cast<boost::multiprecision::uint128_t>(1) << (width - 1);
}


QString
CrcCalculator::getParamPolyString(const PolyRep &rep) const
{
  boost::multiprecision::uint128_t poly;

  switch (rep)
  {
    case PolyRep::kPOLYREP_NORMAL:
      poly = m_normalPolyValue;
      break;

    case PolyRep::kPOLYREP_REVERSED:
      poly = m_reversedPolyValue;
      break;

    case PolyRep::kPOLYREP_RECIPROCAL:
      poly = m_reciprocalPolyValue;
      break;

    case PolyRep::kPOLYREP_KOOPMAN:
      poly = m_koopmanPolyValue;
      break;

    default:
      poly = 0;
  }

  return utils::uint128ToHexString(poly, m_inputParams.width);
}


void
CrcCalculator::updateAllInitialsValue(boost::multiprecision::uint128_t &init, bool isdirect)
{
  if (isdirect)
  {
    m_directInitValue    = init;
    m_nondirectInitValue =
      utils::DirectInit2NondirectInit128(m_normalPolyValue, m_directInitValue, m_inputParams.width);
  }
  else
  {
    m_nondirectInitValue = init;
    m_directInitValue    = utils::NondirectInit2DirectInit128(m_normalPolyValue,
                                                              m_nondirectInitValue,
                                                              m_inputParams.width);
  }
}


QString
CrcCalculator::normalizeHexString(const QString &hexstr, bool removeleadingzero)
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


PolyRep
CrcCalculator::getActivePolyRep() const
{
  return m_activePolyRep;
}


void
CrcCalculator::setActivePolyRep(const PolyRep &activePolyRep)
{
  m_activePolyRep = activePolyRep;
}


QString
CrcCalculator::getActivePolyStr() const
{
  return m_activePolyStr;
}


void
CrcCalculator::setActivePolyStr(const QString &activePolyStr)
{
  m_activePolyStr = activePolyStr;
}


DataType
CrcCalculator::getRawDirectInputDataType() const
{
  return m_rawDirectInputDataType;
}


void
CrcCalculator::setRawDirectInputDataType(DataType rawDirectInputDataType)
{
  m_rawDirectInputDataType = rawDirectInputDataType;
}


QString
CrcCalculator::getRawDirectInputString() const
{
  return m_rawDirectInputString;
}


void
CrcCalculator::setRawDirectInputString(const QString &rawDirectInputString)
{
  m_rawDirectInputString = rawDirectInputString;
}


QString
CrcCalculator::getHexDumpStr() const
{
  return m_hexDumpStr;
}


void
CrcCalculator::setHexDumpStr(const QString &hexDumpStr)
{
  m_hexDumpStr = hexDumpStr;
}


const std::vector<CrcParams>&
CrcCalculator::getAlgorithms() const
{
  return m_algorithms;
}


void
CrcCalculator::setAlgorithms(const std::vector<CrcParams> &algorithms)
{
  m_algorithms = algorithms;
}


std::shared_ptr<QMap<QString, CrcParams>>
CrcCalculator::getAlgorithmsMap() const
{
  return m_algorithmsMap;
}


void
CrcCalculator::setAlgorithmsMap(const std::shared_ptr<QMap<QString, CrcParams>>
                                &algorithmsMap)
{
  m_algorithmsMap = algorithmsMap;
  // sort by width first, then by name string
  auto comparefunc = [] (const CrcParams &a, const CrcParams &b)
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

  for (auto item : (*m_algorithmsMap))
  {
    m_algorithms.push_back(item);
  }

  sort(m_algorithms.begin(), m_algorithms.end(), comparefunc);
}


QString
CrcCalculator::getParamInitString(const bool isdirect) const
{
  boost::multiprecision::uint128_t i;

  isdirect ? (i = m_directInitValue) : (i = m_nondirectInitValue);
  return utils::uint128ToHexString(i, m_widthValue);
}


QString
CrcCalculator::getParamXoroutString() const
{
  return utils::uint128ToHexString(m_xoroutValue, m_widthValue);
}


QByteArray
CrcCalculator::getInputDataByteArray() const
{
  return m_inputData;
}


QString
CrcCalculator::getInputDataStr() const
{
  return QString(m_inputData);
}


QString
CrcCalculator::getAlgorithmName() const
{
  return m_inputParams.name;
}


void
CrcCalculator::setRefin(const bool refin)
{
  m_refin = refin;
  m_inputParams.refin = refin;
}


bool
CrcCalculator::isRefin() const
{
  return m_refin;
}


void
CrcCalculator::setRefout(const bool refout)
{
  m_refout = refout;
  m_inputParams.refout = refout;
}


bool
CrcCalculator::isRefout() const
{
  return m_refout;
}


boost::multiprecision::uint128_t
CrcCalculator::getParamPolyValue(const PolyRep &rep) const
{
  boost::multiprecision::uint128_t poly;

  switch (rep)
  {
    case PolyRep::kPOLYREP_NORMAL:
      poly = m_normalPolyValue;
      break;

    case PolyRep::kPOLYREP_REVERSED:
      poly = m_reversedPolyValue;
      break;

    case PolyRep::kPOLYREP_RECIPROCAL:
      poly = m_reciprocalPolyValue;
      break;

    case PolyRep::kPOLYREP_KOOPMAN:
      poly = m_koopmanPolyValue;
      break;

    default:
      poly = 0;
  }

  return poly;
}


boost::multiprecision::uint128_t
CrcCalculator::getParamInitValue(const bool direct) const
{
  if (direct)
  {
    return m_directInitValue;
  }
  else
  {
    return m_nondirectInitValue;
  }
}


boost::multiprecision::uint128_t
CrcCalculator::getParamXoroutValue() const
{
  return m_xoroutValue;
}


boost::multiprecision::uint128_t
CrcCalculator::getParamCheckValue() const
{
  return utils::compose128(m_inputParams.check_h, m_inputParams.check);
}


void
CrcCalculator::setInputFileDir(const char *dir)
{
  m_inputFileBaseDir = QString(dir);
}


void
CrcCalculator::setInputFileDir(const QString &dir)
{
  m_inputFileBaseDir = dir;
}


QString
CrcCalculator::getInputFileDir() const
{
  return m_inputFileBaseDir;
}


DataType
CrcCalculator::getCurrentInputDataType() const
{
  return m_inputDataType;
}


QString
CrcCalculator::getInputDataTypeStr(const int index) const
{
  QString res = "";

  switch (index)
  {
    case 0:
      res = constants::kDataTypeAsciiStringStr;
      break;

    case 1:
      res = constants::kDataTypeHexEncodedDataStr;
      break;

    case 2:
      res = constants::kDataTypeRegularEncodedDataStr;
      break;

    default:
      res = "";
  }

  return res;
}


QString
CrcCalculator::getCurrentInputDataTypeStr() const
{
  QString res = "";

  switch (m_inputDataType)
  {
    case DataType::kDATATYPE_HEX_ENCODED:
      res = constants::kDataTypeHexEncodedDataStr;
      break;

    case DataType::kDATATYPE_REGULAR_ENCODED:
      res = constants::kDataTypeRegularEncodedDataStr;
      break;

    default:
      res = "";
  }

  return res;
}


void
CrcCalculator::getActiveParamPolyString(QString &polystr, PolyRep &rep) const
{
  polystr = utils::uint128ToHexString(m_activePolyValue, m_widthValue);
  rep     = m_activePolyRep;
}


void
CrcCalculator::getActiveParamPolyValue(boost::multiprecision::uint128_t &polyval, PolyRep &rep) const
{
  polyval = m_activePolyValue;
  rep     = m_activePolyRep;
}


bool
CrcCalculator::isActiveParamInitDirect() const
{
  return m_activeInitIsDirect;
}
