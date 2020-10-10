/*
 * =============================================================================
 * NOTICE: THIS SOFTWARE IS CONFIDENTIAL AND PROPRIETARY PROPERTY OF
 * Larixsoft, INC.
 * (c) Copyright 2019 Larixsoft, Inc. All rights reserved.
 *
 * name: crcsolver.cpp
 * date: 2019-06-23
 * =============================================================================
 */


#include <QCoreApplication>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QtEndian>
#include <algorithm>

#include "crcsolver.h"
#include "crcgen.h"
#include "crcdbl.h"
#include "crc_utils.h"
#include "constants.h"
#include "logger.h"
#include "common_defs.h"

using uint128_t = boost::multiprecision::uint128_t;

CrcSolver::CrcSolver()
    : state_(CrcSolverState::kSTATE_READY)
    , freeVariable_(64, false)
{
    tableByte128_.resize(256);
    tableWord128_.resize(16 * 256);

    tblIdxWidth_ = 8;
    sliceBy_     = 1;
    table128_.resize(1 << tblIdxWidth_);
    memset(table64_, 0, sizeof(table64_));
}


CrcSolver::~CrcSolver()
{
}


void
CrcSolver::setupCrcModel(const CrcParams& param)
{
    modelName_       = param.name;
    model_.name      = const_cast<char*>(modelName_.toStdString().c_str());
    model_.width     = param.width;
    model_.poly      = param.poly;
    model_.poly_hi   = param.poly_h;
    model_.init      = param.init;
    model_.init_hi   = param.init_h;
    model_.ref       = param.refin;
    model_.rev       = param.refout;
    model_.xorout    = param.xorout;
    model_.xorout_hi = param.xorout_h;
    model_.check     = param.check;
    model_.check_hi  = param.check_h;
    model_.res       = 0;
    model_.res_hi    = 0;

    crcShift_ = param.width < 8 ? 8 - param.width : 0;

    if (param.width <= 64)
    {
        generateCrcTable64();
    }
    else if (param.width <= 128)
    {
        generateCrcTable128();
    }

    msbmask128_ = static_cast<uint128_t>(1) << (model_.width - 1);
    crcmask128_ = ((msbmask128_ - 1) << 1) | 1;

    if (model_.width <= 64)
    {
        msbmask64_ = Q_UINT64_C(1) << (model_.width - 1);
        crcmask64_ = ((msbmask64_ - 1) << 1) | 1;
    }
} // CrcSolver::setupCrcModel


bool
CrcSolver::getId() const
{
    return myId_;
}


void
CrcSolver::setId(int id)
{
    myId_ = id;
}


CrcSolverState
CrcSolver::state() const
{
    return state_;
}


void
CrcSolver::setState(const CrcSolverState& state)
{
    state_ = state;
}


CrcSolverType
CrcSolver::getType() const
{
    return type_;
}


void
CrcSolver::setType(const CrcSolverType& type)
{
    type_ = type;
}


QString
CrcSolver::getModelName() const
{
    return modelName_;
}


void
CrcSolver::setModelName(const QString& modelName)
{
    modelName_ = modelName;
}


model_t
CrcSolver::getModel() const
{
    return model_;
}


void
CrcSolver::setModel(const model_t& model)
{
    model_ = model;
}


int
CrcSolver::getMyId() const
{
    return myId_;
}


void
CrcSolver::setMyId(int myId)
{
    myId_ = myId;
}


QVector<uint128_t>
CrcSolver::getTableByte128() const
{
    return tableByte128_;
}


void
CrcSolver::setTableByte128(const QVector<uint128_t>& tableByte128)
{
    tableByte128_ = tableByte128;
}


QVector<uint128_t>
CrcSolver::getTableWord128() const
{
    return tableWord128_;
}


void
CrcSolver::setTableWord128(const QVector<uint128_t>& tableWord128)
{
    tableWord128_ = tableWord128;
}


QVector<uint128_t>
CrcSolver::getTable128() const
{
    return table128_;
}


void
CrcSolver::setTable128(const QVector<uint128_t>& table128)
{
    table128_ = table128;
}


int
CrcSolver::getTblIdxWidth() const
{
    return tblIdxWidth_;
}


void
CrcSolver::setTblIdxWidth(int tblIdxWidth)
{
    tblIdxWidth_ = tblIdxWidth;
}


int
CrcSolver::getSliceBy() const
{
    return sliceBy_;
}


void
CrcSolver::setSliceBy(int sliceBy)
{
    sliceBy_ = sliceBy;
}


int
CrcSolver::getCrcShift() const
{
    return crcShift_;
}


void
CrcSolver::setCrcShift(int crcShift)
{
    crcShift_ = crcShift;
}


quint64*
CrcSolver::getLookupTable() const
{
    return nullptr;   // reinterpret_cast<quint64 *>(&(m_model.table_byte));
}


void
CrcSolver::on_startCrcCalculation(const QString&    filename,
                                  const CrcDataType fileType,
                                  const QByteArray& bytes,
                                  const std::size_t flag)
{
    uint128_t   res       = 0;
    std::size_t processed = 0;

    state_ = CrcSolverState::kSTATE_WORKING;

    if (flag & constants::kFlagInputFromFile)
    {
        res = calcCrc128(filename, fileType, flag, processed);
        emit ccCalculateDoneSig(res, QFileInfo(filename).size(), processed, 0);
        LOG_INFO("emit ccCalculateDoneSig for %s", filename.toStdString().c_str());
    }
    else
    {
        res = calcCrc128(bytes, processed);
        emit ccCalculateDoneSig(res, bytes.size(), processed, 0);
        LOG_INFO("emit ccCalculateDoneSig for data");
    }
}


void
CrcSolver::on_startCrcPolySearch(const QByteArray& data1,
                                 const QByteArray& data2,
                                 const int         width,
                                 const quint64     polystart,
                                 const quint64     polyend,
                                 const bool        refin,
                                 const bool        refout,
                                 const int         tag)
{
    int id          = tag & 0xFF;
    int myTotal     = tag >> 8;
    int interrupted = false;

    if (  (myId_ != id)
       || (state_ != CrcSolverState::kSTATE_READY))
    {
        return;
    }

    state_ = CrcSolverState::kSTATE_WORKING;
    quint64 myStart = 0;
    quint64 myEnd   = 0;

    calculateMyRange(polystart, polyend, id, myTotal, myStart, myEnd);

#if 0
    LOG_TRACE(
        "received signal to start search for poly on thread %p, id = %d, total = %d,tag = %x, start = %llX,end = %llX",
        static_cast<void*>(QThread::currentThreadId()),
        id,
        myTotal,
        tag,
        myStart,
        myEnd);
#endif

    if (data1.size() != data2.size())
    {
        LOG_ERROR("data1.size %d is not the same as data2.size %d", data1.size(), data2.size());
        emit cfSearchCompletedSig(tag);
        return;
    }

    if (  !myStart
       || !myEnd)
    {
        emit cfSearchCompletedSig(tag);
        return;
    }

    quint64       crc1        = utils::extractCrcValue(data1, width);
    quint64       crc2        = utils::extractCrcValue(data2, width);
    int           crcbytes    = (width + 7) / 8;
    int           len         = data1.size() - crcbytes;
    quint64       total       = myEnd - myStart;
    float         curprogress = 0.0;
    qint64        elapsedms   = 0;
    qint64        durationms  = 0;
    QString       elapsedtimestr;
    QString       totaltimestr;
    QString       remaintimestr;
    QElapsedTimer elapsedtimer;
    QElapsedTimer refreshtimer;

    elapsedtimer.start();
    refreshtimer.start();

    emit    updateStatusBarMsgSig(tr("Searching for polynominals ..."), 0);
    QString wipOpName = QString(tr("Searching for polynominals ..."));

    /*INDENT_DISABLE*/
    QString wipExtraInfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                             .arg(refin ? "True" : "False")
                             .arg(refout ? "True" : "False");
    /*INDENT_ENABLE*/

    if (myId_ == 0)
    {
        emit updateWipGuiInfoSig(wipOpName, wipExtraInfo, 0.0, "00:00:01", "00:00:01", "00:00:01",
                                 CrcSolverState::kSTATE_WORKING);
    }

    // check predefined algorithms first
    int predefinednum = sizeof(constants::kPredefinedCrcAlgorithms) / sizeof(CrcParams);

    // for (int j = 0; j < predefinednum; j++)
    int index = 0;

    for (auto& param : constants::kPredefinedCrcAlgorithms)
    {
        QCoreApplication::processEvents();
        // CrcParams param = constants::kPredefinedCrcAlgorithms[j];

        if (  (param.width == width)
           && (myId_ == 0))
        {
            emit        updateStatusBarMsgSig(QString(tr("Checking predefined algorithm: %1").arg(param.name)), 0);
            std::size_t processed;

            // need reset the model everything before a new crc calculation.
            // the model information will be changed during the calculation process
            setupCrcModel(param);
            QByteArray indata1 = QByteArray(data1.constData(), len);
            uint128_t  crcval1 = calcCrc128(indata1, processed);
            quint64    crc1hi { 0 }, crc1lo{ 0 };
            utils::decompose128(crcval1, crc1hi, crc1lo);

            setupCrcModel(param);
            QByteArray indata2 = QByteArray(data2.constData(), len);
            uint128_t  crcval2 = calcCrc128(indata2, processed);
            quint64    crc2hi, crc2lo;
            utils::decompose128(crcval2, crc2hi, crc2lo);

            if (  (crc1lo == crc1)
               && (crc2lo == crc2))
            {
                emit cfSearchPolyNewPolySig(param);
            }
        }

        // update the WorkInProgress Dialog GUI information now
        QString wippredefinedinfo(tr("Checking prefined algorithm: %1 ...").arg(param.name));

        curprogress = ((index++) * 1.0f) / (predefinednum * 1.0f);

        if (  (refreshtimer.elapsed() >= 1000)
           && (myId_ == 0))
        {
            elapsedms      = elapsedtimer.elapsed();
            durationms     = qint64(elapsedms / curprogress);
            elapsedtimestr = utils::secondsToDhms(quint64(elapsedms / 1000));
            totaltimestr   = utils::secondsToDhms(quint64(durationms / 1000));
            remaintimestr  = utils::secondsToDhms(quint64((durationms - elapsedms)) / 1000);
            // INDENT_DISABLE
        QString statusmsg = QString("Searching for prefined polynominal, %1% completed")
                                .arg(double(curprogress * 100.0f), 6, 'f', 2, ' ');

        emit updateStatusBarMsgSig(statusmsg, 0);
        emit updateWipGuiInfoSig(wipOpName,
                              wippredefinedinfo,
                              curprogress * 100,
                              elapsedtimestr,
                              remaintimestr,
                              totaltimestr,
                              CrcSolverState::kSTATE_WORKING);
            // INDENT_ENABLE
            refreshtimer.restart();
        }

        while (state_ == CrcSolverState::kSTATE_PAUSED)
        {
            QCoreApplication::processEvents();

            // this allow us to stop the process during pause state
            if (QThread::currentThread()->isInterruptionRequested())
            {
                interrupted = true;
                state_      = CrcSolverState::kSTATE_READY;
                break;
            }

            if (myId_ == 0)
            {
                wipExtraInfo = QString("The search process is paused");
                emit updateWipGuiInfoSig(wipOpName, wipExtraInfo, curprogress * 100.0f, elapsedtimestr, remaintimestr,
                                         totaltimestr, CrcSolverState::kSTATE_PAUSED);
                emit updateStatusBarMsgSig(tr("The search process is paused"), 0);
            }
        }

        // to handle the interrupt request received during pause state
        if (  (interrupted == true)
           || (state_ != CrcSolverState::kSTATE_WORKING))
        {
            break;
        }

        // this is to handle the stop request during regular search process
        if (  QThread::currentThread()->isInterruptionRequested()
           || (state_ != CrcSolverState::kSTATE_WORKING))
        {
            interrupted = true;
            state_      = CrcSolverState::kSTATE_READY;
            break;
        }
    }

    for (quint64 poly = myStart; poly <= myEnd; poly++)
    {
        // if stop request received during checking predefined algorithms,no need to continue
        if (QThread::currentThread()->isInterruptionRequested())
        {
            LOG_INFO("thread %d interrupted", myId_);
            break;
        }

        QCoreApplication::processEvents();

        if (poly & 0x01)
        {
#if 1
            quint64 tmpcrc1 = calcHomogeneousCRC(data1.constData(), len, poly, width, refin, refout);
            quint64 tmpcrc2 = calcHomogeneousCRC(data2.constData(), len, poly, width, refin, refout);

            if (((tmpcrc1 ^ tmpcrc2)) == ((crc1 ^ crc2)))
#else
            QByteArray tmpba = utils::QByteArrayXor(data1, data2);

            if (calcHomogeneousCRC(tmpba.constData(), data1.size(), poly, width, refin, refout) == 0)
#endif
            {
                LOG_INFO(">>>>>find poly candidate as 0x%llX", poly);
                CrcParams param;
                param.width    = static_cast<unsigned char>(width);
                param.poly_h   = 0;
                param.poly     = poly;
                param.refin    = refin;
                param.refout   = refout;
                param.init_h   = 0;
                param.init     = 0;
                param.xorout_h = 0;
                param.xorout   = 0;
                param.check_h  = 0;
                param.check    = 0;
                param.checkstr = "123456789";
                // INDENT_DISABLE
                param.name     =  QString("CRC-%1-%2")
                                    .arg(width, 2, 10, QChar('0'))
                                    .arg(poly, (width + 3) / 4, 16, QChar('0')).toUpper();
                // INDENT_ENABLE
                emit cfSearchPolyNewPolySig(param);
            }
        }

        quint64 calculated = poly - myStart;
        curprogress = (calculated * 1.0f) / (total * 1.0f);

        if (  (refreshtimer.elapsed() >= 1000)
           && (myId_ == 0))
        {
            elapsedms      = elapsedtimer.elapsed();
            durationms     = qint64(elapsedms / curprogress);
            elapsedtimestr = utils::secondsToDhms(quint64(elapsedms) / 1000);
            totaltimestr   = utils::secondsToDhms(quint64(durationms) / 1000);
            remaintimestr  = utils::secondsToDhms(quint64(durationms - elapsedms) / 1000);
            /*INDENT_DISABLE*/
            QString statusmsg = QString("Searching polynominal from 0x%1 to 0x%2, %3% completed")
                                    .arg(polystart,0,16)
                                    .arg(polyend,0,16)
                                    .arg(double(curprogress)*100,0,'f',2);

            wipExtraInfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                              .arg(refin ? "True" : "False")
                              .arg(refout ? "True" : "False");
            /*INDENT_ENABLE*/
            emit updateStatusBarMsgSig(statusmsg, 0);
            emit updateWipGuiInfoSig(wipOpName, wipExtraInfo, curprogress * 100, elapsedtimestr, remaintimestr,
                                     totaltimestr, CrcSolverState::kSTATE_WORKING);
            refreshtimer.restart();
        }

        while (state_ == CrcSolverState::kSTATE_PAUSED)
        {
            QCoreApplication::processEvents();

            // this is to handle the stop request during the pause state
            if (QThread::currentThread()->isInterruptionRequested())
            {
                interrupted = true;
                state_      = CrcSolverState::kSTATE_READY;
                break;
            }

            if (myId_ == 0)
            {
                wipExtraInfo = QString("The search process is paused now");
                emit updateWipGuiInfoSig(wipOpName, wipExtraInfo, curprogress * 100, elapsedtimestr, remaintimestr,
                                         totaltimestr, CrcSolverState::kSTATE_PAUSED);
                emit updateStatusBarMsgSig(tr("The search process is paused"), 0);
            }
        }

        // this is to handle the stop request received during pause state
        if (interrupted == true)
        {
            break;
        }

        // this is to handle stop request during regular search process
        if (  QThread::currentThread()->isInterruptionRequested()
           || (state_ != CrcSolverState::kSTATE_WORKING))
        {
            interrupted = true;
            state_      = CrcSolverState::kSTATE_READY;
            break;
        }
    }

    if (myId_ == 0)
    {
        emit updateStatusBarMsgSig(tr("Search for polynominal completed"), 0);
        emit updateWipGuiInfoSig(wipOpName, wipExtraInfo, 1.0 * 100, totaltimestr, "00:00:00", totaltimestr,
                                 CrcSolverState::kSTATE_READY);
    }

    emit cfSearchCompletedSig(tag);
    state_ = CrcSolverState::kSTATE_READY;
} // CrcSolver::on_startCrcPolySearch


void
CrcSolver::on_startCrcParamsSearch(const QByteArray& data1,
                                   const QByteArray& data2,
                                   const QByteArray& data3,
                                   const int         width,
                                   const quint64     polystart,
                                   const quint64     polyend,
                                   const quint64     init,
                                   const quint64     xorout,
                                   const bool        refin,
                                   const bool        refout,
                                   const int         tag)
{
    UNUSED_VAR(init);
    UNUSED_VAR(xorout);
    int id          = tag & 0xFF;
    int total       = tag >> 8;
    int interrupted = false;

    if (myId_ == id)
    {
        // m_stopCrcSearchPoly = false;

        state_ = CrcSolverState::kSTATE_WORKING;
        quint64 mys = 0;
        quint64 mye = 0;
        calculateMyRange(polystart, polyend, id, total, mys, mye);

#if 0
        LOG_TRACE(
            "received signal to start search for params on thread %p, id = %d, total = %d,tag = %x, start = %llX,end = %llX",
            static_cast<void*>(QThread::currentThreadId()),
            id,
            total,
            tag,
            mys,
            mye);
#endif

        if (data1.size() != data2.size())
        {
            LOG_ERROR("data1.size %d is not the same as data2.size %d", data1.size(), data2.size());
            emit cfSearchCompletedSig(tag);
            state_ = CrcSolverState::kSTATE_READY;
            return;
        }

        if (  !mys
           || !mye)
        {
            emit cfSearchCompletedSig(tag);
            state_ = CrcSolverState::kSTATE_READY;

            return;
        }

        quint64       C1_val      = utils::extractCrcValue(data1, width);
        quint64       C2_val      = utils::extractCrcValue(data2, width);
        quint64       C3_val      = utils::extractCrcValue(data3, width);
        int           crcbytes    = (width + 7) / 8;
        int           len         = data1.size() - crcbytes;
        int           len3        = data3.size() - crcbytes;
        quint64       total       = mye - mys;
        float         curprogress = 0.0;
        qint64        elapsedms   = 0;
        qint64        durationms  = 0;
        QString       elapsedtimestr;
        QString       totaltimestr;
        QString       remaintimestr;
        QElapsedTimer elapsedtimer;
        QElapsedTimer refreshtimer;

        elapsedtimer.start();
        refreshtimer.start();

        emit    updateStatusBarMsgSig(tr("Searching for CRC models ..."), 0);
        QString wipopname = QString(tr("Searching for CRC models ..."));

        /*INDENT_DISABLE*/
        QString wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                                  .arg(refin ? "True" : "False")
                                  .arg(refout ? "True" : "False");

        if (myId_ == 0)
        {
          emit updateWipGuiInfoSig(wipopname,
                                   wipextrainfo,
                                   0.0,
                                   "00:00:01",
                                   "00:00:01",
                                   "00:00:01",
                                   CrcSolverState::kSTATE_WORKING);
        }
        /*INDENT_ENABLE*/

        // check predefined algorithms first
        int predefinednum = sizeof(constants::kPredefinedCrcAlgorithms) / sizeof(CrcParams);
        int j = 0;

        for (auto& param: constants::kPredefinedCrcAlgorithms)
        {
            QCoreApplication::processEvents();
            // CrcParams param = constants::kPredefinedCrcAlgorithms[j];

            if (  (param.width == width)
               && (myId_ == 0))
            {
                emit        updateStatusBarMsgSig(QString(tr("Checking predefined algorithm: %1").arg(param.name)), 0);
                std::size_t processed;

                // need reset the model everything before a new crc calculation.
                // the model information will be changed during the calculation process
                setupCrcModel(param);
                QByteArray indata1 = QByteArray(data1.constData(), len);
                uint128_t  crcval1 = calcCrc128(indata1, processed);
                quint64    crc1hi, crc1lo;
                utils::decompose128(crcval1, crc1hi, crc1lo);

                setupCrcModel(param);
                QByteArray indata2 = QByteArray(data2.constData(), len);
                uint128_t  crcval2 = calcCrc128(indata2, processed);
                quint64    crc2hi, crc2lo;
                utils::decompose128(crcval2, crc2hi, crc2lo);


                setupCrcModel(param);
                QByteArray indata3 = QByteArray(data3.constData(), len3);
                uint128_t  crcval3 = calcCrc128(indata3, processed);
                quint64    crc3hi, crc3lo;
                utils::decompose128(crcval3, crc3hi, crc3lo);

                if (  (crc1lo == C1_val)
                   && (crc2lo == C2_val)
                   && (crc3lo == C3_val))
                {
                    emit cfSearchParamsNewParamSig(param);
                }
            }

            // update the WorkInProgress Dialog GUI information now
            QString wippredefinedinfo(tr("Checking prefined algorithm: %1 ...").arg(param.name));

            curprogress = (((j++) + 1) * 1.0f) / (predefinednum * 1.0f);

            if (  (refreshtimer.elapsed() >= 1000)
               && (myId_ == 0))
            {
                elapsedms      = elapsedtimer.elapsed();
                durationms     = static_cast<qint64>(elapsedms / curprogress);
                elapsedtimestr = utils::secondsToDhms(static_cast<quint64>(elapsedms) / 1000);
                totaltimestr   = utils::secondsToDhms(static_cast<quint64>(durationms) / 1000);
                remaintimestr  = utils::secondsToDhms(static_cast<quint64>(durationms - elapsedms) / 1000);
                /*INDENT_DISABLE*/
        QString statusmsg = QString("Searching for prefined polynominal, %1% completed")
                                .arg(static_cast<double>(curprogress * 100), 6, 'f', 2, ' ');
                /*INDENT_ENABLE*/
                emit updateStatusBarMsgSig(statusmsg, 0);
                emit updateWipGuiInfoSig(wipopname, wippredefinedinfo, curprogress * 100, elapsedtimestr, remaintimestr,
                                         totaltimestr, CrcSolverState::kSTATE_WORKING);
                refreshtimer.restart();
            }

            while (state_ == CrcSolverState::kSTATE_PAUSED)
            {
                QCoreApplication::processEvents();

                // this allows us to stop the process during pause state
                if (QThread::currentThread()->isInterruptionRequested())
                {
                    LOG_INFO("tag %x isInterruptionRequested when state = %d", int(tag), int(state_));
                    interrupted = true;
                    state_      = CrcSolverState::kSTATE_READY;
                    break;
                }

                if (myId_ == 0)
                {
                    wipextrainfo = QString("The search process is paused");
                    emit updateWipGuiInfoSig(wipopname, wipextrainfo, curprogress * 100, elapsedtimestr, remaintimestr,
                                             totaltimestr, CrcSolverState::kSTATE_PAUSED);
                    emit updateStatusBarMsgSig(tr("The search process is paused"), 0);
                }
            }

            // to handle the interrupt request received during pause state
            if (  (interrupted == true)
               || (state_ != CrcSolverState::kSTATE_WORKING))
            {
                break;
            }

            // this is to handle the stop request during regular search process
            if (QThread::currentThread()->isInterruptionRequested())
            {
                interrupted = true;
                LOG_INFO("tag %x isInterruptionRequested when state = %d", int(tag), int(state_));
                state_ = CrcSolverState::kSTATE_READY;
                break;
            }
        }

        for (quint64 poly = mys; poly <= mye; poly++)
        {
            // if stop request received during checking predefined algorithms,no need to continue
            if (  interrupted
               || (state_ != CrcSolverState::kSTATE_WORKING))
            {
                break;
            }

            QCoreApplication::processEvents();

            if (poly & 0x01)
            {
                quint64 D1 = calcHomogeneousCRC(data1.constData(), len, poly, width, refin, refout);
                quint64 D2 = calcHomogeneousCRC(data2.constData(), len, poly, width, refin, refout);

                if (((D1 ^ D2)) == ((C1_val ^ C2_val)))
                {
                    LOG_INFO("find poly candidate as 0x%llX", poly);
                    CrcParams param;
                    param.width    = quint8(width);
                    param.poly_h   = 0;
                    param.poly     = poly;
                    param.refin    = refin;
                    param.refout   = refout;
                    param.init_h   = 0;
                    param.init     = 0;
                    param.xorout_h = 0;
                    param.xorout   = 0;
                    param.check_h  = 0;
                    param.check    = 0;
                    param.checkstr = "123456789";
                    param.name     = QString("CRC-%1-%2").arg(width, 2, 10, QChar('0')).arg(poly,
                                                                                            (width + 3) / 4,
                                                                                            16,
                                                                                            QChar('0')).toUpper();

                    // caculate the init and xor


                    // verify the params with all three data


                    // emit cfSearchPolyNewPoly(param);
                }
            }

            quint64 calculated = poly - mys;
            curprogress = (calculated * 1.0f) / (total * 1.0f);

            if (  (refreshtimer.elapsed() >= 1000)
               && (myId_ == 0))
            {
                elapsedms      = elapsedtimer.elapsed();
                durationms     = qint32(elapsedms / curprogress);
                elapsedtimestr = utils::secondsToDhms(quint64(elapsedms) / 1000);
                totaltimestr   = utils::secondsToDhms(quint64(durationms) / 1000);
                remaintimestr  = utils::secondsToDhms(quint64(durationms - elapsedms) / 1000);

                // INDENT_DISABLE
                QString statusmsg = QString("Searching polynominal from 0x%1 to 0x%2, %3% completed")
                                        .arg(polystart, 0, 16)
                                        .arg(polyend, 0, 16)
                                        .arg(double(curprogress) * 100, 0, 'f', 2);

                wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                                   .arg(refin ? "True" : "False")
                                   .arg(refout ? "True" : "False");
                // INDENT_ENABLE
                emit updateStatusBarMsgSig(statusmsg, 0);
                emit updateWipGuiInfoSig(wipopname, wipextrainfo, curprogress * 100, elapsedtimestr, remaintimestr,
                                         totaltimestr, CrcSolverState::kSTATE_WORKING);
                refreshtimer.restart();
            }

            while (state_ == CrcSolverState::kSTATE_PAUSED)
            {
                QCoreApplication::processEvents();

                // this is to handle the stop request during the pause state
                if (QThread::currentThread()->isInterruptionRequested())
                {
                    interrupted = true;
                    LOG_INFO("tag %x isInterruptionRequested when state = %d", int(tag), int(state_));
                    state_ = CrcSolverState::kSTATE_READY;
                    break;
                }

                if (myId_ == 0)
                {
                    wipextrainfo = QString("The search process is paused now");
                    emit updateWipGuiInfoSig(wipopname, wipextrainfo, curprogress * 100, elapsedtimestr, remaintimestr,
                                             totaltimestr, CrcSolverState::kSTATE_PAUSED);
                    emit updateStatusBarMsgSig(tr("The search process is paused"), 0);
                }
            }

            // this is to handle the stop request received during pause state
            if (interrupted == true)
            {
                break;
            }

            // this is to handle stop request during regular search process
            if (QThread::currentThread()->isInterruptionRequested())
            {
                LOG_INFO("tag %x isInterruptionRequested when state = %d", int(tag), int(state_));
                interrupted = true;
                state_      = CrcSolverState::kSTATE_READY;
                break;
            }
        }

        if (myId_ == 0)
        {
            emit updateStatusBarMsgSig(tr("Search for polynominal completed"), 0);
            emit updateWipGuiInfoSig(wipopname, wipextrainfo, 1.0 * 100, totaltimestr, "00:00:00", totaltimestr,
                                     CrcSolverState::kSTATE_READY);
        }

        emit cfSearchCompletedSig(tag);
        // LOG_INFO("emit crcSearchPolyDone(%x)", tag);
        state_ = CrcSolverState::kSTATE_READY;
    }
} // CrcSolver::on_startCrcParamsSearch


void
CrcSolver::on_pauseCrcSearch(bool paused)
{
    if (paused)
    {
        state_ = CrcSolverState::kSTATE_PAUSED;
        // LOG_INFO("solver %d paused", myId_);
    }
    else
    {
        state_ = CrcSolverState::kSTATE_WORKING;
        // LOG_INFO("solver %d working", myId_);
    }

    // LOG_INFO("%s:   m_pauseSearch = %d", __FUNCTION__, paused);
}


quint8*
CrcSolver::removeBOM(quint8* data, qint32& size)
{
    // utf-8
    if (  (data[0] == 0xEF)
       && (data[1] == 0xBB)
       && (data[2] == 0xBF))
    {
        size = 3;
        return data + 3;
    }

    // utf-16-BE
    if (  (data[0] == 0xFE)
       && (data[1] == 0xFF))
    {
        size = 2;
        return data + 2;
    }

    // utf-16-LE
    if (  (data[0] == 0xFF)
       && (data[1] == 0xFE))
    {
        size = 2;
        return data + 2;
    }

    // utf-32-BE
    if (  (data[0] == 0x00)
       && (data[1] == 0x00)
       && (data[2] == 0xFE)
       && (data[3] == 0xFF))
    {
        size = 4;
        return data + 4;
    }

    // utf-32-LE
    if (  (data[0] == 0xFF)
       && (data[1] == 0xFE)
       && (data[2] == 0x00)
       && (data[3] == 0x00))
    {
        size = 4;
        return data + 4;
    }

    // utf-7
    if (  (data[0] == 0x2B)
       && (data[1] == 0x2F)
       && (data[2] == 0x76)
       && (data[3] == 0x38))
    {
        size = 4;
        return data + 4;
    }

    // utf-7
    if (  (data[0] == 0x2B)
       && (data[1] == 0x2F)
       && (data[2] == 0x76)
       && (data[3] == 0x39))
    {
        size = 4;
        return data + 4;
    }

    // utf-7
    if (  (data[0] == 0x2B)
       && (data[1] == 0x2F)
       && (data[2] == 0x76)
       && (data[3] == 0x2B))
    {
        size = 4;
        return data + 4;
    }

    // utf-7
    if (  (data[0] == 0x2B)
       && (data[1] == 0x2F)
       && (data[2] == 0x76)
       && (data[3] == 0x2F))
    {
        size = 4;
        return data + 4;
    }

    // utf-7
    if (  (data[0] == 0x2B)
       && (data[1] == 0x2F)
       && (data[2] == 0x76)
       && (data[3] == 0x38)
       && (data[4] == 0x2D))
    {
        size = 5;
        return data + 5;
    }

    // utf-1
    if (  (data[0] == 0xF7)
       && (data[1] == 0x64)
       && (data[2] == 0x4C))
    {
        size = 3;
        return data + 3;
    }

    // utf-ebcdic
    if (  (data[0] == 0xDD)
       && (data[1] == 0x73)
       && (data[2] == 0x66)
       && (data[3] == 0x73))
    {
        size = 4;
        return data + 4;
    }

    // scsu
    if (  (data[0] == 0x0E)
       && (data[1] == 0xFE)
       && (data[2] == 0xFF))
    {
        size = 3;
        return data + 3;
    }

    // bocu-1
    if (  (data[0] == 0xFB)
       && (data[1] == 0xEE)
       && (data[2] == 0x28))
    {
        size = 3;
        return data + 3;
    }

    // gb-18030
    if (  (data[0] == 0x84)
       && (data[1] == 0x31)
       && (data[2] == 0x95)
       && (data[3] == 0x33))
    {
        size = 4;
        return data + 4;
    }

    return data;
} // CRCSolver::removeBOM


uint128_t
CrcSolver::calcCrcPlainTextFile128(const QString& filename, const std::size_t flag, std::size_t& processed)
{
    UNUSED_VAR(flag);
    QFile inputfile(filename);

    processed = 0;
    qint64    totalsize = 0;
    uint128_t crc128    = utils::compose128(model_.init_hi, model_.init);

    if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
    {
        totalsize = inputfile.size();

        if (totalsize == 0)
        {
            emit openFileReadFailedSig(filename, tr("File is empty or cannot be read"), "");
            return model_.init;
        }

        int    preprogress  = 0;
        int    currprogress = 0;
        word_t crchi;
        word_t crclo;
        ::process_model(&model_);

        ::crc_bitwise_dbl(&model_, &crchi, &crclo, nullptr, 0);

        while (!QThread::currentThread()->isInterruptionRequested())
        {
            QByteArray lineread = inputfile.readLine();
            processed += lineread.size();

            if (  (lineread.size() == 0)
               || (processed > std::size_t(totalsize)))
            {
                processed -= lineread.size();
                break;
            }

            if (flag & constants::kFlagRemoveLineEndings)
            {
                if (lineread.endsWith("\r\n"))
                {
                    lineread.chop(2);
                }
                else if (lineread.endsWith("\n"))
                {
                    lineread.chop(1);
                }
            }

            unsigned char const* data = reinterpret_cast<unsigned char const*>(lineread.data());
            ::crc_bitwise_dbl(&model_, &crchi, &crclo, data, std::size_t(lineread.size()));
            crc128       = utils::compose128(crchi, crclo);
            currprogress = int((processed * 100.0) / totalsize);

            if (currprogress - preprogress > 1)
            {
                emit updateProcessedBytesSig(processed, totalsize);
                preprogress = currprogress;
            }

            QCoreApplication::processEvents();
        }

        inputfile.close();
        return crc128;
    }
    else
    {
        emit openFileReadFailedSig(filename, inputfile.errorString(), "");
        return model_.init;
    }
} // CrcSolver::calcCrcPlainTextFile128


quint64
CrcSolver::calcCrcPlainTextFile64(const QString& filename, const std::size_t flag, std::size_t& processed)
{
    QFile   inputfile(filename);
    quint64 crc64 = 0;

    processed = 0;
    qint64 totalsize = 0;

    if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
    {
        totalsize = inputfile.size();

        if (totalsize == 0)
        {
            emit openFileReadFailedSig(filename, tr("File is empty or cannot be read"), "");
            inputfile.close();
            return model_.init;
        }

        ::process_model(&model_);

        QByteArray contents;

        if (totalsize <= 256)
        {
            crc64 = ::crc_bitwise(&model_, 0, nullptr, 0);

            while (true)
            {
                QByteArray lineread = inputfile.readLine();
                processed += lineread.size();

                if (  (lineread.size() == 0)
                   || (processed > std::size_t(totalsize)))
                {
                    processed -= lineread.size();
                    break;
                }

                if (flag & constants::kFlagRemoveLineEndings)
                {
                    if (lineread.endsWith("\r\n"))
                    {
                        lineread.chop(2);
                    }
                    else if (lineread.endsWith("\n"))
                    {
                        lineread.chop(1);
                    }
                }

                crc64 = ::crc_bitwise(&model_, crc64, lineread.constData(), std::size_t(lineread.size()));
                QCoreApplication::processEvents();
            }
        }
        else if (totalsize <= 256 * 8)
        {
            ::crc_table_bytewise(&model_);
            crc64 = ::crc_bytewise(&model_, 0, nullptr, 0);

            while (!QThread::currentThread()->isInterruptionRequested())
            {
                QByteArray lineread = inputfile.readLine();
                processed += lineread.size();

                if (  (lineread.size() == 0)
                   || (processed > std::size_t(totalsize)))
                {
                    processed -= lineread.size();
                    break;
                }

                if (flag & constants::kFlagRemoveLineEndings)
                {
                    if (lineread.endsWith("\r\n"))
                    {
                        lineread.chop(2);
                    }
                    else if (lineread.endsWith("\n"))
                    {
                        lineread.chop(1);
                    }
                }

                crc64 = ::crc_bytewise(&model_, crc64, lineread.constData(), std::size_t(lineread.size()));
                QCoreApplication::processEvents();
            }
        }
        else // large file
        {
            int preprogress  = 0;
            int currprogress = 0;

            ::crc_table_wordwise(&model_);
            crc64 = ::crc_wordwise(&model_, 0, nullptr, 0);

            while (!QThread::currentThread()->isInterruptionRequested())
            {
                QByteArray lineread = inputfile.readLine();
                processed += lineread.size();

                if (  (lineread.size() == 0)
                   || (processed > std::size_t(totalsize)))
                {
                    processed -= lineread.size();
                    break;
                }

                if (flag & constants::kFlagRemoveLineEndings)
                {
                    if (lineread.endsWith("\r\n"))
                    {
                        lineread.chop(2);
                    }
                    else if (lineread.endsWith("\n"))
                    {
                        lineread.chop(1);
                    }
                }

                crc64        = ::crc_wordwise(&model_, crc64, lineread.constData(), std::size_t(lineread.size()));
                currprogress = int((processed * 100.0) / totalsize);

                if (currprogress - preprogress > 1)
                {
                    emit updateProcessedBytesSig(processed, totalsize);
                    preprogress = currprogress;
                }

                QCoreApplication::processEvents();
            }
        }

        inputfile.close();
    }
    else
    {
        emit openFileReadFailedSig(filename, inputfile.errorString(), "");
        crc64 = model_.init;
    }

    return crc64;
} // CrcSolver::calcCrcPlainTextFile64


uint128_t
CrcSolver::calcCrcPlainTextFile(const QString& filename, const std::size_t flag, std::size_t& processed)
{
    LOG_TRACE("processAsciiFile: %s, flag: 0x%lX", filename.toStdString().c_str(), flag);

    if (model_.width <= 64)
    {
        quint64 crc64 = calcCrcPlainTextFile64(filename, flag, processed);
        return utils::compose128(0, crc64);
    }
    else if (model_.width <= 128)
    {
        return calcCrcPlainTextFile128(filename, flag, processed);
    }
    else
    {
        return utils::compose128(model_.init_hi, model_.init);
    }
}


uint128_t
CrcSolver::calcCrcHexFile128(const QString& filename, std::size_t& processed)
{
    QFile inputfile(filename);

    processed = 0;
    qint64 totalSize = 0;

    if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
    {
        totalSize = inputfile.size();

        if (totalSize == 0)
        {
            emit openFileReadFailedSig(filename, tr("File is empty or cannot be read"), "");
            return model_.init;
        }

        word_t    crc64   = 0;
        word_t    crc64_h = 0;
        uint128_t crc128;
        crcProcessModel128(&model_);

        if (totalSize <= 256)
        {
            ::crc_bitwise_dbl(&model_, &crc64_h, &crc64, nullptr, 0);
            // read all the data in one shot

            QByteArray content;

            while (true)
            {
                QByteArray lineread = inputfile.readLine();
                processed += lineread.size();

                if (  (lineread.size() == 0)
                   || (processed > std::size_t(totalSize)))
                {
                    processed -= lineread.size();
                    break;
                }

                content += lineread;
            }

            QByteArray hexba = QByteArray::fromHex(content);
            ::crc_bitwise_dbl(&model_,
                              &crc64_h,
                              &crc64,
                              reinterpret_cast<unsigned const char*>(hexba.data()),
                              size_t(hexba.size()));
            return utils::compose128(crc64_h, crc64);
        }
        else
        {
            genCrcTableBytewise128(&model_);
            crc128    = calcCrcBytewise128(&model_, 0, nullptr, 0);
            processed = 0;

            QByteArray content;

            while (!QThread::currentThread()->isInterruptionRequested())
            {
                QByteArray lineread = inputfile.readLine();
                processed += std::size_t(lineread.size());

                if (  (lineread.size() == 0)
                   || (processed > std::size_t(totalSize)))
                {
                    processed -= lineread.size();
                    break;
                }

                QByteArray hexba = QByteArray::fromHex(lineread);
                crc128 = calcCrcBytewise128(&model_, crc128, hexba.data(), size_t(hexba.size()));
                QCoreApplication::processEvents();
            }

            return crc128;
        }
    }
    else
    {
        emit openFileReadFailedSig(filename, inputfile.errorString(), "");
        return model_.init;
    }
} // CrcSolver::calcCrcHexFile128


quint64
CrcSolver::calcCrcHexFile64(const QString& filename, std::size_t& processed)
{
    QFile inputfile(filename);

    processed = 0;
    qint64 totalsize = 0;

    if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
    {
        totalsize = inputfile.size();

        if (totalsize == 0)
        {
            emit openFileReadFailedSig(filename, tr("File is empty or cannot read"), "");
            return model_.init;
        }

        quint64    crc64 = model_.init;
        ::process_model(&model_);
        QByteArray baBuffer(constants::kOneMegaBytes, '0');

        if (totalsize <= 256)
        {
            crc64 = ::crc_bitwise(&model_, 0, nullptr, 0);
            QByteArray ba = inputfile.readAll();
            processed = std::size_t(ba.size());
            QByteArray hexba = QByteArray::fromHex(ba);
            crc64 = ::crc_bitwise(&model_, crc64, hexba.constData(), static_cast<std::size_t>(hexba.size()));
        }
        else if (totalsize <= 256 * 8)
        {
            ::crc_table_bytewise(&model_);
            crc64 = ::crc_bytewise(&model_, 0, nullptr, 0);
            QByteArray ba = inputfile.readAll();
            processed = std::size_t(ba.size());
            QByteArray hexba = QByteArray::fromHex(ba);
            crc64 = ::crc_bytewise(&model_, crc64, hexba.constData(), static_cast<std::size_t>(hexba.size()));
        }
        else
        {
            // start to calculate and update gui
            int preprogress = 0;
            int curprogress = 0;

            ::crc_table_wordwise(&model_);
            crc64 = ::crc_wordwise(&model_, 0, nullptr, 0);

            while (!QThread::currentThread()->isInterruptionRequested())
            {
                QByteArray lineread = inputfile.readLine();
                processed += lineread.size();

                if (  (lineread.size() == 0)
                   || (processed > std::size_t(totalsize)))
                {
                    processed -= lineread.size();
                    break;
                }

                QByteArray ba = QByteArray::fromHex(lineread);
                crc64       = ::crc_wordwise(&model_, crc64, ba.constData(), static_cast<std::size_t>(ba.size()));
                curprogress = int((processed * 100.0) / totalsize);

                if (curprogress - preprogress >= 1)
                {
                    emit updateProcessedBytesSig(qint64(processed), totalsize);
                    preprogress = curprogress;
                }

                QCoreApplication::processEvents();
            }
        }

        inputfile.close();
        return crc64;
    }
    else
    {
        emit openFileReadFailedSig(filename, inputfile.errorString(), "");
        return model_.init;
    }
} // CrcSolver::calcCrcHexFile64


uint128_t
CrcSolver::calcCrcHexFile(const QString& filename, std::size_t& processed)
{
    if (model_.width <= 64)
    {
        quint64 crc64 = calcCrcHexFile64(filename, processed);
        return utils::compose128(0, crc64);
    }
    else if (model_.width <= 128)
    {
        return calcCrcHexFile128(filename, processed);
    }
    else
    {
        return utils::compose128(model_.init_hi, model_.init);
    }
}


uint128_t
CrcSolver::calcCrcBinaryFile128(const QString& filename, const CrcDataType datatype, std::size_t& processedBytes)
{
    QFile     inputfile(filename);
    uint128_t crc128 = utils::compose128(model_.init_hi, model_.init);

    processedBytes = 0;
    // LOG_ENTER();

    if (inputfile.open(QIODevice::ReadOnly))
    {
        qint64 totalsize = inputfile.size();

        if (totalsize == 0)
        {
            emit openFileReadFailedSig(filename, tr("File is Empty or Cannot Read"), "");
            return crc128;
        }

        int    preprogress = 0;
        int    curprogress = 0;
        qint64 readbytes   = 0;
        qint64 leftbytes   = totalsize - readbytes;

        // start to calculate crc
        crcProcessModel128(&model_);
        genCrcTableBytewise128(&model_);
        crc128 = calcCrcBytewise128(&model_, 0, nullptr, 0);

        QSharedPointer<QByteArray> readbuffer = QSharedPointer<QByteArray>(new QByteArray);
        readbuffer->reserve(2 * constants::kOneMegaBytes);

        while (leftbytes > 0)
        {
            QCoreApplication::processEvents();

            if (QThread::currentThread()->isInterruptionRequested())
            {
                break;
            }

            readbuffer->resize(constants::kOneMegaBytes);
            qint64 reads = inputfile.read(readbuffer->data(), constants::kOneMegaBytes);
            readbuffer->truncate(int(reads));
            readbytes += reads;
            leftbytes -= reads;

            if (reads == 0)
            {
                QString extra = QString(tr("Trying to read %1 bytes, but can only read %2 bytes")).arg(totalsize).arg(
                    readbytes);
                emit    openFileReadFailedSig(filename, inputfile.errorString(), extra);
                break;
            }

            if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
            {
                QByteArray hexba = QByteArray::fromHex(*readbuffer.get());
                crc128 = calcCrcBytewise128(&model_,
                                            crc128,
                                            static_cast<void const*>(hexba.data()),
                                            std::size_t(hexba.size()));
                processedBytes += std::size_t(hexba.size());
            }
            else
            {
                crc128 = calcCrcBytewise128(&model_,
                                            crc128,
                                            static_cast<void const*>(readbuffer->data()),
                                            std::size_t(reads));
                processedBytes += std::size_t(reads);
            }

            curprogress = int((readbytes * 100.0) / totalsize);

            if (curprogress - preprogress >= 1)
            {
                emit updateProcessedBytesSig(readbytes, totalsize);
                preprogress = curprogress;
            }
        }

        inputfile.close();
        return crc128;
    }
    else
    {
        emit openFileReadFailedSig(filename, inputfile.errorString(), "");
        return crc128;
    }
} // CrcSolver::calcCrc128BinaryFile128


quint64
CrcSolver::calcCrcBinaryFile64(const QString& filename, const CrcDataType datatype, std::size_t& processed)
{
    QFile      inputfile(filename);
    QByteArray hexba;

    processed = 0;

    if (inputfile.open(QIODevice::ReadOnly))
    {
        qint64 totalsize = inputfile.size();

        if (totalsize == 0)
        {
            emit openFileReadFailedSig(filename, tr("File is empty or cannot read"), "");
            return model_.init;
        }

        quint64 crc64 = model_.init;
        ::process_model(&model_);

        if (totalsize <= 256)
        {
            crc64 = ::crc_bitwise(&model_, 0, nullptr, 0);
            QByteArray ba = inputfile.readAll();

            if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
            {
                hexba     = QByteArray::fromHex(ba);
                crc64     = ::crc_bitwise(&model_, crc64, hexba.data(), size_t(hexba.size()));
                processed = size_t(hexba.size());
            }
            else
            {
                crc64     = ::crc_bitwise(&model_, crc64, ba.data(), size_t(ba.size()));
                processed = size_t(ba.size());
            }
        }
        else if (totalsize <= 256 * 8)
        {
            ::crc_table_bytewise(&model_);
            crc64 = ::crc_bytewise(&model_, 0, nullptr, 0);
            QByteArray ba = inputfile.readAll();

            if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
            {
                hexba     = QByteArray::fromHex(ba);
                crc64     = ::crc_bytewise(&model_, crc64, hexba.data(), size_t(hexba.size()));
                processed = size_t(hexba.size());
            }
            else
            {
                crc64     = ::crc_bytewise(&model_, crc64, ba.data(), size_t(ba.size()));
                processed = size_t(ba.size());
            }
        }
        else
        {
            // start to calculate and update gui
            int    preprogress = 0;
            int    curprogress = 0;
            qint64 readbytes   = 0;
            qint64 leftbytes   = totalsize - readbytes;

            ::crc_table_wordwise(&model_);
            crc64     = ::crc_wordwise(&model_, 0, nullptr, 0);
            processed = 0;


            QSharedPointer<QByteArray> readbuffer = QSharedPointer<QByteArray>(new QByteArray);
            readbuffer->reserve(2 * constants::kOneMegaBytes);

            while (  (leftbytes > 0)
                  && (!QThread::currentThread()->isInterruptionRequested()))
            {
                readbuffer->resize(constants::kOneMegaBytes);
                qint64 reads = inputfile.read(readbuffer->data(), constants::kOneMegaBytes);
                readbuffer->truncate(int(reads));
                readbytes += reads;
                leftbytes -= reads;

                if (reads == 0)
                {
                    QString extra = QString(tr("Trying to read %1 bytes, but only read %2 bytes")).arg(totalsize).arg(
                        readbytes);
                    emit    openFileReadFailedSig(filename, inputfile.errorString(), extra);
                    inputfile.close();
                    return crc64;
                }

                if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
                {
                    hexba      = QByteArray::fromHex(*readbuffer.get());
                    crc64      = ::crc_wordwise(&model_, crc64, hexba.constData(), std::size_t(hexba.size()));
                    processed += std::size_t(hexba.size());
                }
                else
                {
                    crc64      = ::crc_wordwise(&model_, crc64, readbuffer->data(), std::size_t(reads));
                    processed += std::size_t(reads);
                }

                curprogress = int((readbytes * 100.0) / totalsize);

                if (curprogress - preprogress >= 1)
                {
                    emit updateProcessedBytesSig(readbytes, totalsize);
                    preprogress = curprogress;
                }

                QCoreApplication::processEvents();
            }
        }

        LOG_INFO("calcCrc128BinaryFile64 Done");
        inputfile.close();
        return crc64;
    }
    else
    {
        emit openFileReadFailedSig(filename, inputfile.errorString(), "");
        return model_.init;
    }
} // CrcSolver::calcCrc128BinaryFile64


uint128_t
CrcSolver::calcCrcBinaryFile(const QString& filename, const CrcDataType datatype, std::size_t& processedBytes)
{
    if (model_.width <= 64)
    {
        quint64 crc64 = calcCrcBinaryFile64(filename, datatype, processedBytes);
        return utils::compose128(0, crc64);
    }
    else if (model_.width <= 128)
    {
        return calcCrcBinaryFile128(filename, datatype, processedBytes);
    }
    else
    {
        processedBytes = 0;
        return utils::compose128(model_.init_hi, model_.init);
    }
}


uint128_t
CrcSolver::calcCrc128(const QByteArray& inData, std::size_t& processed)
{
    processed = 0;

    if (inData.size() == 0)
    {
        return utils::compose128(model_.init_hi, model_.init);
    }

    quint64 crc = 0;

    processed = static_cast<std::size_t>(inData.size());

    if (model_.width <= 64)
    {
        crc = crcTableDriven64(inData);
        return utils::compose128(0, crc);
    }
    else if (model_.width <= 128)
    {
        return crcTableDriven128(inData);
    }
    else
    {
        return utils::compose128(model_.init_hi, model_.init);
    }
} // CrcSolver::calcCrc128


uint128_t
CrcSolver::calcCrc128(const QString& filename, const CrcDataType type, std::size_t flag, std::size_t& processed)
{
    uint128_t res = 0;

    switch (type)
    {
      case CrcDataType::kDATATYPE_BINARY_DATA:
          res = calcCrcBinaryFile(filename, type, processed);
          break;

      case CrcDataType::kDATATYPE_HEX_STRING:
          res = calcCrcHexFile(filename, processed);
          break;

      case CrcDataType::kDATATYPE_ASCII_STRING:
          res = calcCrcPlainTextFile(filename, flag, processed);
          break;

      default:
          processed = 0;
    }

    return res;
} // CrcSolver::calcCrc128


void
CrcSolver::crcProcessModel128(model_t* model)
{
    if (!model)
    {
        return;
    }

    if (model->ref)
    {
        reverse_dbl(&model->poly_hi, &model->poly, model->width);
    }

    if (model->rev)
    {
        reverse_dbl(&model->init_hi, &model->init, model->width);
    }

    model->init    ^= model->xorout;
    model->init_hi ^= model->xorout_hi;
    model->rev     ^= model->ref;
}


QString
CrcSolver::lookupTableStr(const quint64* table, const int length, const quint8 hexwidth) const
{
    QString lutstr = "";

    for (int i = 0; i < length; i++)
    {
        if (  (i != 0)
           && (i % 16 == 0))
        {
            lutstr += "\n    ";
        }

        if (i == 0)
        {
            lutstr += "   {";
        }

        QString     pltxt;
        QTextStream plts(&pltxt);

        plts.setIntegerBase(16);
        plts.setFieldWidth(hexwidth);
        plts.setPadChar('0');
        plts << table[i];
        lutstr += "0x";
        lutstr += pltxt.toUpper();

        if (  ((i + 1) % 16 == 0)
           && (i != 255))
        {
            lutstr += ",";
        }
        else if (i != 255)
        {
            lutstr += ", ";
        }
    }

    lutstr.append('}');
    return lutstr;
} // CrcSolver::lookupTableStr


QString
CrcSolver::getLookupTableStr() const
{
    int      d = (model_.width + 3) >> 2;
    QString  lutstr;
    QString  crctabletype;
    unsigned little = 1;

    little = *((unsigned char*)(&little));

    ::process_model(const_cast<model_t*>(&model_));
    ::crc_table_bytewise(const_cast<model_t*>(&model_));

    if (model_.width <= CHAR_BIT)
    {
        crctabletype = "uint8_t";
    }
    else if (model_.width <= SHRT_BIT)
    {
        crctabletype = "uint16_t";
    }
    else if (model_.width <= WORD_BIT)
    {
        crctabletype = "uint32_t";
    }
    else if (model_.width <= LONG_BIT)
    {
        crctabletype = "uint64_t";
    }
    else
    {
        crctabletype = "uintmax_t";
    }

    if (  (  little
          && (  model_.ref
             || (model_.width <= 8)))
       || (  !little
          && !model_.ref
          && (model_.width == INTMAX_BIT)))
    {
        d = little ? model_.ref ? (model_.width + 3) >> 2 : ((model_.width + 7) >> 3) << 1 : WORDCHARS << 1; // hex digits per entry
    }
    else
    {
        d = (model_.width + 3) >> 2; // hex digits per entry
    }

    lutstr += "static const ";
    lutstr += crctabletype;
    lutstr += " table_byte[256] = {\n";
    const quint64* datap = reinterpret_cast<const quint64*>(&(model_.table_byte));

    lutstr += lookupTableStr(datap, 256, d).replace("{", " ").replace("}", "");
    lutstr += "\n}\n";

    return lutstr;
} // CrcSolver::getLookupTableStr


QString
CrcSolver::getSlicingBy8LookupTableStr() const
{
    QString  lutstr; //= lookupTableStr(m_model.table_byte, 256, m_model.width);
    // determine endianess of this machine
    unsigned little = 1;

    little = *((unsigned char*)(&little));
    unsigned d = little ? model_.ref ? (model_.width + 3) >> 2 : ((model_.width + 7) >> 3) << 1 : WORDCHARS << 1; // hex digits per entry
    QString  crctabletype;

    if (model_.width <= CHAR_BIT)
    {
        crctabletype = "uint8_t";
    }
    else if (model_.width <= SHRT_BIT)
    {
        crctabletype = "uint16_t";
    }
    else if (model_.width <= WORD_BIT)
    {
        crctabletype = "uint32_t";
    }
    else if (model_.width <= LONG_BIT)
    {
        crctabletype = "uint64_t";
    }
    else
    {
        crctabletype = "uintmax_t";
    }

    ::process_model(const_cast<model_t*>(&model_));
    ::crc_table_wordwise(const_cast<model_t*>(&model_));


    lutstr += "static const ";
    lutstr += crctabletype;
    lutstr += " table_word[8][256] = {\n";

    for (int i = 0; i < WORDCHARS; i++)
    {
        const quint64* datap = reinterpret_cast<const quint64*>(&(model_.table_word[i]));
        lutstr += lookupTableStr(datap, 256, d);

        if (i != WORDCHARS - 1)
        {
            lutstr += ",\n\n";
        }
        else
        {
            lutstr += "\n";
        }
    }

    lutstr += "}";

    return lutstr;
} // CrcSolver::getSlicingBy8LookupTableStr


uint128_t
CrcSolver::calcCrcBitwise128(model_t* model, uint128_t crc, void const* data, size_t len)
{
    unsigned char* buf     = static_cast<unsigned char*>(const_cast<void*>(data));
    uint128_t      poly    = utils::compose128(model->poly_hi, model->poly);
    uint128_t      msbmask = static_cast<uint128_t>(1) << (model->width - 1);
    uint128_t      crcmask = ((msbmask - 1) << 1) | 1;
    uint128_t      xorout  = utils::compose128(model->xorout_hi, model->xorout);

    /* if requested, return the initial CRC */
    if (buf == nullptr)
    {
        return utils::compose128(model->init_hi, model->init);
    }

    /* pre-process the CRC */
    crc ^= xorout;

    if (model->rev)
    {
        crc = utils::reverse128(crc, model->width);
    }

    /* process the input data a bit at a time */
    if (model->ref)
    {
        crc &= crcmask;

        while (len--)
        {
            crc ^= *buf++;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
            crc  = crc & 1 ? (crc >> 1) ^ poly : crc >> 1;
        }
    }
    else if (model->width <= 8)
    {
        unsigned shift = 8 - model->width;        /* 0..7 */
        poly <<= shift;
        crc  <<= shift;

        while (len--)
        {
            crc ^= *buf++;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & 0x80 ? (crc << 1) ^ poly : crc << 1;
        }

        crc >>= shift;
        crc  &= crcmask;
    }
    else
    {
        unsigned shift = model->width - 8;         /* 1..WORDBITS-8 */

        while (len--)
        {
            crc ^= static_cast<uint128_t>(*buf++) << shift;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
            crc  = crc & msbmask ? (crc << 1) ^ poly : crc << 1;
        }

        crc &= crcmask;
    }

    /* post-process and return the CRC */
    if (model->rev)
    {
        crc = utils::reverse128(crc, model->width);
    }

    return crc ^ xorout;
} // CrcSolver::calcCrcbitwise128


void
CrcSolver::genCrcTableBytewise128(model_t* model)
{
    if (!model)
    {
        return;
    }

    unsigned char k;
    uint128_t     crc;

    k = 0;

    do
    {
        crc = calcCrcBitwise128(model, 0, &k, 1);

        if (model->rev)
        {
            crc = utils::reverse128(crc, model->width);
        }

        if (  (model->width < 8)
           && !model->ref)
        {
            crc <<= (8 - model->width);
        }

        tableByte128_[k] = crc;
    } while (++k);
} // CrcSolver::crc_table_bytewise128


uint128_t
CrcSolver::calcCrcBytewise128(model_t* model, uint128_t crc, void const* data, size_t len)
{
    unsigned char* buf = static_cast<unsigned char*>(const_cast<void*>(data));

    /* if requested, return the initial CRC */
    if (  (buf == nullptr)
       || (model == nullptr))
    {
        return utils::compose128(model->init_hi, model->init);
    }

    int       width   = model->width;
    uint128_t msbmask = static_cast<uint128_t>(1) << (width - 1);
    uint128_t crcmask = ((msbmask - 1) << 1) | 1;

    /* pre-process the CRC */
    if (model->rev)
    {
        crc = utils::reverse128(crc, model->width);
    }

    /* process the input data a byte at a time */
    if (model->ref)
    {
        crc &= crcmask;

        while (len--)
        {
            crc = (crc >> 8) ^ tableByte128_[static_cast<quint8>((crc ^ (*(buf++))) & 0xff)];
        }
    }
    else if (model->width <= 8)
    {
        unsigned shift;

        shift = 8 - model->width;         /* 0..7 */
        crc <<= shift;

        while (len--)
        {
            crc = tableByte128_[static_cast<quint8>(crc ^ (*(buf++)))];
        }

        crc >>= shift;
    }
    else
    {
        unsigned shift;

        shift = model->width - 8;         /* 1..WORDBITS-8 */

        while (len--)
        {
            crc = (crc << 8) ^ tableByte128_[static_cast<quint8>(((crc >> shift) ^ (*(buf++))) & 0xff)];
        }

        crc &= crcmask;
    }

    /* post-process and return the CRC */
    if (model->rev)
    {
        crc = utils::reverse128(crc, model->width);
    }

    return crc;
} // CrcSolver::calcCrcBytewise128


bool
CrcSolver::generateSourceCodeToFile(const QString& dirname, const QString& name)
{
    // create test source files
    FILE* tfilehandle = nullptr;
    FILE* cfilehandle = nullptr;
    FILE* hfilehandle = nullptr;
    char  cfilename[FILENAME_MAX];
    char  algorithm[FILENAME_MAX];
    char  hfilename[FILENAME_MAX];
    char  tfilename[FILENAME_MAX];

    memset(cfilename, 0, sizeof(cfilename));
    memset(algorithm, 0, sizeof(algorithm));
    memset(hfilename, 0, sizeof(hfilename));
    memset(tfilename, 0, sizeof(tfilename));

    QString cfilenamestr = QDir(dirname).filePath(name + QString(".c"));
    QString hfilenamestr = QDir(dirname).filePath(name + QString(".h"));
    QString tfilenamestr = QDir(dirname).filePath(name + QString("_test.c"));

    ::snprintf(cfilename, FILENAME_MAX, "%s", cfilenamestr.toStdString().c_str());
    ::snprintf(hfilename, FILENAME_MAX, "%s", hfilenamestr.toStdString().c_str());
    ::snprintf(tfilename, FILENAME_MAX, "%s", tfilenamestr.toStdString().c_str());
    ::snprintf(algorithm, FILENAME_MAX, "%s", name.toStdString().c_str());

    tfilehandle = ::fopen(tfilename, "w");

    if (tfilehandle == nullptr)
    {
        emit openFileWriteFailedSig(tfilenamestr, QString(strerror(errno)), "");
        return false;
    }

    cfilehandle = ::fopen(cfilename, "w");

    if (tfilehandle == nullptr)
    {
        emit openFileWriteFailedSig(cfilenamestr, QString(strerror(errno)), "");
        return false;
    }

    hfilehandle = ::fopen(hfilename, "w");

    if (tfilehandle == nullptr)
    {
        emit openFileWriteFailedSig(hfilenamestr, QString(strerror(errno)), "");
        return false;
    }

    // generate the test file
    generateTestFile(tfilehandle, algorithm);

    // generate the c and h file
    ::process_model(&model_);
    ::crc_gen(&model_, algorithm, hfilehandle, cfilehandle, nullptr, tfilehandle);
    ::fprintf(tfilehandle, "\n" "    return 0;\n" "}\n");

    // cleanup
    ::fclose(cfilehandle);
    ::fclose(hfilehandle);
    ::fclose(tfilehandle);
    return true;
} // CrcSolver::generateSourceCodeToFile


uint128_t
CrcSolver::calculateCheck()
{
    unsigned char const str[] = "123456789";
    word_t crc_hi, crc;

    ::process_model(&model_);
    ::crc_bitwise_dbl(&model_, &crc_hi, &crc, nullptr, 0);
    ::crc_bitwise_dbl(&model_, &crc_hi, &crc, str, 9);

    return utils::compose128(crc_hi, crc);
}


void
CrcSolver::generateTestFile(FILE* tfile, char* name)
{
    if (  !tfile
       || !name)
    {
        return;
    }

    /*INDENT_DISABLE*/
    fprintf(tfile,
      "#include <stdio.h>\n"
      "#include <stdlib.h>\n"
      "#include <stdint.h>\n"
      "#include <time.h>\n"
      "#include \"%s.h\"\n"
      "\n"
      "int main(void)\n"
      "{\n"
      "    unsigned char data[31];\n"
      "    srandom(time(NULL));\n"
      "    {\n"
      "        uint32_t ran = 1;\n"
      "        size_t n = sizeof(data);\n"
      "\n"
      "        do {\n"
      "            if (ran < 0x100)\n"
      "            {\n"
      "                ran = (ran << 31) + random();\n"
      "            }\n\n"
      "            data[--n] = ran & 0xff;\n"
      "            ran >>= 8;\n"
      "        } while (n);\n\n"
      "    }\n"
      "    %s init, crc;\n",
      name, model_.width <= 8  ? "uint8_t"  :
            model_.width <= 16 ? "uint16_t" :
            model_.width <= 32 ? "uint32_t" :
          model_.width <= 64 ? "uint64_t" : "uintmax_t");
    /*INDENT_ENABLE*/
    QString summarystr = generateModelSummary();
    ::fprintf(tfile, "%s", summarystr.toStdString().c_str());
} // CrcSolver::generateTestFile


QString
CrcSolver::generateModelSummary()
{
    QString     pltxt;
    QTextStream plts(&pltxt);

    // plts.setIntegerBase(16);
    // plts.setFieldWidth(width);
    // plts.setPadChar('0');
    plts << "    \n\n    // CRC Algorithm Details:\n";
    plts << "    // Name   : \"" << modelName_ << "\"\n";
    plts << "    // Width  : " << model_.width << "\n";
    plts << "    // Poly   : 0x" << utils::uint128ToHexString(utils::compose128(model_.poly_hi, model_.poly),
                                                              model_.width) << "\n";
    plts << "    // Init   : 0x" << utils::uint128ToHexString(utils::compose128(model_.init_hi, model_.init),
                                                              model_.width) << "\n";
    plts << "    // RefIn  : " << (model_.ref ? QString("True") : QString("False")) << "\n";
    plts << "    // RefOut : " << (model_.rev ? QString("True") : QString("False")) << "\n";
    plts << "    // XorOut : 0x" << utils::uint128ToHexString(utils::compose128(model_.xorout_hi, model_.xorout),
                                                              model_.width) << "\n";
    plts << "    // Check  : 0x" << utils::uint128ToHexString(utils::compose128(model_.check_hi, model_.check),
                                                              model_.width) << "\n";

    return pltxt;
}


void
CrcSolver::calculateMyRange(const quint64 start,
                            const quint64 end,
                            const int     id,
                            const int     total,
                            quint64&      myStart,
                            quint64&      myEnd)
{
    quint64 piece    = (end - start + 1) / static_cast<quint64>(total);
    quint64 reminder = (end - start + 1) % static_cast<quint64>(total);
    quint64 pstart   = start;
    quint64 pend     = pstart;

    // LOG_TRACE("piece = %llu", piece);

    for (int i = 0; i < total; i++)
    {
        // LOG_TRACE("id = %d, pstart = %llX", id, pstart);

        if (pstart <= end)
        {
            pend = pstart + piece - 1;

            if (reminder > 0)
            {
                pend     += 1;
                reminder -= 1;
            }

            if (pend > end)
            {
                pend = end;
            }

            // LOG_TRACE("id = %d, pend = %llX", id, pend);

            if (id == i)
            {
                myStart = pstart;
                myEnd   = pend;
                return;
            }

            pstart = pend + 1;
        }
        else
        {
            pstart = end + 1;

            if (id == i)
            {
                myStart = 0;
                myEnd   = 0;
                return;
            }
        }
    }
} // CrcSolver::calculateMyRange


quint64
CrcSolver::calcHomogeneousCRC(const char*   data,
                              const int     len,
                              const quint64 poly,
                              const int     width,
                              const bool    refin,
                              const bool    refout)
{
    if (  !data
       || !len
       || !poly)
    {
        return 0;
    }

    memset(&model_, 0, sizeof(model_));
    model_.width   = static_cast<unsigned short>(width);
    model_.poly    = poly;
    model_.poly_hi = 0;
    model_.ref     = refin;
    model_.rev     = refout;
    ::process_model(&model_);
    word_t crcval = 0;

    if (len <= 256)
    {
        crcval = ::crc_bitwise(&model_, 0, nullptr, 0);
        crcval = ::crc_bitwise(&model_, crcval, data, static_cast<std::size_t>(len));
    }
    else if (len <= 256 * 8)
    {
        ::crc_table_bytewise(&model_);
        crcval = ::crc_bytewise(&model_, 0, nullptr, 0);
        crcval = ::crc_bytewise(&model_, crcval, data, static_cast<std::size_t>(len));
    }
    else
    {
        ::crc_table_wordwise(&model_);
        crcval = ::crc_wordwise(&model_, 0, nullptr, 0);
        crcval = ::crc_wordwise(&model_, crcval, data, static_cast<std::size_t>(len));
    }

    return crcval;
} // CrcSolver::calcHomogeneousCRC


/*INDENT_DISABLE*/
//"""
//This function generates the CRC table used for the table_driven CRC
//algorithm.  The Python version cannot handle tables of an index width
//other than 8.  See the generated C code for tables with different sizes
//instead.
//"""
//table_length = 1 << self.tbl_idx_width
//tbl = [[0 for i in range(table_length)] for j in range(self.slice_by)]
//for i in range(table_length):
//    reg = i
//    if self.reflect_in:
//        reg = self.reflect(reg, self.tbl_idx_width)
//    reg = reg << (self.width - self.tbl_idx_width + self.crc_shift)
//    for dummy_j in range(self.tbl_idx_width):
//        if reg & (self.msb_mask << self.crc_shift) != 0:
//            reg = (reg << 1) ^ (self.poly << self.crc_shift)
//        else:
//            reg = (reg << 1)
//    if self.reflect_in:
//        reg = self.reflect(reg >> self.crc_shift, self.width) << self.crc_shift
//    tbl[0][i] = (reg >> self.crc_shift) & self.mask

//for j in range(1, self.slice_by):
//    for i in range(table_length):
//        tbl[j][i] = (tbl[j - 1][i] >> 8) ^ tbl[0][tbl[j - 1][i] & 0xff]
//return tbl
/*INDENT_ENABLE*/

void
CrcSolver::generateCrcTable128()
{
    // make CRC lookup table used by table algorithms
    int       width   = model_.width;
    uint128_t msbmask = static_cast<uint128_t>(1) << (width - 1);
    uint128_t crcmask = ((msbmask - 1) << 1) | 0x01;
    uint128_t poly    = utils::compose128(model_.poly_hi, model_.poly);
    uint128_t reg;

    for (int i = 0; i < (1 << tblIdxWidth_); i++)
    {
        reg = static_cast<uint128_t>(i);

        if (model_.ref)
        {
            reg = utils::reflect128(reg, tblIdxWidth_);
        }

        reg = reg << (model_.width - tblIdxWidth_ + crcShift_);

        for (int j = 0; j < tblIdxWidth_; j++)
        {
            if ((reg & (msbmask << crcShift_)) != 0)
            {
                reg = (reg << 1) ^ (poly << crcShift_);
            }
            else
            {
                reg = (reg << 1);
            }
        }

        if (model_.rev)
        {
            reg = utils::reflect128(reg >> crcShift_, width) << crcShift_;
        }

        table128_[i] = (reg >> crcShift_) & crcmask;

#if 0
        quint64 hi, low;
        utils::decompose128(m_table128[i], hi, low);

        if (  (i != 0)
           && (i % 16 == 0))
        {
            fprintf(stderr, "\n");
        }
        fprintf(stderr, "0x%llx ", low);
#endif
    }

#if 0
    fprintf(stderr, "\n");
#endif
} // CrcSolver::generateCrcTable128


void
CrcSolver::generateCrcTable64()
{
    memset(table64_, 0, sizeof(table64_));
    int     width   = model_.width;
    quint64 msbmask = Q_UINT64_C(1) << (width - 1);
    quint64 crcmask = ((msbmask - 1) << 1) | Q_UINT64_C(1);
    quint64 poly    = model_.poly;
    quint64 tblsize = 1 << tblIdxWidth_;

    for (quint64 i = 0; i < tblsize; i++)
    {
        quint64 reg = i;

        if (model_.ref)
        {
            reg = reflect64(reg, tblIdxWidth_);
        }

        reg = (reg << (model_.width - tblIdxWidth_ + crcShift_));

        for (int j = 0; j < tblIdxWidth_; j++)
        {
            if ((reg & (msbmask << crcShift_)) != 0)
            {
                reg = (reg << 1) ^ (poly << crcShift_);
            }
            else
            {
                reg = reg << 1;
            }
        }

        if (model_.ref)
        {
            reg = reflect64(reg >> crcShift_, width) << crcShift_;
        }

        table64_[i] = (reg >> crcShift_) & crcmask;
#if 0
        if (  (i != 0)
           && (i % 16 == 0))
        {
            fprintf(stderr, "\n");
        }
        fprintf(stderr, "0x%llx ", m_table64[i]);
#endif
    }

#if 0
    fprintf(stderr, "\n\n\n");
#endif
} // CrcSolver::generateCrcTable64


/*INDENT_DISABLE*/
//"""
//The Standard table_driven CRC algorithm.
//"""
//# pylint: disable = line-too-long

//# If the input data is a string, convert to bytes.
//if isinstance(in_data, str):
//    in_data = bytearray(in_data, 'utf-8')

//tbl = self.gen_table()

//if not self.reflect_in:
//    reg = self.direct_init << self.crc_shift
//    for octet in in_data:
//        tblidx = ((reg >> (self.width - self.tbl_idx_width + self.crc_shift)) ^ octet) & 0xff
//        reg = ((reg << (self.tbl_idx_width - self.crc_shift)) ^ (tbl[0][tblidx] << self.crc_shift)) & (self.mask << self.crc_shift)
//    reg = reg >> self.crc_shift
//else:
//    reg = self.reflect(self.direct_init, self.width)
//    for octet in in_data:
//        tblidx = (reg ^ octet) & 0xff
//        reg = ((reg >> self.tbl_idx_width) ^ tbl[0][tblidx]) & self.mask
//    reg = self.reflect(reg, self.width) & self.mask

//if self.reflect_out:
//    reg = self.reflect(reg, self.width)
//return reg ^ self.xor_out
/*INDENT_ENABLE*/

quint64
CrcSolver::crcTableDriven64(const QByteArray& data)
{
    quint64 init    = model_.init;
    quint64 xorout  = model_.xorout;
    int     width   = model_.width;
    quint64 msbmask = Q_UINT64_C(1) << (width - 1);
    quint64 crcmask = ((msbmask - 1) << 1) | Q_UINT64_C(1);
    quint64 reg     = 0;

    if (!model_.ref)
    {
        reg = init << crcShift_;

        for (int i = 0; i < data.size(); i++)
        {
            char octet  = data.at(i);
            int  tblidx = ((reg >> (width - tblIdxWidth_ + crcShift_)) ^ octet) & 0xff;
            reg = ((reg << (tblIdxWidth_ - crcShift_)) ^ (table64_[tblidx] << crcShift_)) & (crcmask << crcShift_);
        }

        reg = reg >> crcShift_;
    }
    else
    {
        reg = reflect64(init, width);

        for (int i = 0; i < data.size(); i++)
        {
            char octet  = data.at(i);
            int  tblidx = (reg ^ octet) & 0xFF;
            reg = ((reg >> tblIdxWidth_) ^ table64_[tblidx]) & crcmask;
        }

        reg = reflect64(reg, width) & crcmask;
    }

    if (model_.rev)
    {
        reg = reflect64(reg, width);
    }

    return reg ^ xorout;
} // CrcSolver::crcTableDriven64


uint128_t
CrcSolver::crcTableDriven128(const QByteArray& data)
{
    uint128_t init    = utils::compose128(model_.init_hi, model_.init);
    uint128_t xorout  = utils::compose128(model_.xorout_hi, model_.xorout);
    int       width   = model_.width;
    uint128_t msbmask = static_cast<uint128_t>(1) << (width - 1);
    uint128_t crcmask = ((msbmask - 1) << 1) | 1;
    uint128_t reg;

    if (!model_.ref)
    {
        reg = init << crcShift_;

        for (int i = 0; i < data.size(); i++)
        {
            char octet  = data.at(i);
            int  tblidx = static_cast<int>(((reg >> (width - tblIdxWidth_ + crcShift_)) ^ octet) & 0xFF);
            reg = ((reg << (tblIdxWidth_ - crcShift_)) ^ (table128_[tblidx] << crcShift_)) & (crcmask << crcShift_);
        }

        reg = reg >> crcShift_;
    }
    else
    {
        reg = utils::reflect128(init, width);

        for (int i = 0; i < data.size(); i++)
        {
            char octet  = data.at(i);
            int  tblidx = static_cast<int>((reg ^ octet) & 0xFF);
            reg = ((reg >> tblIdxWidth_) ^ table128_[tblidx]) & crcmask;
        }

        reg = utils::reflect128(reg, width) & crcmask;
    }

    if (model_.rev)
    {
        reg = utils::reflect128(reg, width);
    }

    return reg ^ xorout;
} // CrcSolver::crcTableDriven128


/*INDENT_DISABLE*/
//"""
//reflect a data word, i.e. reverts the bit order.
//"""
//# pylint: disable=no-self-use

//res = data & 0x01
//for dummy_i in range(width - 1):
//    data >>= 1
//    res = (res << 1) | (data & 0x01)
//return res
/*INDENT_ENABLE*/


quint64
CrcSolver::reflect64(quint64 data, const int width)
{
    quint64 res = data & Q_UINT64_C(1);

    for (int i = 0; i < width - 1; i++)
    {
        data >>= 1;
        res    = (res << 1) | (data & Q_UINT64_C(1));
    }

    return res;
}


quint64
CrcSolver::calculateTnI64(qint64 len)
{
    if (model_.width > 64)
    {
        LOG_ERROR("width %d is not supported, out of range", model_.width);
        return 0;
    }

    quint64 tni_val = model_.init;
    quint64 msbmask = Q_UINT64_C(1) << (model_.width - 1);
    quint64 crcmask = ((msbmask - 1) << 1) | 1;


    if (model_.ref)
    {
        tni_val = reflect64(tni_val, model_.width);
    }

    if (!model_.ref)
    {
        while (len--)
        {
            tni_val  = (tni_val << 8) ^ table64_[((tni_val >> (model_.width - 8)) & 0xff)];
            tni_val &= crcmask;
        }
    }
    else
    {
        while (len--)
        {
            tni_val  = (tni_val >> 8) ^ table64_[(tni_val & 0xff)];
            tni_val &= crcmask;
        }
    }

    return tni_val;
} // CrcSolver::calculateTnI64


void
CrcSolver::calculateTnMatrix64(qint64 data_len)
{
    for (int k = 0; k < model_.width; k++)
    {
        quint64 reg = (Q_UINT64_C(1) << k);

        for (int j = 0; j < data_len; j++)
        {
            char octet = 0;

            if (model_.ref)
            {
                octet = reflect64(octet, 8);
            }

            for (int i = 0; i < 8; i++)
            {
                quint64 topbit = reg & msbmask64_;

                if (octet & (0x80 >> i))
                {
                    topbit ^= msbmask64_;
                }

                reg <<= 1;

                if (topbit)
                {
                    reg ^= model_.poly;
                }
            }

            reg &= crcmask64_;
        }

        int rows = model_.width;
        int cols = model_.width + 1;
        fillMatrixCol(matrixTn64_, rows, cols, k, reg);
    }
} // CrcSolver::calculateTnMatrix64


void
CrcSolver::fillMatrixCol(QVector<quint64>& mat, int rows, int cols, int col, quint64 val)
{
    for (int row = 0; row < rows; row++)
    {
        int pos = row * cols + col;
        Q_ASSERT_X((pos < mat.size()), __func__, "out of range");
        mat[pos] = QUINT64_BIT_VAL(val, (rows - 1 - row));
    }
}


void
CrcSolver::xorRows(QVector<quint64>& mat, int rows, int cols, int from, int to)
{
    UNUSED_VAR(rows);

    for (int k = 0; k < cols; k++)
    {
        auto src = from * cols + k;
        auto dst = to * cols + k;
        Q_ASSERT_X((  src >= 0
                   && src < mat.size()),
                   __func__,
                   "out of range");
        Q_ASSERT_X((  dst >= 0
                   && dst < mat.size()),
                   __func__,
                   "out of range");
        mat[dst] ^= mat[src];
    }
}


quint64
CrcSolver::array2Hex(QVector<quint64>& a, int length)
{
    UNUSED_VAR(length);
    quint64 result = 0;

    for (int i = 0; i < a.size(); i++)
    {
        if (a[i])
        {
            result |= Q_UINT64_C(1) << i;
            result &= crcmask64_;
        }
    }

    return result;
}


void
CrcSolver::swapRows(QVector<quint64>& mat, int rows, int cols, int i, int j)
{
    UNUSED_VAR(rows);

    for (int k = 0; k < cols; k++)
    {
        auto src = i * cols + k;
        auto dst = j * cols + k;
        Q_ASSERT_X((  src >= 0
                   && src < mat.size()),
                   __func__,
                   "out of range");
        Q_ASSERT_X((  dst >= 0
                   && dst < mat.size()),
                   __func__,
                   "out of range");
        mat.swapItemsAt(src, dst);
    }
}


void
CrcSolver::forwardElimination(QVector<quint64>& mat, int rows, int cols)
{
    int cur_row = 0;

    for (int row = 0; row < rows; row++)
    {
        for (cur_row = row; cur_row < rows; cur_row++)
        {
            if (mat[cur_row * cols + row] == 1)
            {
                if (cur_row != row)
                {
                    swapRows(mat, rows, cols, row, cur_row);
                }

                break;
            }
        }

        if (cur_row == rows)
        {
            freeVariable_.setBit(row);
            continue;
        }

        for (int i = row + 1; i < rows; i++)
        {
            if (mat[i * cols + row] == 1)
            {
                xorRows(mat, rows, cols, row, i);
            }
        }
    }
} // CrcSolver::forwardElimination


void
CrcSolver::backSubstitution(QVector<quint64>& mat, int rows, int cols)
{
    QVector<quint64> x(rows, 0);

    /*
     * Start calculating from last equation up to the
     * first
     */

    for (int i = rows - 1; i >= 0; i--)
    {
        /* start with the RHS of the equation */
        x[i] = mat[i * cols + rows];

        /*
         * Initialize j to i+1 since matrix is upper
         * triangular
         */
        for (int j = i + 1; j < rows; j++)
        {
            /*
             * subtract all the lhs values
             * except the coefficient of the variable
             * whose value is being calculated
             */
            x[i] ^= (mat[i * cols + j] * x[j]);
        }
    }

    quint64 result = array2Hex(x, rows);

    result &= crcmask64_;
    initVals_.insert(result);
} // CRC::backSub


void
CrcSolver::gaussianElimination(QVector<quint64>& mat, int rows, int cols) /* reduction into r.e.f. */
{
    forwardElimination(mat, rows, cols);

    for (int i = 0; i < rows; i++)
    {
        if (freeVariable_.testBit(i))
        {
            mat[i * cols + i] = 1;
        }
    }

    int totalsolutions = (1 << freeVariable_.count(true));

    for (int index = 0; index < totalsolutions; index++)
    {
        int bitseq = 0;
        QVector<quint64> t(rows * cols, 0);

        for (int row = 0; row < freeVariable_.size(); row++ /*auto const& value:free_rows*/)
        {
            if (freeVariable_.at(row))
            {
                t[row * cols + (cols - 1)] ^= QUINT64_BIT_VAL(index, (freeVariable_.count(true) - bitseq - 1));
                bitseq++;
            }
        }

        backSubstitution(t, rows, cols);
    }

    LOG_INFO("There are total %d unique init values found\n", initVals_.size());

    for (auto const& value: initVals_)
    {
        LOG_INFO("!!!! Finally found 0x%08llX :)\n", value);
    }
} // CRC::gaussianElimination
