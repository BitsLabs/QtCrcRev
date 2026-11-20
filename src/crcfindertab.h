#pragma once

#include <QtGlobal>
#include <vector>
#include "wipdialog.h"
#include "common_defs.h"
#include "crcsolver.h"
#include "error_code.h"
// #include "logger.h"

class CrcFinderTab
{
public:
  explicit CrcFinderTab();
  ~CrcFinderTab();
  int crcWidth() { return crcWidth_; }
  void                     setcrcWidth(const int width);
  quint64                  crcPolyStart() const;
  void                     setCrcPolyStart(const quint64& start);
  quint64                  crcPolyEnd() const;
  void                     setCrcPolyEnd(const quint64& end);
  bool                     searchPolyOnly() const;
  void                     setSearchPolyOnly(bool searchPolyOnly);
  CrcByteOrder             crcByteOrder() const;
  void                     setCrcByteOrder(CrcByteOrder order);
  ErrorCode                validateWidthStr(const QString& widthstr);
  ErrorCode                validateStartPolyStr(const QString& str, const int width);
  ErrorCode                validateEndPolyStr(const QString& str, const int width);
  ErrorCode                validateInitStr(const QString& str, const int width);
  ErrorCode                validateXorOutStr(const QString& str, const int width);
  quint64                  crcMsb() const;
  void                     setCrcMsb(const quint64& crcMsb);
  quint64                  crcMask() const;
  void                     setCrcMask(const quint64& crcMask);
  bool                     reflectOut() const;
  void                     setReflectOut(bool reflectOut);
  bool                     reflectIn() const;
  void                     setReflectIn(bool reflectIn);
  QList<CrcSolver *>       solvers() const;

  QList<CrcSolver *>&      solvers_mutable();

  void                     setSolvers(const QList<CrcSolver *>& cfSolvers);
  QList<QThread *>         threads() const;

  QList<QThread *>&        threads_mutable();

  void                     setThreads(const QList<QThread *>& threads);
  WipDialog*               wipDialog() const;
  quint32                  threadsStatus() const;
  quint32&                 threadStatus_mutable();
  void                     setThreadsStatus(const quint32& threadsStatus);
  void                     updateCrcSearchParam();

  const CrcSearchParam&    crcSearchParam() const;

  void                     setCrcSearchParam(const CrcSearchParam& newCrcSearchParam);

  const QList<QByteArray>& crcDataList() const;
  QList<QByteArray>&       crcDataList_mutable();

  void                     setCrcDataList(const QList<QByteArray>& value);
  bool                     hasaMinimumSizeData(const QList<QByteArray>& data_list, const int crc_width);

private:
  DISALLOW_COPY_AND_ASSIGN(CrcFinderTab);

  CrcSearchParam         crcSearchParam_;
  QList<CrcSearchResult> crcSearchResults_;
  bool                   searchPolyOnly_;
  QList<QByteArray>      crcDataList_;
  int                    crcWidth_;
  quint64                crcPolyStart_;
  quint64                crcPolyEnd_;
  CrcByteOrder           crcByteOrder_ = CrcByteOrder::BigEndian;
  quint64                crcMask_;
  quint64                crcMsb_;
  QList<CrcSolver *>     solvers_;
  QList<QThread *>       threads_;
  quint32                threadsStatus_;
  WipDialog *            wipDialog_;
}; // class CrcFinderTab
