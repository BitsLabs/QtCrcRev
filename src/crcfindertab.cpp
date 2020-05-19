#include "crcfindertab.h"

CrcFinderTab::CrcFinderTab()
{
}


quint8
CrcFinderTab::widthVal() const
{
  return m_widthVal;
}


void
CrcFinderTab::setWidthVal(const quint8 &widthVal)
{
  m_widthVal = widthVal;
}


quint64
CrcFinderTab::polyStartVal() const
{
  return m_polyStartVal;
}


void
CrcFinderTab::setPolyStartVal(const quint64 &polyStartVal)
{
  m_polyStartVal = polyStartVal;
}


quint64
CrcFinderTab::polyEndVal() const
{
  return m_polyEndVal;
}


void
CrcFinderTab::setPolyEndVal(const quint64 &polyEndVal)
{
  m_polyEndVal = polyEndVal;
}


quint64
CrcFinderTab::initVal() const
{
  return m_initVal;
}


void
CrcFinderTab::setInitVal(const quint64 &initVal)
{
  m_initVal = initVal;
}


quint64
CrcFinderTab::xorVal() const
{
  return m_xorVal;
}


void
CrcFinderTab::setXorVal(const quint64 &xorVal)
{
  m_xorVal = xorVal;
}


QByteArray
CrcFinderTab::data1Val() const
{
  return m_data1Bytes;
}


void
CrcFinderTab::setData1Val(const QByteArray &data1Val)
{
  m_data1Bytes = data1Val;
}


QByteArray
CrcFinderTab::data2Val() const
{
  return m_data2Bytes;
}


void
CrcFinderTab::setData2Val(const QByteArray &data2Val)
{
  m_data2Bytes = data2Val;
}


QByteArray
CrcFinderTab::data3Val() const
{
  return m_data3Bytes;
}


void
CrcFinderTab::setData3Val(const QByteArray &data3Val)
{
  m_data3Bytes = data3Val;
}


bool
CrcFinderTab::reflectInVal() const
{
  return m_reflectInVal;
}


void
CrcFinderTab::setReflectInVal(bool reflectInVal)
{
  m_reflectInVal = reflectInVal;
}


bool
CrcFinderTab::reflectOutVal() const
{
  return m_reflectOutVal;
}


void
CrcFinderTab::setReflectOutVal(bool reflectOutVal)
{
  m_reflectOutVal = reflectOutVal;
}


bool
CrcFinderTab::searchPolyOnly() const
{
  return m_searchPolyOnly;
}


void
CrcFinderTab::setSearchPolyOnly(bool searchPolyOnly)
{
  m_searchPolyOnly = searchPolyOnly;
}


ErrorCode
CrcFinderTab::validateWidthStr(const QString &widthstr)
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
    m_widthVal = static_cast<quint8>(width);
    m_crcmask  = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
    m_crcmsb   = Q_UINT64_C(1) << (width - 1);
    return ErrorCode::kERROR_NO_ERROR;
  }
} // CrcFinderTab::validateWidthStr


ErrorCode
CrcFinderTab::validateStartPolyStr(const QString &str, const int width)
{
  if (  (width <= 1)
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
} // CrcFinderTab::validateStartPolyStr


ErrorCode
CrcFinderTab::validateEndPolyStr(const QString &str, const int width)
{
  if (  (width <= 1)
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
} // CrcFinderTab::validateEndPolyStr


ErrorCode
CrcFinderTab::validateInitStr(const QString &str, const int width)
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
} // CrcFinderTab::validateInitStr


ErrorCode
CrcFinderTab::validateXorOutStr(const QString &str, const int width)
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
} // CrcFinderTab::validateXorOutStr
