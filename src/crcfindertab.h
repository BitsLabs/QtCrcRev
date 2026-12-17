// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <QtGlobal>
#include <vector>
#include "wipdialog.h"
#include "common_defs.h"
#include "crcsolver.h"
#include "error_code.h"

class CrcFinderTab
{
public:
  explicit CrcFinderTab();
  ~CrcFinderTab();
  int crcWidth() { return crcWidth_; }
  quint64                  crcPolyStart() const;
  void                     setCrcPolyStart(const quint64& start);
  quint64                  crcPolyEnd() const;
  void                     setCrcPolyEnd(const quint64& end);
  void                     setCrcByteOrder(CrcByteOrder order);
  ErrorCode                validateWidthStr(const QString& widthstr);
  ErrorCode                validateStartPolyStr(const QString& str, const int width);
  ErrorCode                validateEndPolyStr(const QString& str, const int width);
  quint64                  crcMask() const;
  QList<CrcSolver *>       solvers() const;

  QList<QThread *>         threads() const;

  WipDialog*               wipDialog() const;
  quint32                  threadsStatus() const;
  quint32&                 threadStatus_mutable();
  void                     updateCrcSearchParam();

  const CrcSearchParam&    crcSearchParam() const;


  const QList<QByteArray>& crcDataList() const;
  QList<QByteArray>&       crcDataList_mutable();

  bool                     hasMinimumSizeData(const QList<QByteArray>& data_list, const int crc_width);

private:
  DISALLOW_COPY_AND_ASSIGN(CrcFinderTab);

  CrcSearchParam         crcSearchParam_;
  QList<QByteArray>      crcDataList_;
  int                    crcWidth_;
  quint64                crcPolyStart_;
  quint64                crcPolyEnd_;
  CrcByteOrder           crcByteOrder_ = CrcByteOrder::BigEndian;
  quint64                crcMask_;
  QList<CrcSolver *>     solvers_;
  QList<QThread *>       threads_;
  quint32                threadsStatus_;
  WipDialog *            wipDialog_;
}; // class CrcFinderTab
