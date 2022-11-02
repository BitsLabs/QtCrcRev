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
  void                   setcrcWidth(const int width);

  quint64                crcPolyStart() const;
  void                   setCrcPolyStart(const quint64& start);

  quint64                crcPolyEnd() const;
  void                   setCrcPolyEnd(const quint64& end);

  bool                   searchPolyOnly() const;
  void                   setSearchPolyOnly(bool searchPolyOnly);

  ErrorCode              validateWidthStr(const QString& widthstr);
  ErrorCode              validateStartPolyStr(const QString& str, const int width);
  ErrorCode              validateEndPolyStr(const QString& str, const int width);
  ErrorCode              validateInitStr(const QString& str, const int width);
  ErrorCode              validateXorOutStr(const QString& str, const int width);
  quint64                crcMsb() const;
  void                   setCrcMsb(const quint64& crcMsb);

  quint64                crcMask() const;
  void                   setCrcMask(const quint64& crcMask);

  bool                   reflectOut() const;
  void                   setReflectOut(bool reflectOut);

  bool                   reflectIn() const;
  void                   setReflectIn(bool reflectIn);

  const QByteArray&      data3Bytes() const;

  void                   setData3Bytes(const QByteArray& bytes);

  const QByteArray&      data2Bytes() const;

  void                   setData2Bytes(const QByteArray& bytes);

  const QByteArray&      data1Bytes() const;

  void                   setData1Bytes(const QByteArray& bytes);

  QList<CrcSolver *>     solvers() const;

  QList<CrcSolver *>&    solvers_mutable();

  void                   setSolvers(const QList<CrcSolver *>& cfSolvers);
  QList<QThread *>       threads() const;

  QList<QThread *>&      threads_mutable();

  void                   setThreads(const QList<QThread *>& threads);

  WipDialog*             wipDialog() const;

  quint32                threadsStatus() const;
  quint32&               threadStatus_mutable();
  void                   setThreadsStatus(const quint32& threadsStatus);
  void                   updatePolySearchParam();
  void                   updateCrcSearchParam();

  const CrcSearchParam & crcSearchParam() const;

  void                   setCrcSearchParam(const CrcSearchParam &newCrcSearchParam);

  const PolySearchParam &polySearchParam() const;

  void                   setPolySearchParam(const PolySearchParam &newPolySearchParam);
private:
  DISALLOW_COPY_AND_ASSIGN(CrcFinderTab);

  PolySearchParam         polySearchParam_;
  QList<PolySearchResult> polySearchResults_;
  CrcSearchParam crcSearchParam_;
  QList<CrcSearchResult>  crcSearchResults_;
  bool               searchPolyOnly_;
  QByteArray         data1Bytes_;
  QByteArray         data2Bytes_;
  QByteArray         data3Bytes_;
  int                crcWidth_;
  quint64            crcPolyStart_;
  quint64            crcPolyEnd_;
  quint64            crcMask_;
  quint64            crcMsb_;
  QList<CrcSolver *> solvers_;
  QList<QThread *>   threads_;
  quint32            threadsStatus_;
  WipDialog          *wipDialog_;
}; // class CrcFinderTab
