// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "crcfindertab.h"
#include "crc_utils.h"
#include <QThread>
#include <algorithm>

CrcFinderTab::CrcFinderTab()
  : threadsStatus_(0)
  , wipDialog_(new WipDialog)
{
  // create search threads
  int maxthreads = QThread::idealThreadCount();

  if (maxthreads < 4)
  {
    maxthreads = 4;
  }

  // threadsStatus_ keeps one bit per thread
  int totalthreads = std::min(maxthreads * 2, 32);

  for (int i = 0; i < totalthreads; i++)
  {
    QThread * t = new (std::nothrow) QThread;
    CrcSolver *solver = new (std::nothrow) CrcSolver;

    if (t && solver)
    {
      threads_.push_back(t);
      solvers_.push_back(solver);
      solver->moveToThread(t);
    }
    else
    {
      if (t)
      {
        t->deleteLater();
      }

      if (solver)
      {
        solver->deleteLater();
      }
    }
  }
}


CrcFinderTab::~CrcFinderTab()
{
  for (auto thread : threads_)
  {
    thread->requestInterruption();
    thread->quit();
  }
  for (auto thread : threads_)
    thread->wait();
  qDeleteAll(solvers_);
  qDeleteAll(threads_);
  delete wipDialog_;
}


quint64
CrcFinderTab::crcPolyStart() const
{
  return crcPolyStart_;
}


void
CrcFinderTab::setCrcPolyStart(const quint64& start)
{
  crcPolyStart_ = start;
}


quint64
CrcFinderTab::crcPolyEnd() const
{
  return crcPolyEnd_;
}


void
CrcFinderTab::setCrcPolyEnd(const quint64& end)
{
  crcPolyEnd_ = end;
}


void
CrcFinderTab::setCrcByteOrder(CrcByteOrder order)
{
  crcByteOrder_ = order;
}


ErrorCode
CrcFinderTab::validateWidthStr(const QString& widthstr)
{
  if (widthstr.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool ok = false;
  int width = widthstr.toInt(&ok, 10);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_DECIMAL_VALUE;
  }
  else if (width < 2 || width > 64)
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }
  else
  {
    crcWidth_ = width;
    crcMask_ = GEN_MASK64(crcWidth_);

    return ErrorCode::kERROR_NO_ERROR;
  }
} // CrcFinderTab::validateWidthStr


ErrorCode
CrcFinderTab::validateStartPolyStr(const QString& str, const int width)
{
  if ((width <= 1) || (width > 64))
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }

  if (str.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool ok = false;
  quint64 val = str.toULongLong(&ok, 16);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  if (val != (crcMask_ & val))
  {
    return ErrorCode::kERROR_CRC_FINDER_POLY_START_IS_OUT_OF_RANGE;
  }

  crcPolyStart_ = val;
  return ErrorCode::kERROR_NO_ERROR;
} // CrcFinderTab::validateStartPolyStr


ErrorCode
CrcFinderTab::validateEndPolyStr(const QString& str, const int width)
{
  if ((width <= 1) || (width > 64))
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }

  if (str.isEmpty())
  {
    return ErrorCode::kERROR_STRING_IS_EMPTY;
  }

  bool ok = false;
  quint64 val = str.toULongLong(&ok, 16);

  if (!ok)
  {
    return ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE;
  }

  if (val != (crcMask_ & val))
  {
    return ErrorCode::kERROR_CRC_FINDER_POLY_END_IS_OUT_OF_RANGE;
  }

  crcPolyEnd_ = val;
  return ErrorCode::kERROR_NO_ERROR;
} // CrcFinderTab::validateEndPolyStr


quint64
CrcFinderTab::crcMask() const
{
  return crcMask_;
}


QList<CrcSolver *>
CrcFinderTab::solvers() const
{
  return solvers_;
}


QList<QThread *>
CrcFinderTab::threads() const
{
  return threads_;
}


WipDialog *
CrcFinderTab::wipDialog() const
{
  return wipDialog_;
}


quint32
CrcFinderTab::threadsStatus() const
{
  return threadsStatus_;
}


quint32&
CrcFinderTab::threadStatus_mutable()
{
  return threadsStatus_;
}


void
CrcFinderTab::updateCrcSearchParam()
{
  crcSearchParam_.data = crcDataList_;
  crcSearchParam_.width = crcWidth_;
  crcSearchParam_.polystart = crcPolyStart_;
  crcSearchParam_.polyend = crcPolyEnd_;
  crcSearchParam_.byteOrder = crcByteOrder_;
  crcSearchParam_.shared = std::make_shared<CrcSearchShared>();   // fresh per search
}


const CrcSearchParam &
CrcFinderTab::crcSearchParam() const
{
  return crcSearchParam_;
}


const QList<QByteArray>&
CrcFinderTab::crcDataList() const
{
  return crcDataList_;
}


QList<QByteArray>&
CrcFinderTab::crcDataList_mutable()
{
  return crcDataList_;
}


bool
CrcFinderTab::hasMinimumSizeData(const QList<QByteArray>& data_list, const int crc_width)
{
  auto crc_bytes = (crc_width + CHAR_BIT - 1) / CHAR_BIT;
  auto min_bytes = crc_bytes + 1;

  if (data_list.isEmpty()) return false;
  for (const auto& data : data_list)
  {
    if (data.size() < min_bytes)
    {
      return false;
    }
  }
  return true;
}
