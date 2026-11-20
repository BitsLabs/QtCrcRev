#include "crcfindertab.h"
#include "crc_utils.h"
#include "logger.h"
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
  LOG_ENTER();

  while (!threads_.isEmpty())
  {
    QThread *t = threads_.takeFirst();

    if (t)
    {
      if (t->isRunning())
      {
        t->requestInterruption();
      }

      t->deleteLater();
    }
  }

  while (!solvers().isEmpty())
  {
    auto s = solvers_.takeFirst();

    if (s)
    {
      s->deleteLater();
    }
  }

  if (wipDialog_)
  {
    wipDialog_->deleteLater();
  }
}


void
CrcFinderTab::setcrcWidth(const int width)
{
  crcWidth_ = width;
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


bool
CrcFinderTab::searchPolyOnly() const
{
  return searchPolyOnly_;
}


void
CrcFinderTab::setSearchPolyOnly(bool searchPolyOnly)
{
  searchPolyOnly_ = searchPolyOnly;
}


CrcByteOrder
CrcFinderTab::crcByteOrder() const
{
  return crcByteOrder_;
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
  else if (width > 64)
  {
    return ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE;
  }
  else
  {
    crcWidth_ = width;
    crcMask_ = GEN_MASK64(crcWidth_);
    crcMsb_ = GEN_MSB64(crcWidth_);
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
CrcFinderTab::crcMsb() const
{
  return crcMsb_;
}


void
CrcFinderTab::setCrcMsb(const quint64& crcMsb)
{
  crcMsb_ = crcMsb;
}


quint64
CrcFinderTab::crcMask() const
{
  return crcMask_;
}


void
CrcFinderTab::setCrcMask(const quint64& crcMask)
{
  crcMask_ = crcMask;
}


QList<CrcSolver *>
CrcFinderTab::solvers() const
{
  return solvers_;
}


QList<CrcSolver *>&
CrcFinderTab::solvers_mutable()
{
  return solvers_;
}


void
CrcFinderTab::setSolvers(const QList<CrcSolver *>& solvers)
{
  solvers_ = solvers;
}


QList<QThread *>
CrcFinderTab::threads() const
{
  return threads_;
}


QList<QThread *>&
CrcFinderTab::threads_mutable()
{
  return threads_;
}


void
CrcFinderTab::setThreads(const QList<QThread *>& threads)
{
  threads_ = threads;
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
CrcFinderTab::setThreadsStatus(const quint32& threadsStatus)
{
  threadsStatus_ = threadsStatus;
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


void
CrcFinderTab::setCrcSearchParam(const CrcSearchParam &newCrcSearchParam)
{
  crcSearchParam_ = newCrcSearchParam;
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


void
CrcFinderTab::setCrcDataList(const QList<QByteArray>& value)
{
  crcDataList_ = value;
}


bool
CrcFinderTab::hasaMinimumSizeData(const QList<QByteArray>& data_list, const int crc_width)
{
  auto crc_bytes = (crc_width + CHAR_BIT - 1) / CHAR_BIT;
  auto min_bytes = crc_bytes + 1;

  foreach(auto data, data_list)
  {
    if (data.size() < min_bytes)
    {
      return false;
    }
  }
  return true;
}
