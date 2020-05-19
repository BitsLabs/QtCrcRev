#include <QFileDialog>
#include <QMessageBox>
#include <QRegularExpression>

#include "crccalctab.h"
#include "tooltips.h"
#include "crc_utils.h"
#include "constants.h"
#include "error_code.h"

using uint128_t = boost::multiprecision::uint128_t;

CrcCalcTab::CrcCalcTab()
{
}


CrcCalcTab::~CrcCalcTab()
{
}


ErrorCode
CrcCalcTab::setParamWidthString(const QString &widthstr)
{
  QString   ws     = normalizeHexString(widthstr, true);
  bool      ok     = false;
  qint32    width  = static_cast<qint32>(ws.toInt(&ok, 10));
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  if (ok)
  {
    if (  (width <= 128)
       && (width >= 2))
    {
      m_widthStr = ws;
      m_inputParams.width = static_cast<quint8>(width);
      m_widthValue        = static_cast<quint8>(width);
      setMaskAndHighBitValue(static_cast<const quint8>(width));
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
CrcCalcTab::setParamPolyString(const QString &polystr, const CrcPolyRepr &rep)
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
} // CrcCalcTab::setParamPolyString


ErrorCode
CrcCalcTab::setParamInitString(const QString &initstr, bool isdirect)
{
  QString   istr      = normalizeHexString(initstr, true);
  bool      ok        = false;
  uint128_t initvalue = utils::hexStringtoUint128(ok, istr);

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
} // CrcCalcTab::setParamInitString


ErrorCode
CrcCalcTab::setParamXorOutString(const QString &xorstr)
{
  QString   xstr   = normalizeHexString(xorstr, true);
  bool      ok     = false;
  uint128_t xorval = utils::hexStringtoUint128(ok, xstr);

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
} // CrcCalcTab::setParamXorOutString


void
CrcCalcTab::setPreviewDataType(const CrcDataType type)
{
  m_previewDataType = type;
}


void
CrcCalcTab::setInputDataTypeStr(const QString &dataType)
{
  if (dataType.startsWith(constants::kDataTypeHexByteString, Qt::CaseInsensitive))
  {
    m_previewDataType = CrcDataType::kDATATYPE_HEX_STRING;
  }
  else if (dataType.startsWith(constants::kDataTypeBinaryData, Qt::CaseInsensitive))
  {
    m_previewDataType = CrcDataType::kDATATYPE_ASCII_STRING;
  }
  else
  {
    m_previewDataType = CrcDataType::kDATATYPE_UNKNOWN;
  }
}


void
CrcCalcTab::setInputDataFromFile(bool fromfile)
{
  m_inputFromFile = fromfile;
}


bool
CrcCalcTab::getInputDataFromFile() const
{
  return m_inputFromFile;
}


void
CrcCalcTab::setInputFileName(const QString &filename)
{
  m_inputFileName = filename;
}


void
CrcCalcTab::setInputFileName(const char *filename)
{
  m_inputFileName = QString(filename);
}


QString
CrcCalcTab::getInputFileName() const
{
  return m_inputFileName;
}


void
CrcCalcTab::setPreviewData(const QByteArray &ba)
{
  m_previewData = ba;
}


void
CrcCalcTab::setAlgorithmName(const QString &name)
{
  m_inputParams.name = name;
}


QString
CrcCalcTab::generateCustomAlgorithmName()
{
  return "CRC-" + m_widthStr + "/" + getParamPolyString(CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
}


void
CrcCalcTab::setAlgorithmParameters(const CrcParams &params)
{
  m_inputParams = params;
  m_widthStr    = QString::number(params.width, 10);
  m_widthValue  = params.width;

  m_activePolyValue = utils::compose128(params.poly_h, params.poly);
  m_activePolyRep   = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
  updateAllPolynominalsValue(m_activePolyValue, CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
  m_activeInitValue    = utils::compose128(params.init_h, params.init);
  m_activeInitIsDirect = true;
  updateAllInitialsValue(m_activeInitValue, true);

  m_xoroutValue = utils::compose128(params.xorout_h, params.xorout);
}


void
CrcCalcTab::setParamCheckString(const QString &str)
{
  m_checkStr = str;
  bool ok = false;

  m_checkValue = utils::hexStringtoUint128(ok, str);
  utils::decompose128(m_checkValue, m_inputParams.check_h, m_inputParams.check);
}


void
CrcCalcTab::setParamCheckValue(const uint128_t &check)
{
  m_checkStr = utils::uint128ToHexString(check, m_widthValue);
  utils::decompose128(check, m_inputParams.check_h, m_inputParams.check);
}


void
CrcCalcTab::clearInputData()
{
  m_previewData.clear();
}


CrcParams
CrcCalcTab::getAlgorithmParameters() const
{
  return m_inputParams;
}


quint8
CrcCalcTab::getParamWidthValue() const
{
  return m_widthValue;
}


void
CrcCalcTab::updateAllPolynominalsValue(uint128_t &poly, const CrcPolyRepr &rep)
{
  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      m_normalPolyValue     = poly;
      m_reversedPolyValue   = utils::polyNormal2Reversed128(m_normalPolyValue, m_inputParams.width);
      m_reciprocalPolyValue = utils::polyNormal2Reciprocal128(m_normalPolyValue, m_inputParams.width);
      m_koopmanPolyValue    = utils::polyNormal2Koopman128(m_normalPolyValue, m_inputParams.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      m_reversedPolyValue   = poly;
      m_normalPolyValue     = utils::polyReversed2Normal128(m_reversedPolyValue, m_inputParams.width);
      m_reciprocalPolyValue = utils::polyNormal2Reciprocal128(m_normalPolyValue, m_inputParams.width);
      m_koopmanPolyValue    = utils::polyNormal2Koopman128(m_normalPolyValue, m_inputParams.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      m_reciprocalPolyValue = poly;
      m_normalPolyValue     = utils::polyReciprocal2Normal128(m_reciprocalPolyValue, m_inputParams.width);
      m_reversedPolyValue   = utils::polyNormal2Reversed128(m_normalPolyValue, m_inputParams.width);
      m_koopmanPolyValue    = utils::polyNormal2Koopman128(m_normalPolyValue, m_inputParams.width);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      m_koopmanPolyValue    = poly;
      m_normalPolyValue     = utils::polyKoopman2Normal128(m_koopmanPolyValue, m_inputParams.width);
      m_reversedPolyValue   = utils::polyNormal2Reversed128(m_normalPolyValue, m_inputParams.width);
      m_reciprocalPolyValue = utils::polyNormal2Reciprocal128(m_normalPolyValue, m_inputParams.width);
      break;

    default:
      return;
  } // switch
} // CrcCalcTab::updateAllPolynominalsValue


void
CrcCalcTab::setMaskAndHighBitValue(const quint8 &width)
{
  if (  (width <= 1)
     || (width > constants::kMaxCrcAlgorithmWidth))
  {
    m_crcMask = 0;
    m_highBit = 0;
    return;
  }

  m_crcMask = (((static_cast<uint128_t>(1) << (width - 1)) - 1) << 1) | 1;
  m_highBit = static_cast<uint128_t>(1) << (width - 1);
}


QString
CrcCalcTab::getParamPolyString(const CrcPolyRepr &rep) const
{
  uint128_t poly;

  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      poly = m_normalPolyValue;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      poly = m_reversedPolyValue;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      poly = m_reciprocalPolyValue;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      poly = m_koopmanPolyValue;
      break;

    default:
      poly = 0;
  }

  return utils::uint128ToHexString(poly, m_inputParams.width);
} // CrcCalcTab::getParamPolyString


void
CrcCalcTab::updateAllInitialsValue(uint128_t &init, bool isdirect)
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
CrcCalcTab::normalizeHexString(const QString &hexstr, bool removeleadingzero)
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


QByteArray
CrcCalcTab::getInputRawData() const
{
  return m_previewData;
}


void
CrcCalcTab::setInputRawData(const QByteArray &inputRawData)
{
  m_previewData = inputRawData;
}


void
CrcCalcTab::clearInputRawData()
{
  m_previewData.clear();
}


QString
CrcCalcTab::getCrcResultBinStr() const
{
  return m_crcResultBinStr;
}


void
CrcCalcTab::setCrcResultBinStr(const QString &crcResultBinStr)
{
  m_crcResultBinStr = crcResultBinStr;
}


QString
CrcCalcTab::getCrcResultOctStr() const
{
  return m_crcResultOctStr;
}


void
CrcCalcTab::setCrcResultOctStr(const QString &crcResultOctStr)
{
  m_crcResultOctStr = crcResultOctStr;
}


QString
CrcCalcTab::getCrcResultHexStr() const
{
  return m_crcResultHexStr;
}


void
CrcCalcTab::setCrcResultHexStr(const QString &crcResultHexStr)
{
  m_crcResultHexStr = crcResultHexStr;
}


uint128_t
CrcCalcTab::getCrcResultVal() const
{
  return m_crcResultVal;
}


void
CrcCalcTab::setCrcResultVal(const uint128_t &crcResultVal)
{
  m_crcResultVal = crcResultVal;
}


CrcPolyRepr
CrcCalcTab::getActivePolyRep() const
{
  return m_activePolyRep;
}


void
CrcCalcTab::setActivePolyRep(const CrcPolyRepr &activePolyRep)
{
  m_activePolyRep = activePolyRep;
}


QString
CrcCalcTab::getActivePolyStr() const
{
  return m_activePolyStr;
}


void
CrcCalcTab::setActivePolyStr(const QString &activePolyStr)
{
  m_activePolyStr = activePolyStr;
}


CrcDataType
CrcCalcTab::getRawDirectInputDataType() const
{
  return m_rawDirectInputDataType;
}


void
CrcCalcTab::setRawDirectInputDataType(CrcDataType rawDirectInputDataType)
{
  m_rawDirectInputDataType = rawDirectInputDataType;
}


QString
CrcCalcTab::getRawDirectInputString() const
{
  return m_rawDirectInputString;
}


void
CrcCalcTab::setRawDirectInputString(const QString &rawDirectInputString)
{
  m_rawDirectInputString = rawDirectInputString;
}


QString
CrcCalcTab::getHexDumpStr() const
{
  return m_hexDumpStr;
}


void
CrcCalcTab::setHexDumpStr(const QString &hexDumpStr)
{
  m_hexDumpStr = hexDumpStr;
}


const std::vector<CrcParams>&
CrcCalcTab::getAlgorithms() const
{
  return m_algorithms;
}


void
CrcCalcTab::setAlgorithms(const std::vector<CrcParams> &algorithms)
{
  m_algorithms = algorithms;
}


std::shared_ptr<QMap<QString, CrcParams>>
CrcCalcTab::getAlgorithmsMap() const
{
  return m_algorithmsMap;
}


void
CrcCalcTab::setAlgorithmsMap(const std::shared_ptr<QMap<QString, CrcParams>>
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
} // CrcCalcTab::setAlgorithmsMap


QString
CrcCalcTab::getParamInitString(const bool isdirect) const
{
  uint128_t i;

  isdirect ? (i = m_directInitValue) : (i = m_nondirectInitValue);
  return utils::uint128ToHexString(i, m_widthValue);
}


QString
CrcCalcTab::getParamXorOutString() const
{
  return utils::uint128ToHexString(m_xoroutValue, m_widthValue);
}


QByteArray
CrcCalcTab::getInputDataByteArray() const
{
  return m_previewData;
}


QString
CrcCalcTab::getInputDataStr() const
{
  return QString(m_previewData);
}


QString
CrcCalcTab::getAlgorithmName() const
{
  return m_inputParams.name;
}


void
CrcCalcTab::setRefin(const bool refin)
{
  m_refin = refin;
  m_inputParams.refin = refin;
}


bool
CrcCalcTab::isRefin() const
{
  return m_refin;
}


void
CrcCalcTab::setRefout(const bool refout)
{
  m_refout = refout;
  m_inputParams.refout = refout;
}


bool
CrcCalcTab::isRefout() const
{
  return m_refout;
}


uint128_t
CrcCalcTab::getParamPolyValue(const CrcPolyRepr &rep) const
{
  uint128_t poly;

  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      poly = m_normalPolyValue;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      poly = m_reversedPolyValue;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      poly = m_reciprocalPolyValue;
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      poly = m_koopmanPolyValue;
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
    return m_directInitValue;
  }
  else
  {
    return m_nondirectInitValue;
  }
}


uint128_t
CrcCalcTab::getParamXorOutValue() const
{
  return m_xoroutValue;
}


uint128_t
CrcCalcTab::getParamCheckValue() const
{
  return utils::compose128(m_inputParams.check_h, m_inputParams.check);
}


void
CrcCalcTab::setInputFileDir(const char *dir)
{
  m_inputFileBaseDir = QString(dir);
}


void
CrcCalcTab::setInputFileDir(const QString &dir)
{
  m_inputFileBaseDir = dir;
}


QString
CrcCalcTab::getInputFileDir() const
{
  return m_inputFileBaseDir;
}


CrcDataType
CrcCalcTab::getCurrentInputDataType() const
{
  return m_previewDataType;
}


QString
CrcCalcTab::getInputDataTypeStr(const int index) const
{
  QString res = "";

  switch (index)
  {
    case 0:
      res = constants::kDataTypeAsciiString;
      break;

    case 1:
      res = constants::kDataTypeHexByteString;
      break;

    case 2:
      res = constants::kDataTypeBinaryData;
      break;

    default:
      res = "";
  }

  return res;
} // CrcCalcTab::getInputDataTypeStr


QString
CrcCalcTab::getCurrentInputDataTypeStr() const
{
  QString res = "";

  switch (m_previewDataType)
  {
    case CrcDataType::kDATATYPE_HEX_STRING:
      res = constants::kDataTypeHexByteString;
      break;

    case CrcDataType::kDATATYPE_ASCII_STRING:
      res = constants::kDataTypeBinaryData;
      break;

    default:
      res = "";
  }

  return res;
}


void
CrcCalcTab::getActiveParamPolyString(QString &polystr, CrcPolyRepr &rep) const
{
  polystr = utils::uint128ToHexString(m_activePolyValue, m_widthValue);
  rep     = m_activePolyRep;
}


void
CrcCalcTab::getActiveParamPolyValue(uint128_t &polyval, CrcPolyRepr &rep) const
{
  polyval = m_activePolyValue;
  rep     = m_activePolyRep;
}


bool
CrcCalcTab::isActiveParamInitDirect() const
{
  return m_activeInitIsDirect;
}
