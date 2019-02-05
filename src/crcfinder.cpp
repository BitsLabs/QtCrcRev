#include "crcfinder.h"

CrcFinder::CrcFinder()
{
}


quint8
CrcFinder::widthVal() const
{
  return m_widthVal;
}


void
CrcFinder::setWidthVal(const quint8 &widthVal)
{
  m_widthVal = widthVal;
}


quint64
CrcFinder::polyStartVal() const
{
  return m_polyStartVal;
}


void
CrcFinder::setPolyStartVal(const quint64 &polyStartVal)
{
  m_polyStartVal = polyStartVal;
}


quint64
CrcFinder::polyEndVal() const
{
  return m_polyEndVal;
}


void
CrcFinder::setPolyEndVal(const quint64 &polyEndVal)
{
  m_polyEndVal = polyEndVal;
}


quint64
CrcFinder::initVal() const
{
  return m_initVal;
}


void
CrcFinder::setInitVal(const quint64 &initVal)
{
  m_initVal = initVal;
}


quint64
CrcFinder::xorVal() const
{
  return m_xorVal;
}


void
CrcFinder::setXorVal(const quint64 &xorVal)
{
  m_xorVal = xorVal;
}


QByteArray
CrcFinder::data1Val() const
{
  return m_data1Val;
}


void
CrcFinder::setData1Val(const QByteArray &data1Val)
{
  m_data1Val = data1Val;
}


QByteArray
CrcFinder::data2Val() const
{
  return m_data2Val;
}


void
CrcFinder::setData2Val(const QByteArray &data2Val)
{
  m_data2Val = data2Val;
}


QByteArray
CrcFinder::data3Val() const
{
  return m_data3Val;
}


void
CrcFinder::setData3Val(const QByteArray &data3Val)
{
  m_data3Val = data3Val;
}


bool
CrcFinder::reflectInVal() const
{
  return m_reflectInVal;
}


void
CrcFinder::setReflectInVal(bool reflectInVal)
{
  m_reflectInVal = reflectInVal;
}


bool
CrcFinder::reflectOutVal() const
{
  return m_reflectOutVal;
}


void
CrcFinder::setReflectOutVal(bool reflectOutVal)
{
  m_reflectOutVal = reflectOutVal;
}


bool
CrcFinder::searchPolyOnly() const
{
  return m_searchPolyOnly;
}


void
CrcFinder::setSearchPolyOnly(bool searchPolyOnly)
{
  m_searchPolyOnly = searchPolyOnly;
}


ErrorCode
CrcFinder::validateWidthStr(const QString &widthstr)
{
  if (widthstr.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool ok    = false;
  int  width = widthstr.toInt(&ok, 10);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_DECIMAL_VALUE;
  }
  else if (width > 64)
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }
  else
  {
    m_widthVal = width;
    m_crcmask  = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
    m_crcmsb   = Q_UINT64_C(1) << (width - 1);
    return ErrorCode::kERROR_NO_ERROR;
  }
}


ErrorCode
CrcFinder::validatePolyStartStr(const QString &str, const int width)
{
  if (  (width <= 0)
     || (width > 64))
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }

  if (str.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool    ok  = false;
  quint64 val = str.toULongLong(&ok, 16);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  if (val != (m_crcmask & val))
  {
    return ErrorCode::kERROR_CRC_FINDER_POLY_START_IS_OUT_OF_RANGE;
  }

  m_polyStartVal = val;
  return ErrorCode::kERROR_NO_ERROR;
}


ErrorCode
CrcFinder::validatePolyEndStr(const QString &str, const int width)
{
  if (  (width <= 0)
     || (width > 64))
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }

  if (str.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool    ok  = false;
  quint64 val = str.toULongLong(&ok, 16);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  if (val != (m_crcmask & val))
  {
    return ErrorCode::kERROR_CRC_FINDER_POLY_END_IS_OUT_OF_RANGE;
  }

  m_polyEndVal = val;
  return ErrorCode::kERROR_NO_ERROR;
}


ErrorCode
CrcFinder::validateInitStr(const QString &str, const int width)
{
  if (  (width <= 0)
     || (width > 64))
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }

  if (str.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool    ok  = false;
  quint64 val = str.toULongLong(&ok, 16);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  if (val != (m_crcmask & val))
  {
    return ErrorCode::kERROR_CRC_FINDER_INIT_IS_OUT_OF_RANGE;
  }

  m_initVal = val;
  return ErrorCode::kERROR_NO_ERROR;
}


ErrorCode
CrcFinder::validateXorOutStr(const QString &str, const int width)
{
  if (  (width <= 0)
     || (width > 64))
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }

  if (str.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool    ok  = false;
  quint64 val = str.toULongLong(&ok, 16);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  if (val != (m_crcmask & val))
  {
    return ErrorCode::kERROR_CRC_FINDER_XOROUT_IS_OUT_OF_RANGE;
  }

  m_xorVal = val;
  return ErrorCode::kERROR_NO_ERROR;
}
