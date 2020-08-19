#include "crcfindertab.h"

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

    for (int i = 0; i < maxthreads * 2; i++)
    {
        QThread*   t      = new (std::nothrow) QThread;
        CrcSolver* solver = new (std::nothrow) CrcSolver;

        if (  t
           && solver)
        {
            threads_.push_back(t);
            solvers_.push_back(solver);
        }
        else
        {
            if (t)
            {
                delete t;
            }

            if (solver)
            {
                delete solver;
            }
        }
    }
}


CrcFinderTab::~CrcFinderTab()
{
    while (!threads_.isEmpty())
    {
        QThread* t = threads_.takeFirst();

        if (t)
        {
            if (t->isRunning())
            {
                t->requestInterruption();
                QThread::msleep(50);
                t->quit();
                t->wait();
                LOG_INFO("thread %s quit", t->objectName().toUtf8().data());
            }

            delete t;
        }
    }

    while (!solvers().isEmpty())
    {
        auto s = solvers_.takeFirst();

        if (s)
        {
            s->disconnect();
            delete s;
        }
    }
}


quint8
CrcFinderTab::widthVal() const
{
    return widthVal_;
}


void
CrcFinderTab::setWidthVal(const quint8& widthVal)
{
    widthVal_ = widthVal;
}


quint64
CrcFinderTab::polyStartVal() const
{
    return polyStartVal_;
}


void
CrcFinderTab::setPolyStartVal(const quint64& polyStartVal)
{
    polyStartVal_ = polyStartVal;
}


quint64
CrcFinderTab::polyEndVal() const
{
    return polyEndVal_;
}


void
CrcFinderTab::setPolyEndVal(const quint64& polyEndVal)
{
    polyEndVal_ = polyEndVal;
}


quint64
CrcFinderTab::initVal() const
{
    return initVal_;
}


void
CrcFinderTab::setInitVal(const quint64& initVal)
{
    initVal_ = initVal;
}


quint64
CrcFinderTab::xorVal() const
{
    return xorVal_;
}


void
CrcFinderTab::setXorVal(const quint64& xorVal)
{
    xorVal_ = xorVal;
}


QByteArray
CrcFinderTab::data1Val() const
{
    return data1Bytes_;
}


void
CrcFinderTab::setData1Val(const QByteArray& data1Val)
{
    data1Bytes_ = data1Val;
}


QByteArray
CrcFinderTab::data2Val() const
{
    return data2Bytes_;
}


void
CrcFinderTab::setData2Val(const QByteArray& data2Val)
{
    data2Bytes_ = data2Val;
}


QByteArray
CrcFinderTab::data3Val() const
{
    return data3Bytes_;
}


void
CrcFinderTab::setData3Val(const QByteArray& data3Val)
{
    data3Bytes_ = data3Val;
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


ErrorCode
CrcFinderTab::validateWidthStr(const QString& widthstr)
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
        widthVal_ = static_cast<quint8>(width);
        crcMask_  = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
        crcMsb_   = Q_UINT64_C(1) << (width - 1);
        return ErrorCode::kERROR_NO_ERROR;
    }
} // CrcFinderTab::validateWidthStr


ErrorCode
CrcFinderTab::validateStartPolyStr(const QString& str, const int width)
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

    if (val != (crcMask_ & val))
    {
        return ErrorCode::kERROR_CRC_FINDER_POLY_START_IS_OUT_OF_RANGE;
    }

    polyStartVal_ = val;
    return ErrorCode::kERROR_NO_ERROR;
} // CrcFinderTab::validateStartPolyStr


ErrorCode
CrcFinderTab::validateEndPolyStr(const QString& str, const int width)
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

    if (val != (crcMask_ & val))
    {
        return ErrorCode::kERROR_CRC_FINDER_POLY_END_IS_OUT_OF_RANGE;
    }

    polyEndVal_ = val;
    return ErrorCode::kERROR_NO_ERROR;
} // CrcFinderTab::validateEndPolyStr


ErrorCode
CrcFinderTab::validateInitStr(const QString& str, const int width)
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

    if (val != (crcMask_ & val))
    {
        return ErrorCode::kERROR_CRC_FINDER_INIT_IS_OUT_OF_RANGE;
    }

    initVal_ = val;
    return ErrorCode::kERROR_NO_ERROR;
} // CrcFinderTab::validateInitStr


ErrorCode
CrcFinderTab::validateXorOutStr(const QString& str, const int width)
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

    if (val != (crcMask_ & val))
    {
        return ErrorCode::kERROR_CRC_FINDER_XOROUT_IS_OUT_OF_RANGE;
    }

    xorVal_ = val;
    return ErrorCode::kERROR_NO_ERROR;
} // CrcFinderTab::validateXorOutStr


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


bool
CrcFinderTab::reflectOut() const
{
    return reflectOut_;
}


void
CrcFinderTab::setReflectOut(bool reflectOut)
{
    reflectOut_ = reflectOut;
}


bool
CrcFinderTab::reflectIn() const
{
    return reflectIn_;
}


void
CrcFinderTab::setReflectIn(bool reflectIn)
{
    reflectIn_ = reflectIn;
}


QByteArray
CrcFinderTab::data3Bytes() const
{
    return data3Bytes_;
}


void
CrcFinderTab::setData3Bytes(const QByteArray& data3Bytes)
{
    data3Bytes_ = data3Bytes;
}


QByteArray
CrcFinderTab::data2Bytes() const
{
    return data2Bytes_;
}


void
CrcFinderTab::setData2Bytes(const QByteArray& data2Bytes)
{
    data2Bytes_ = data2Bytes;
}


QByteArray
CrcFinderTab::data1Bytes() const
{
    return data1Bytes_;
}


void
CrcFinderTab::setData1Bytes(const QByteArray& data1Bytes)
{
    data1Bytes_ = data1Bytes;
}


QList<CrcSolver*>
CrcFinderTab::solvers() const
{
    return solvers_;
}


QList<CrcSolver*>&
CrcFinderTab::solvers_mutable()
{
    return solvers_;
}


void
CrcFinderTab::setSolvers(const QList<CrcSolver*>& solvers)
{
    solvers_ = solvers;
}


QList<QThread*>
CrcFinderTab::threads() const
{
    return threads_;
}


QList<QThread*>&
CrcFinderTab::threads_mutable()
{
    return threads_;
}


void
CrcFinderTab::setThreads(const QList<QThread*>& threads)
{
    threads_ = threads;
}


WipDialog*
CrcFinderTab::wipDialog()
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
