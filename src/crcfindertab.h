#pragma once

#include <QtGlobal>
#include <vector>
#include "common_defs.h"
#include "crcsolver.h"
#include "error_code.h"

class CrcFinderTab
{
public:
  explicit CrcFinderTab();
  quint8     widthVal() const;
  void       setWidthVal(const quint8 &widthVal);

  quint64    polyStartVal() const;
  void       setPolyStartVal(const quint64 &polyStartVal);

  quint64    polyEndVal() const;
  void       setPolyEndVal(const quint64 &polyEndVal);

  quint64    initVal() const;
  void       setInitVal(const quint64 &initVal);

  quint64    xorVal() const;
  void       setXorVal(const quint64 &xorVal);

  QByteArray data1Val() const;
  void       setData1Val(const QByteArray &data1Val);

  QByteArray data2Val() const;
  void       setData2Val(const QByteArray &data2Val);

  QByteArray data3Val() const;
  void       setData3Val(const QByteArray &data3Val);

  bool       reflectInVal() const;
  void       setReflectInVal(bool reflectInVal);

  bool       reflectOutVal() const;
  void       setReflectOutVal(bool reflectOutVal);

  bool       searchPolyOnly() const;
  void       setSearchPolyOnly(bool searchPolyOnly);
  ErrorCode  validateWidthStr(const QString &widthstr);
  ErrorCode  validateStartPolyStr(const QString &str, const int width);
  ErrorCode  validateEndPolyStr(const QString &str, const int width);
  ErrorCode  validateInitStr(const QString &str, const int width);
  ErrorCode  validateXorOutStr(const QString &str, const int width);
private:
  DISALLOW_COPY_AND_ASSIGN(CrcFinderTab);
  std::vector<CrcParams> m_results;
  quint8     m_widthVal;
  quint64    m_polyStartVal;
  quint64    m_polyEndVal;
  quint64    m_initVal;
  quint64    m_xorVal;
  QByteArray m_data1Bytes;
  QByteArray m_data2Bytes;
  QByteArray m_data3Bytes;
  bool       m_reflectInVal;
  bool       m_reflectOutVal;
  bool       m_searchPolyOnly;
  quint64    m_crcmask;
  quint64    m_crcmsb;
}; // class CrcFinderTab
