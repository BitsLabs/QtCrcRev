/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it under
 * the  terms  of the GNU General Public License as published by the Free Software
 * Foundation,  either  version  3  of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
 * A PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#include <QCoreApplication>
#include "crcsolver.h"
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include "crcgen.h"
#include "crcdbl.h"
#include "crc_utils.h"
#include "constants.h"
#include "logger.h"
CrcSolver::CrcSolver()
  : m_state(SolverState::kSOLVER_STATE_READY)
{
  m_table_byte128.resize(256);
  m_table_word128.resize(16 * 256);

  m_tblIdxWidth = 8;
  m_sliceBy     = 1;
  m_table128.resize(1 << m_tblIdxWidth);
  memset(m_table64, 0, sizeof(m_table64));
}


CrcSolver::~CrcSolver()
{
}


void
CrcSolver::setupCrcModel(const CrcParams &param)
{
  m_modelName       = param.name;
  m_model.name      = const_cast<char *>(m_modelName.toStdString().c_str());
  m_model.width     = param.width;
  m_model.poly      = param.poly;
  m_model.poly_hi   = param.poly_h;
  m_model.init      = param.init;
  m_model.init_hi   = param.init_h;
  m_model.ref       = param.refin;
  m_model.rev       = param.refout;
  m_model.xorout    = param.xorout;
  m_model.xorout_hi = param.xorout_h;
  m_model.check     = param.check;
  m_model.check_hi  = param.check_h;
  m_model.res       = 0;
  m_model.res_hi    = 0;

  m_crcShift = param.width < 8 ? 8 - param.width : 0;

  if (param.width <= 64)
  {
    generateCrcTable64();
}
  else if (param.width <= 128)
  {
    generateCrcTable128();
  }
}


bool
CrcSolver::getId() const
{
  return m_myId;
}


void
CrcSolver::setId(int id)
{
  m_myId = id;
}


SolverState
CrcSolver::getState() const
{
  return m_state;
}


void
CrcSolver::setState(const SolverState &state)
{
  m_state = state;
}


quint64 *
CrcSolver::getLookupTable() const
{
  return nullptr; // reinterpret_cast<quint64 *>(&(m_model.table_byte));
}


void
CrcSolver::on_startCrcCalculation(const QString     &filename,
                                  const DataType    fileType,
                                  const QByteArray  &bytes,
                                  const std::size_t flag)
{
  boost::multiprecision::uint128_t res = 0;
  std::size_t processed = 0;

  if (flag & constants::kFlagInputFromFile)
  {
    res = calculator(filename, fileType, processed);
  }
  else
  {
    res = calculator(bytes, processed);
  }

  emit crcCalculationDone(res, processed, 0);
}


void
CrcSolver::on_startCrcPolySearch(const QByteArray &data1,
                                 const QByteArray &data2,
                                 const int        width,
                                 const quint64    polystart,
                                 const quint64    polyend,
                                 const bool       refin,
                                 const bool       refout,
                                 const int        tag)
{
  int id          = tag & 0xFF;
  int total       = tag >> 8;
  int interrupted = false;

  if (m_myId == id)
  {
    // m_stopCrcSearchPoly = false;

    m_state = SolverState::kSOLVER_STATE_WORKING;
    quint64 mys = 0;
    quint64 mye = 0;
    calculateMyRange(polystart, polyend, id, total, mys, mye);

#if 0
    LOG_TRACE(
      "received signal to start search for poly on thread %p, id = %d, total = %d,tag = %x, start = %llX,end = %llX",
      static_cast<void *>(QThread::currentThreadId()),
      id,
      total,
      tag,
      mys,
      mye);
#endif

    if (data1.size() != data2.size())
    {
      LOG_ERROR("data1.size %d is not the same as data2.size %d", data1.size(), data2.size());
      emit crcFinderSearchCompleted(tag);
      m_state = SolverState::kSOLVER_STATE_READY;
      return;
    }

    if (  !mys
       || !mye)
    {
      emit crcFinderSearchCompleted(tag);
      m_state = SolverState::kSOLVER_STATE_READY;

      return;
    }

    quint64       crc1        = utils::extractCrcValue(const_cast<char *>(data1.data()), data1.size(), width);
    quint64       crc2        = utils::extractCrcValue(const_cast<char *>(data2.data()), data2.size(), width);
    int           crcbytes    = (width + 7) / 8;
    int           len         = data1.size() - crcbytes;
    quint64       total       = mye - mys;
    double        curprogress = 0.0;
    quint64       elapsedms   = 0;
    quint64       durationms  = 0;
    QString       elapsedtimestr;
    QString       totaltimestr;
    QString       remaintimestr;
    QElapsedTimer elapsedtimer;
    QElapsedTimer refreshtimer;

    elapsedtimer.start();
    refreshtimer.start();

    emit    updateStatusBarMessage(tr("Searching for polynominals ..."), 0);
    QString wipopname = QString(tr("Searching for polynominals ..."));

    /*INDENT_DISABLE*/
    QString wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                             .arg(refin ? "True" : "False")
                             .arg(refout ? "True" : "False");
    /*INDENT_ENABLE*/

    if (m_myId == 0)
    {
      emit updateWipGuiInfo(wipopname,
                            wipextrainfo,
                            0.0,
                            "00:00:01",
                            "00:00:01",
                            "00:00:01",
                            SolverState::kSOLVER_STATE_WORKING);
    }

    // check predefined algorithms first
    int predefinednum = sizeof(constants::kPredefinedCrcAlgorithms) / sizeof(CrcParams);

    for (int j = 0; j < predefinednum; j++)
    {
      QCoreApplication::processEvents();
      CrcParams param = constants::kPredefinedCrcAlgorithms[j];

      if (  (param.width == width)
         && (m_myId == 0))
      {
        emit        updateStatusBarMessage(QString(tr("Checking predefined algorithm: %1").arg(param.name)), 0);
        std::size_t processed;

        // need reset the model everything before a new crc calculation.
        // the model information will be changed during the calculation process
        setupCrcModel(param);
        QByteArray indata1 = QByteArray(data1.constData(), len);
        boost::multiprecision::uint128_t crcval1 = calculator(indata1, processed);
        quint64    crc1hi, crc1lo;
        utils::decompose128(crcval1, crc1hi, crc1lo);

        setupCrcModel(param);
        QByteArray indata2 = QByteArray(data2.constData(), len);
        boost::multiprecision::uint128_t crcval2 = calculator(indata2, processed);
        quint64    crc2hi, crc2lo;
        utils::decompose128(crcval2, crc2hi, crc2lo);

        if (  (crc1lo == crc1)
           && (crc2lo == crc2))
        {
          emit crcFinderSearchPolyNewPoly(param);
        }
      }

      // update the WorkInProgress Dialog GUI information now
      QString wippredefinedinfo(tr("Checking prefined algorithm: %1 ...").arg(param.name));

      curprogress = ((j + 1) * 1.0f) / (predefinednum * 1.0f);

      if (  (refreshtimer.elapsed() >= 1000)
         && (m_myId == 0))
      {
        elapsedms      = elapsedtimer.elapsed();
        durationms     = elapsedms / curprogress;
        elapsedtimestr = utils::secondsToDhms(elapsedms / 1000);
        totaltimestr   = utils::secondsToDhms(durationms / 1000);
        remaintimestr  = utils::secondsToDhms((durationms - elapsedms) / 1000);
        /*INDENT_DISABLE*/
        QString statusmsg = QString("Searching for prefined polynominal, %1% completed")
                              .arg(curprogress * 100, 6, 'f', 2, ' ');
        /*INDENT_ENABLE*/
        emit updateStatusBarMessage(statusmsg, 0);
        emit updateWipGuiInfo(wipopname,
                              wippredefinedinfo,
                              curprogress *100,
                              elapsedtimestr,
                              remaintimestr,
                              totaltimestr,
                              SolverState::kSOLVER_STATE_WORKING);
        refreshtimer.restart();
      }

      while (m_state == SolverState::kSOLVER_STATE_PAUSED)
      {
        QThread::currentThread()->msleep(500);
        QCoreApplication::processEvents();

        // this allow us to stop the process during pause state
        if (QThread::currentThread()->isInterruptionRequested())
        {
          // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
          interrupted = true;
          m_state     = SolverState::kSOLVER_STATE_READY;
          break;
        }

        if (m_myId == 0)
        {
          wipextrainfo = QString("The search process is paused");
          emit updateWipGuiInfo(wipopname,
                                wipextrainfo,
                                curprogress *100,
                                elapsedtimestr,
                                remaintimestr,
                                totaltimestr,
                                SolverState::kSOLVER_STATE_PAUSED);
          emit updateStatusBarMessage(tr("The search process is paused"), 0);
        }
      }

      // to handle the interrupt request received during pause state
      if (  (interrupted == true)
         || (m_state != SolverState::kSOLVER_STATE_WORKING))
      {
        break;
      }

      // this is to handle the stop request during regular search process
      if (QThread::currentThread()->isInterruptionRequested())
      {
        interrupted = true;
        // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
        m_state = SolverState::kSOLVER_STATE_READY;
        break;
      }
    }

    for (quint64 poly = mys; poly <= mye; poly++)
    {
      // if stop request received during checking predefined algorithms,no need to continue
      if (  interrupted
         || (m_state != SolverState::kSOLVER_STATE_WORKING))
      {
        break;
      }

      QCoreApplication::processEvents();

      if (poly & 0x01)
      {
        quint64 tmpcrc1 = homogeneousCrc(data1.constData(), len, poly, width, refin, refout);
        quint64 tmpcrc2 = homogeneousCrc(data2.constData(), len, poly, width, refin, refout);


        if (((tmpcrc1 ^ tmpcrc2)) == ((crc1 ^ crc2)))
        {
          LOG_INFO("find poly candidate as 0x%llX", poly);
          CrcParams param;
          param.width    = width;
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
          param.name     =
            QString("CRC-%1-%2").arg(width, 2, 10, QChar('0')).arg(poly, (width + 3) / 4, 16, QChar('0')).toUpper();
          emit crcFinderSearchPolyNewPoly(param);
        }
      }


      quint64 calculated = poly - mys;
      curprogress = (calculated * 1.0f) / (total * 1.0f);

      if (  (refreshtimer.elapsed() >= 1000)
         && (m_myId == 0))
      {
        elapsedms      = elapsedtimer.elapsed();
        durationms     = elapsedms / curprogress;
        elapsedtimestr = utils::secondsToDhms(elapsedms / 1000);
        totaltimestr   = utils::secondsToDhms(durationms / 1000);
        remaintimestr  = utils::secondsToDhms((durationms - elapsedms) / 1000);
        /*INDENT_DISABLE*/
        QString statusmsg = QString("Searching polynominal from 0x%1 to 0x%2, %3% completed")
                              .arg(polystart,0,16)
                              .arg(polyend,0,16)
                              .arg(curprogress*100,0,'f',2);

        wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                        .arg(refin ? "True" : "False")
                        .arg(refout ? "True" : "False");
        /*INDENT_ENABLE*/
        emit updateStatusBarMessage(statusmsg, 0);
        emit updateWipGuiInfo(wipopname,
                              wipextrainfo,
                              curprogress *100,
                              elapsedtimestr,
                              remaintimestr,
                              totaltimestr,
                              SolverState::kSOLVER_STATE_WORKING);
        refreshtimer.restart();
      }

      while (m_state == SolverState::kSOLVER_STATE_PAUSED)
      {
        QThread::currentThread()->msleep(500);
        QCoreApplication::processEvents();

        // this is to handle the stop request during the pause state
        if (QThread::currentThread()->isInterruptionRequested())
        {
          interrupted = true;
          // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
          m_state = SolverState::kSOLVER_STATE_READY;
          break;
        }

        if (m_myId == 0)
        {
          wipextrainfo = QString("The search process is paused now");
          emit updateWipGuiInfo(wipopname,
                                wipextrainfo,
                                curprogress *100,
                                elapsedtimestr,
                                remaintimestr,
                                totaltimestr,
                                SolverState::kSOLVER_STATE_PAUSED);
          emit updateStatusBarMessage(tr("The search process is paused"), 0);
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
        // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
        interrupted = true;
        m_state     = SolverState::kSOLVER_STATE_READY;
        break;
      }
    }

    if (m_myId == 0)
    {
      emit updateStatusBarMessage(tr("Search for polynominal completed"), 0);
      emit updateWipGuiInfo(wipopname,
                            wipextrainfo,
                            1.0 * 100,
                            totaltimestr,
                            "00:00:00",
                            totaltimestr,
                            SolverState::kSOLVER_STATE_READY);
    }

    emit crcFinderSearchCompleted(tag);
    // LOG_INFO("emit crcSearchPolyDone(%x)", tag);
    m_state = SolverState::kSOLVER_STATE_READY;
  }
}


void
CrcSolver::on_startCrcParamsSearch(const QByteArray &data1,
                                   const QByteArray &data2,
                                   const QByteArray &data3,
                                   const int        width,
                                   const quint64    polystart,
                                   const quint64    polyend,
                                   const quint64    init,
                                   const quint64    xorout,
                                   const bool       refin,
                                   const bool       refout,
                                   const int        tag)
{
  int id          = tag & 0xFF;
  int total       = tag >> 8;
  int interrupted = false;

  if (m_myId == id)
  {
    // m_stopCrcSearchPoly = false;

    m_state = SolverState::kSOLVER_STATE_WORKING;
    quint64 mys = 0;
    quint64 mye = 0;
    calculateMyRange(polystart, polyend, id, total, mys, mye);

#if 0
    LOG_TRACE(
      "received signal to start search for params on thread %p, id = %d, total = %d,tag = %x, start = %llX,end = %llX",
      static_cast<void *>(QThread::currentThreadId()),
      id,
      total,
      tag,
      mys,
      mye);
#endif

    if (data1.size() != data2.size())
    {
      LOG_ERROR("data1.size %d is not the same as data2.size %d", data1.size(), data2.size());
      emit crcFinderSearchCompleted(tag);
      m_state = SolverState::kSOLVER_STATE_READY;
      return;
    }

    if (  !mys
       || !mye)
    {
      emit crcFinderSearchCompleted(tag);
      m_state = SolverState::kSOLVER_STATE_READY;

      return;
    }

    quint64       crc1        = utils::extractCrcValue(const_cast<char *>(data1.data()), data1.size(), width);
    quint64       crc2        = utils::extractCrcValue(const_cast<char *>(data2.data()), data2.size(), width);
    quint64       crc3        = utils::extractCrcValue(const_cast<char *>(data3.data()), data3.size(), width);
    int           crcbytes    = (width + 7) / 8;
    int           len         = data1.size() - crcbytes;
    int           len3        = data3.size() - crcbytes;
    quint64       total       = mye - mys;
    double        curprogress = 0.0;
    quint64       elapsedms   = 0;
    quint64       durationms  = 0;
    QString       elapsedtimestr;
    QString       totaltimestr;
    QString       remaintimestr;
    QElapsedTimer elapsedtimer;
    QElapsedTimer refreshtimer;

    elapsedtimer.start();
    refreshtimer.start();

    emit    updateStatusBarMessage(tr("Searching for CRC models ..."), 0);
    QString wipopname = QString(tr("Searching for CRC models ..."));

    /*INDENT_DISABLE*/
    QString wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                             .arg(refin ? "True" : "False")
                             .arg(refout ? "True" : "False");
    /*INDENT_ENABLE*/

    if (m_myId == 0)
    {
      emit updateWipGuiInfo(wipopname,
                            wipextrainfo,
                            0.0,
                            "00:00:01",
                            "00:00:01",
                            "00:00:01",
                            SolverState::kSOLVER_STATE_WORKING);
    }

    // check predefined algorithms first
    int predefinednum = sizeof(constants::kPredefinedCrcAlgorithms) / sizeof(CrcParams);

    for (int j = 0; j < predefinednum; j++)
    {
      QCoreApplication::processEvents();
      CrcParams param = constants::kPredefinedCrcAlgorithms[j];

      if (  (param.width == width)
         && (m_myId == 0))
      {
        emit        updateStatusBarMessage(QString(tr("Checking predefined algorithm: %1").arg(param.name)), 0);
        std::size_t processed;

        // need reset the model everything before a new crc calculation.
        // the model information will be changed during the calculation process
        setupCrcModel(param);
        QByteArray indata1 = QByteArray(data1.constData(), len);
        boost::multiprecision::uint128_t crcval1 = calculator(indata1, processed);
        quint64    crc1hi, crc1lo;
        utils::decompose128(crcval1, crc1hi, crc1lo);

        setupCrcModel(param);
        QByteArray indata2 = QByteArray(data2.constData(), len);
        boost::multiprecision::uint128_t crcval2 = calculator(indata2, processed);
        quint64    crc2hi, crc2lo;
        utils::decompose128(crcval2, crc2hi, crc2lo);


        setupCrcModel(param);
        QByteArray indata3 = QByteArray(data3.constData(), len3);
        boost::multiprecision::uint128_t crcval3 = calculator(indata3, processed);
        quint64    crc3hi, crc3lo;
        utils::decompose128(crcval3, crc3hi, crc3lo);

        if (  (crc1lo == crc1)
           && (crc2lo == crc2)
           && (crc3lo == crc3))
        {
          emit crcFinderSearchParamsNewParam(param);
        }
      }

      // update the WorkInProgress Dialog GUI information now
      QString wippredefinedinfo(tr("Checking prefined algorithm: %1 ...").arg(param.name));

      curprogress = ((j + 1) * 1.0f) / (predefinednum * 1.0f);

      if (  (refreshtimer.elapsed() >= 1000)
         && (m_myId == 0))
      {
        elapsedms      = elapsedtimer.elapsed();
        durationms     = elapsedms / curprogress;
        elapsedtimestr = utils::secondsToDhms(elapsedms / 1000);
        totaltimestr   = utils::secondsToDhms(durationms / 1000);
        remaintimestr  = utils::secondsToDhms((durationms - elapsedms) / 1000);
        /*INDENT_DISABLE*/
        QString statusmsg = QString("Searching for prefined polynominal, %1% completed")
                              .arg(curprogress * 100, 6, 'f', 2, ' ');
        /*INDENT_ENABLE*/
        emit updateStatusBarMessage(statusmsg, 0);
        emit updateWipGuiInfo(wipopname,
                              wippredefinedinfo,
                              curprogress *100,
                              elapsedtimestr,
                              remaintimestr,
                              totaltimestr,
                              SolverState::kSOLVER_STATE_WORKING);
        refreshtimer.restart();
      }

      while (m_state == SolverState::kSOLVER_STATE_PAUSED)
      {
        QThread::currentThread()->msleep(500);
        QCoreApplication::processEvents();

        // this allow us to stop the process during pause state
        if (QThread::currentThread()->isInterruptionRequested())
        {
          // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
          interrupted = true;
          m_state     = SolverState::kSOLVER_STATE_READY;
          break;
        }

        if (m_myId == 0)
        {
          wipextrainfo = QString("The search process is paused");
          emit updateWipGuiInfo(wipopname,
                                wipextrainfo,
                                curprogress *100,
                                elapsedtimestr,
                                remaintimestr,
                                totaltimestr,
                                SolverState::kSOLVER_STATE_PAUSED);
          emit updateStatusBarMessage(tr("The search process is paused"), 0);
        }
      }

      // to handle the interrupt request received during pause state
      if (  (interrupted == true)
         || (m_state != SolverState::kSOLVER_STATE_WORKING))
      {
        break;
      }

      // this is to handle the stop request during regular search process
      if (QThread::currentThread()->isInterruptionRequested())
      {
        interrupted = true;
        // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
        m_state = SolverState::kSOLVER_STATE_READY;
        break;
      }
    }

    for (quint64 poly = mys; poly <= mye; poly++)
    {
      // if stop request received during checking predefined algorithms,no need to continue
      if (  interrupted
         || (m_state != SolverState::kSOLVER_STATE_WORKING))
      {
        break;
      }

      QCoreApplication::processEvents();

      if (poly & 0x01)
      {
        quint64 tmpcrc1 = homogeneousCrc(data1.constData(), len, poly, width, refin, refout);
        quint64 tmpcrc2 = homogeneousCrc(data2.constData(), len, poly, width, refin, refout);


        if (((tmpcrc1 ^ tmpcrc2)) == ((crc1 ^ crc2)))
        {
          LOG_INFO("find poly candidate as 0x%llX", poly);
          CrcParams param;
          param.width    = width;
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
          param.name     =
            QString("CRC-%1-%2").arg(width, 2, 10, QChar('0')).arg(poly, (width + 3) / 4, 16, QChar('0')).toUpper();

          // caculate the init and xor


          // verify the params with all three data


          // emit crcFinderSearchPolyNewPoly(param);
        }
      }


      quint64 calculated = poly - mys;
      curprogress = (calculated * 1.0f) / (total * 1.0f);

      if (  (refreshtimer.elapsed() >= 1000)
         && (m_myId == 0))
      {
        elapsedms      = elapsedtimer.elapsed();
        durationms     = elapsedms / curprogress;
        elapsedtimestr = utils::secondsToDhms(elapsedms / 1000);
        totaltimestr   = utils::secondsToDhms(durationms / 1000);
        remaintimestr  = utils::secondsToDhms((durationms - elapsedms) / 1000);
        /*INDENT_DISABLE*/
        QString statusmsg = QString("Searching polynominal from 0x%1 to 0x%2, %3% completed")
                              .arg(polystart,0,16)
                              .arg(polyend,0,16)
                              .arg(curprogress*100,0,'f',2);

        wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                        .arg(refin ? "True" : "False")
                        .arg(refout ? "True" : "False");
        /*INDENT_ENABLE*/
        emit updateStatusBarMessage(statusmsg, 0);
        emit updateWipGuiInfo(wipopname,
                              wipextrainfo,
                              curprogress *100,
                              elapsedtimestr,
                              remaintimestr,
                              totaltimestr,
                              SolverState::kSOLVER_STATE_WORKING);
        refreshtimer.restart();
      }

      while (m_state == SolverState::kSOLVER_STATE_PAUSED)
      {
        QThread::currentThread()->msleep(500);
        QCoreApplication::processEvents();

        // this is to handle the stop request during the pause state
        if (QThread::currentThread()->isInterruptionRequested())
        {
          interrupted = true;
          // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
          m_state = SolverState::kSOLVER_STATE_READY;
          break;
        }

        if (m_myId == 0)
        {
          wipextrainfo = QString("The search process is paused now");
          emit updateWipGuiInfo(wipopname,
                                wipextrainfo,
                                curprogress *100,
                                elapsedtimestr,
                                remaintimestr,
                                totaltimestr,
                                SolverState::kSOLVER_STATE_PAUSED);
          emit updateStatusBarMessage(tr("The search process is paused"), 0);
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
        // LOG_INFO("tag %x isInterruptionRequested when state = %d", tag, m_state);
        interrupted = true;
        m_state     = SolverState::kSOLVER_STATE_READY;
        break;
      }
    }

    if (m_myId == 0)
    {
      emit updateStatusBarMessage(tr("Search for polynominal completed"), 0);
      emit updateWipGuiInfo(wipopname,
                            wipextrainfo,
                            1.0 * 100,
                            totaltimestr,
                            "00:00:00",
                            totaltimestr,
                            SolverState::kSOLVER_STATE_READY);
    }

    emit crcFinderSearchCompleted(tag);
    // LOG_INFO("emit crcSearchPolyDone(%x)", tag);
    m_state = SolverState::kSOLVER_STATE_READY;
  }
}


void
CrcSolver::on_pauseCrcSearch(bool paused)
{
  if (paused)
  {
    m_state = SolverState::kSOLVER_STATE_PAUSED;
  }
  else
  {
    m_state = SolverState::kSOLVER_STATE_WORKING;
  }

  // LOG_INFO("%s:   m_pauseSearch = %d", __FUNCTION__, paused);
}


const quint8 *
CrcSolver::removeBOM(const quint8 *data, qint32 &size)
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


boost::multiprecision::uint128_t
CrcSolver::processAsciiFile128(const QString &filename, const std::size_t flag)
{
  QFile inputfile(filename);
  boost::multiprecision::uint128_t crc128 = utils::compose128(m_model.init_hi, m_model.init);

  if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
  {
    qint64 totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailed(filename, tr("File is empty or cannot be read"), "");
      return m_model.init;
    }

    quint64     readbytes = 0;
    // request for heap memory
    int         buffermax  = totalsize < constants::kMaxMemorySize ? totalsize : constants::kMaxMemorySize;
    int         buffermin  = buffermax < constants::kMinMemorySize ? buffermax : constants::kMinMemorySize;
    std::size_t buffersize = buffermax;
    char        *buffer    = static_cast<char *>(utils::requestMemory(buffermax, buffermin, buffersize));

    if (buffer == nullptr)
    {
      emit memoryAllocationFailed(buffermin);
      return m_model.init;
    }

    int    preprogress  = 0;
    int    currprogress = 0;
    word_t crchi;
    word_t crclo;
    ::process_model(&m_model);

    ::crc_bitwise_dbl(&m_model, &crchi, &crclo, NULL, 0);

    while (readbytes < totalsize)
    {
      ::memset(buffer, 0, buffersize);
      int reads = inputfile.read(buffer, buffersize);
      readbytes += reads;

      if (reads == 0)
      {
        QString extra =
          QString(tr("Expect to read %1 bytes, but can only read %1 bytes")).arg(totalsize).arg(readbytes);
        emit    openFileReadFailed(filename, inputfile.errorString(), extra);
        inputfile.close();
        return crc128;
      }

      const unsigned char *data = reinterpret_cast<const unsigned char *>(buffer);
      ::crc_bitwise_dbl(&m_model, &crchi, &crclo, data, reads);
      crc128       = utils::compose128(crchi, crclo);
      currprogress = int((readbytes * 100.0) / totalsize);

      if (currprogress - preprogress > 1)
      {
        emit progressBarUpdated(currprogress);
        preprogress = currprogress;
      }
    }

    inputfile.close();
    delete buffer;
    buffer = nullptr;
    return crc128;
  }
  else
  {
    emit openFileReadFailed(filename, inputfile.errorString(), "");
    return m_model.init;
  }
}


quint64
CrcSolver::processAsciiFile64(const QString &filename, const std::size_t flag)
{
  QFile   inputfile(filename);
  // int buffsize = 1024 * 1024;
  int     buffsize = 1024 * 1024;
  quint64 crc64    = 0;

  if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
  {
    qint64 totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailed(filename, tr("File is empty or cannot be read"), "");
      inputfile.close();
      return m_model.init;
    }

    ::process_model(&m_model);

    if (totalsize <= 256)
    {
      crc64 = ::crc_bitwise(&m_model, 0, NULL, 0);
      QByteArray ba = inputfile.readAll();
      crc64 = ::crc_bitwise(&m_model, crc64, ba.constData(), ba.size());
    }
    else if (totalsize <= 256 * 8)
    {
      ::crc_table_bytewise(&m_model);
      crc64 = ::crc_bytewise(&m_model, 0, NULL, 0);
      QByteArray ba = inputfile.readAll();
      crc64 = ::crc_bytewise(&m_model, crc64, ba.constData(), ba.size());
    }
    else // large file
    {
      quint64     readbytes = 0;
      // request for heap memory
      int         buffermax  = totalsize < constants::kMaxMemorySize ? totalsize : constants::kMaxMemorySize;
      int         buffermin  = buffermax < constants::kMinMemorySize ? buffermax : constants::kMinMemorySize;
      std::size_t buffersize = buffermax;
      char        *buffer    = static_cast<char *>(utils::requestMemory(buffermax, buffermin, buffersize));

      if (buffer == nullptr)
      {
        emit memoryAllocationFailed(buffermin);
        return m_model.init;
      }

      int preprogress  = 0;
      int currprogress = 0;

      ::crc_table_wordwise(&m_model);
      crc64 = ::crc_wordwise(&m_model, 0, NULL, 0);

      while (readbytes < totalsize)
      {
        memset(buffer, 0, buffersize);
        int reads = inputfile.read(buffer, buffsize);
        readbytes += reads;

        if (reads == 0)
        {
          QString extra = QString(tr("Trying to read %1 bytes, but can only read %2 bytes")).arg(totalsize).arg(
            readbytes);
          emit    openFileReadFailed(filename, inputfile.errorString(), extra);
          return m_model.init;
        }

        crc64        = ::crc_wordwise(&m_model, crc64, buffer, buffersize);
        currprogress = int((readbytes * 100.0) / totalsize);

        if (currprogress - preprogress > 1)
        {
          emit progressBarUpdated(currprogress);
          preprogress = currprogress;
        }
      }

      delete buffer;
      buffer = nullptr;
    }

    inputfile.close();
  }
  else
  {
    emit openFileReadFailed(filename, inputfile.errorString(), "");
    crc64 = m_model.init;
  }

  return crc64;
}


boost::multiprecision::uint128_t
CrcSolver::processAsciiFile(const QString &filename, const std::size_t flag)
{
  LOG_TRACE("processAsciiFile: %s, flag: 0x%lX", filename.toStdString().c_str(), flag);

  if (m_model.width <= 64)
  {
    quint64 crc64 = processAsciiFile64(filename, flag);
    return utils::compose128(0, crc64);
  }
  else if (m_model.width <= 128)
  {
    return processAsciiFile128(filename, flag);
  }
  else
  {
    return utils::compose128(m_model.init_hi, m_model.init);
  }
}


boost::multiprecision::uint128_t
CrcSolver::processHexFile128(const QString &filename)
{
  QFile inputfile(filename);

  if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
  {
    qint64 totalSize = inputfile.size();

    if (totalSize == 0)
    {
      emit openFileReadFailed(filename, tr("File is empty or cannot be read"), "");
      return m_model.init;
    }

    // int buffsize = 1024 * 1024;
    int    buffsize = 1024 * 1024;
    word_t crc64    = 0;
    word_t crc64_h  = 0;
    boost::multiprecision::uint128_t crc128;
    ::process_model(&m_model);

    if (totalSize <= 256)
    {
      ::crc_bitwise_dbl(&m_model, &crc64_h, &crc64, NULL, 0);
      // read all the data one shot
      QByteArray ba = inputfile.readAll();
      ::crc_bitwise_dbl(&m_model, &crc64_h, &crc64, reinterpret_cast<unsigned const char *>(ba.data()), ba.size());
      return utils::compose128(crc64_h, crc64);
    }
    else if (totalSize <= 256 * 8)
    {
      crc_table_bytewise128(&m_model);
      crc128 = crc_bytewise128(&m_model, 0, NULL, 0);
      QByteArray ba = inputfile.readAll();
      crc128 = crc_bytewise128(&m_model, crc128, ba.data(), ba.size());
      return crc64;
    }
    else
    {
      quint64 readbytes = 0;
      crc_table_wordwise128(&m_model);
      crc128 = crc_wordwise128(&m_model, 0, NULL, 0);

      while (readbytes < totalSize)
      {
        QByteArray ba = inputfile.read(buffsize);
        readbytes += ba.size();
        crc128     = crc_wordwise128(&m_model, crc128, ba.data(), ba.size());
        int  progress = int((readbytes * 100.0) / totalSize);
        emit progressBarUpdated(progress);
      }

      return crc128;
    }
  }
  else
  {
    emit openFileReadFailed(filename, inputfile.errorString(), "");
    return m_model.init;
  }
}


quint64
CrcSolver::processHexFile64(const QString &filename)
{
  QFile inputfile(filename);

  if (inputfile.open(QIODevice::ReadOnly))
  {
    qint64 totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailed(filename, tr("File is empty or cannot read"), "");
      return m_model.init;
    }

    quint64 crc64 = m_model.init;
    ::process_model(&m_model);

    if (totalsize <= 256)
    {
      crc64 = ::crc_bitwise(&m_model, 0, NULL, 0);
      QByteArray ba    = inputfile.readAll(); // .replace("0x", "").replace("0X", "");
      QByteArray hexba = QByteArray::fromHex(ba);
      crc64 = ::crc_bitwise(&m_model, crc64, hexba.constData(), hexba.size());
    }
    else if (totalsize <= 256 * 8)
    {
      ::crc_table_bytewise(&m_model);
      crc64 = ::crc_bytewise(&m_model, 0, NULL, 0);
      QByteArray ba    = inputfile.readAll(); // .replace("0x", "").replace("0X", "");
      QByteArray hexba = QByteArray::fromHex(ba);
      crc64 = ::crc_bytewise(&m_model, crc64, hexba.constData(), hexba.size());
    }
    else
    {
      // request for heap memory
      int         buffermax  = totalsize < constants::kMaxMemorySize ? totalsize : constants::kMaxMemorySize;
      int         buffermin  = buffermax < constants::kMinMemorySize ? buffermax : constants::kMinMemorySize;
      std::size_t buffersize = buffermax;
      char        *buffer    = static_cast<char *>(utils::requestMemory(buffermax, buffermin, buffersize));

      if (buffer == nullptr)
      {
        emit memoryAllocationFailed(buffermin);
        return m_model.init;
      }

      // start to calculate and update gui
      int     preprogress = 0;
      int     curprogress = 0;
      quint64 readbytes   = 0;
      quint64 leftbytes   = totalsize - readbytes;

      ::crc_table_wordwise(&m_model);
      crc64 = ::crc_wordwise(&m_model, 0, NULL, 0);

      while (leftbytes)
      {
        memset(buffer, 0, buffersize);
        int reads = inputfile.read(buffer, buffersize);
        readbytes += reads;
        leftbytes -= reads;

        if (reads == 0)
        {
          QString extra = QString(tr("Trying to read %1 bytes, but only read %2 bytes")).arg(totalsize).arg(readbytes);
          emit    openFileReadFailed(filename, inputfile.errorString(), extra);
          inputfile.close();
          return crc64;
        }

        QByteArray ba = QByteArray::fromHex(QByteArray(buffer, reads));
        crc64       = ::crc_wordwise(&m_model, crc64, ba.constData(), ba.size());
        curprogress = int((readbytes * 100.0) / totalsize);

        if (curprogress - preprogress >= 1)
        {
          emit progressBarUpdated(curprogress);
          emit updateProcessedBytes(readbytes, totalsize);
          preprogress = curprogress;
        }
      }

      delete buffer;
      buffer = nullptr;
    }

    inputfile.close();
    return crc64;
  }
  else
  {
    emit openFileReadFailed(filename, inputfile.errorString(), "");
    return m_model.init;
  }
}


boost::multiprecision::uint128_t
CrcSolver::processHexFile(const QString &filename)
{
  if (m_model.width <= 64)
  {
    quint64 crc64 = processHexFile64(filename);
    return utils::compose128(0, crc64);
  }
  else if (m_model.width <= 128)
  {
    return processHexFile128(filename);
  }
  else
  {
    return utils::compose128(m_model.init_hi, m_model.init);
  }
}


boost::multiprecision::uint128_t
CrcSolver::processRegularFile128(const QString &filename, const DataType datatype, std::size_t &processed)
{
  QFile inputfile(filename);
  boost::multiprecision::uint128_t crc128 = utils::compose128(m_model.init_hi, m_model.init);

  processed = 0;

  if (inputfile.open(QIODevice::ReadOnly))
  {
    qint64 totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailed(filename, tr("File is Empty or Cannot Read"), "");
      return crc128;
    }

    // check what's the biggest memory chunk we can get
    int         buffermax  = totalsize < constants::kMaxMemorySize ? totalsize : constants::kMaxMemorySize;
    int         buffermin  = buffermax < constants::kMinMemorySize ? buffermax : constants::kMinMemorySize;
    std::size_t buffersize = buffermax;
    char        *buffer    = static_cast<char *>(utils::requestMemory(buffermax, buffermin, buffersize));

    if (buffer == nullptr)
    {
      emit memoryAllocationFailed(buffermin);
      return m_model.init;
    }

    int     preprogress = 0;
    int     curprogress = 0;
    quint64 readbytes   = 0;
    quint64 leftbytes   = totalsize - readbytes;
    word_t  crchi       = 0;
    word_t  crclo       = 0;

    // start to calculate crc
    ::process_model(&m_model);
    ::crc_bitwise_dbl(&m_model, &crchi, &crclo, NULL, 0);

    while (  leftbytes
          && !(QThread::currentThread()->isInterruptionRequested()))
    {
      memset(buffer, 0, buffersize);
      int reads = inputfile.read(buffer, buffersize);
      readbytes += reads;
      leftbytes -= reads;

      if (reads == 0)
      {
        QString extra = QString(tr("Trying to read %1 bytes, but can only read %2 bytes")).arg(totalsize).arg(
          readbytes);
        emit    openFileReadFailed(filename, inputfile.errorString(), extra);
        inputfile.close();
        return crc128;
      }

      if (datatype == DataType::kDATATYPE_HEX_ENCODED)
      {
        QByteArray hexba = QByteArray::fromHex(QByteArray(buffer, reads));
        ::crc_bitwise_dbl(&m_model,
                          &crchi,
                          &crclo,
                          reinterpret_cast<const unsigned char *>(hexba.constData()),
                          hexba.size());
        processed += hexba.size();
      }
      else
      {
        ::crc_bitwise_dbl(&m_model, &crchi, &crclo, reinterpret_cast<const unsigned char *>(buffer), reads);
        processed += reads;
      }

      curprogress = int((readbytes * 100.0) / totalsize);

      if (curprogress - preprogress >= 1)
      {
        emit progressBarUpdated(curprogress);
        emit updateProcessedBytes(readbytes, totalsize);
        preprogress = curprogress;
      }

      QCoreApplication::processEvents();
    }

    inputfile.close();
    delete buffer;
    buffer = nullptr;
    return utils::compose128(crchi, crclo);
  }
  else
  {
    emit openFileReadFailed(filename, inputfile.errorString(), "");
    return crc128;
  }
}


quint64
CrcSolver::processRegularFile64(const QString &filename, const DataType datatype, std::size_t &processed)
{
  QFile      inputfile(filename);
  QByteArray hexba;

  processed = 0;

  if (inputfile.open(QIODevice::ReadOnly))
  {
    qint64 totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailed(filename, tr("File is empty or cannot read"), "");
      return m_model.init;
    }

    quint64 crc64 = m_model.init;
    ::process_model(&m_model);

    if (totalsize <= 256)
    {
      crc64 = ::crc_bitwise(&m_model, 0, NULL, 0);
      QByteArray ba = inputfile.readAll();

      if (datatype == DataType::kDATATYPE_HEX_ENCODED)
      {
        hexba     = QByteArray::fromHex(ba);
        crc64     = ::crc_bitwise(&m_model, crc64, hexba.data(), hexba.size());
        processed = hexba.size();
      }
      else
      {
        crc64     = ::crc_bitwise(&m_model, crc64, ba.data(), ba.size());
        processed = ba.size();
      }
    }
    else if (totalsize <= 256 * 8)
    {
      ::crc_table_bytewise(&m_model);
      crc64 = ::crc_bytewise(&m_model, 0, NULL, 0);
      QByteArray ba = inputfile.readAll();

      if (datatype == DataType::kDATATYPE_HEX_ENCODED)
      {
        hexba     = QByteArray::fromHex(ba);
        crc64     = ::crc_bytewise(&m_model, crc64, hexba.data(), hexba.size());
        processed = hexba.size();
      }
      else
      {
        crc64     = ::crc_bytewise(&m_model, crc64, ba.data(), ba.size());
        processed = ba.size();
      }
    }
    else
    {
      // request for heap memory
      int         buffermax  = totalsize < constants::kMaxMemorySize ? totalsize : constants::kMaxMemorySize;
      int         buffermin  = buffermax < constants::kMinMemorySize ? buffermax : constants::kMinMemorySize;
      std::size_t buffersize = buffermax;
      char        *buffer    = static_cast<char *>(utils::requestMemory(buffermax, buffermin, buffersize));

      if (buffer == nullptr)
      {
        emit memoryAllocationFailed(buffermin);
        return m_model.init;
      }

      // start to calculate and update gui
      int     preprogress = 0;
      int     curprogress = 0;
      quint64 readbytes   = 0;
      quint64 leftbytes   = totalsize - readbytes;

      ::crc_table_wordwise(&m_model);
      crc64     = ::crc_wordwise(&m_model, 0, NULL, 0);
      processed = 0;

      while (  leftbytes
            && !(QThread::currentThread()->isInterruptionRequested()))
      {
        memset(buffer, 0, buffersize);
        int reads = inputfile.read(buffer, buffersize);
        readbytes += reads;
        leftbytes -= reads;

        if (reads == 0)
        {
          QString extra = QString(tr("Trying to read %1 bytes, but only read %2 bytes")).arg(totalsize).arg(readbytes);
          emit    openFileReadFailed(filename, inputfile.errorString(), extra);
          inputfile.close();
          return crc64;
        }

        if (datatype == DataType::kDATATYPE_HEX_ENCODED)
        {
          hexba      = QByteArray::fromHex(QByteArray(buffer, reads));
          crc64      = ::crc_wordwise(&m_model, crc64, hexba.constData(), hexba.size());
          processed += hexba.size();
        }
        else
        {
          crc64      = ::crc_wordwise(&m_model, crc64, buffer, reads);
          processed += reads;
        }

        curprogress = int((readbytes * 100.0) / totalsize);

        if (curprogress - preprogress >= 1)
        {
          emit progressBarUpdated(curprogress);
          emit updateProcessedBytes(readbytes, totalsize);
          preprogress = curprogress;
        }

        QCoreApplication::processEvents();
      }

      delete buffer;
      buffer = nullptr;
    }

    inputfile.close();
    return crc64;
  }
  else
  {
    emit openFileReadFailed(filename, inputfile.errorString(), "");
    return m_model.init;
  }
}


boost::multiprecision::uint128_t
CrcSolver::processRegularFile(const QString &filename, const DataType datatype, std::size_t &processed)
{
  if (m_model.width <= 64)
  {
    quint64 crc64 = processRegularFile64(filename, datatype, processed);
    return utils::compose128(0, crc64);
  }
  else if (m_model.width <= 128)
  {
    return processRegularFile128(filename, datatype, processed);
  }
  else
  {
    processed = 0;
    return utils::compose128(m_model.init_hi, m_model.init);
  }
}


boost::multiprecision::uint128_t
CrcSolver::calculator(const QByteArray &inData, std::size_t &processed)
{
  processed = 0;

  if (inData.size() == 0)
  {
    return utils::compose128(m_model.init_hi, m_model.init);
  }

  quint64 crc = 0;


  if (m_model.width <= 64)
  {
    if (inData.size() <= 256)
    {
#if 1
      ::process_model(&m_model);
      crc = ::crc_bitwise(&m_model, 0, NULL, 0);
      crc = ::crc_bitwise(&m_model,
                          crc,
                          reinterpret_cast<const unsigned char *>(inData.toStdString().c_str()),
                          inData.size());
#else
      crc = crcTableDriven64(inData);
#endif
    }
    else if (inData.size() <= 256 * 8)
    {
      ::process_model(&m_model);
      ::crc_table_bytewise(&m_model);
      crc = ::crc_bitwise(&m_model, 0, NULL, 0);
      crc = ::crc_bytewise(&m_model,
                           crc,
                           reinterpret_cast<const unsigned char *>(inData.toStdString().c_str()),
                           inData.size());
    }
    else
    {
      ::process_model(&m_model);
      ::crc_table_wordwise(&m_model);
      crc = ::crc_wordwise(&m_model, 0, NULL, 0);
      crc = ::crc_wordwise(&m_model,
                           crc,
                           reinterpret_cast<const unsigned char *>(inData.toStdString().c_str()),
                           inData.size());
    }

    processed = inData.size();
    return static_cast<boost::multiprecision::uint128_t>(crc);
  }
  else if (m_model.width <= 128)
  {
#if 0
    word_t crchi = 0;
    word_t crclo = 0;
    ::crc_bitwise_dbl(&m_model, &crchi, &crclo, NULL, 0);
    unsigned char const *buf = reinterpret_cast<unsigned char const *>(inData.constData());
    ::crc_bitwise_dbl(&m_model, &crchi, &crclo, buf, inData.size());
    processed = inData.size();
    return utils::compose128(crchi, crclo);

#else
    return crcTableDriven128(inData);
#endif
  }
  else
  {
    return utils::compose128(m_model.init_hi, m_model.init);
  }
}


boost::multiprecision::uint128_t
CrcSolver::calculator(const QString &filename, const DataType type, std::size_t &bytes)
{
  return processRegularFile(filename, type, bytes);
}


QString
CrcSolver::lookupTableStr(const quint64 *table, const int length, const quint8 hexwidth) const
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
}


QString
CrcSolver::getLookupTableStr() const
{
  int      d = (m_model.width + 3) >> 2;
  QString  lutstr;
  QString  crctabletype;
  unsigned little = 1;

  little = *((unsigned char *)(&little));

  ::process_model(const_cast<model_t *>(&m_model));
  ::crc_table_bytewise(const_cast<model_t *>(&m_model));

  if (m_model.width <= CHAR_BIT)
  {
    crctabletype = "uint8_t";
  }
  else if (m_model.width <= SHRT_BIT)
  {
    crctabletype = "uint16_t";
  }
  else if (m_model.width <= WORD_BIT)
  {
    crctabletype = "uint32_t";
  }
  else if (m_model.width <= LONG_BIT)
  {
    crctabletype = "uint64_t";
  }
  else
  {
    crctabletype = "uintmax_t";
  }

  if (  (  little
        && (  m_model.ref
           || (m_model.width <= 8)))
     || (  !little
        && !m_model.ref
        && (m_model.width == INTMAX_BIT)))
  {
    d = little ? m_model.ref ? (m_model.width + 3) >> 2 : ((m_model.width + 7) >> 3) << 1 : WORDCHARS << 1; // hex digits per entry
  }
  else
  {
    d = (m_model.width + 3) >> 2;   // hex digits per entry
  }

  lutstr += "static const ";
  lutstr += crctabletype;
  lutstr += " table_byte[256] = {\n";
  const quint64 *datap = reinterpret_cast<const quint64 *>(&(m_model.table_byte));
  lutstr += lookupTableStr(datap, 256, d).replace("{", " ").replace("}", "");
  lutstr += "\n}\n";

  return lutstr;
}


QString
CrcSolver::getSlicingBy8LookupTableStr() const
{
  QString  lutstr; //= lookupTableStr(m_model.table_byte, 256, m_model.width);
  // determine endianess of this machine
  unsigned little = 1;

  little = *((unsigned char *)(&little));
  unsigned d = little ? m_model.ref ? (m_model.width + 3) >> 2 : ((m_model.width + 7) >> 3) << 1 : WORDCHARS << 1;   // hex digits per entry
  QString  crctabletype;

  if (m_model.width <= CHAR_BIT)
  {
    crctabletype = "uint8_t";
  }
  else if (m_model.width <= SHRT_BIT)
  {
    crctabletype = "uint16_t";
  }
  else if (m_model.width <= WORD_BIT)
  {
    crctabletype = "uint32_t";
  }
  else if (m_model.width <= LONG_BIT)
  {
    crctabletype = "uint64_t";
  }
  else
  {
    crctabletype = "uintmax_t";
  }

  ::process_model(const_cast<model_t *>(&m_model));
  ::crc_table_wordwise(const_cast<model_t *>(&m_model));


  lutstr += "static const ";
  lutstr += crctabletype;
  lutstr += " table_word[8][256] = {\n";

  for (int i = 0; i < WORDCHARS; i++)
  {
    const quint64 *datap = reinterpret_cast<const quint64 *>(&(m_model.table_word[i]));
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
}


void
CrcSolver::generateUint128bitLookuptable()
{
  // make CRC lookup table used by table algorithms
  int i, j;
  boost::multiprecision::uint128_t bit;
  boost::multiprecision::uint128_t crc;
  boost::multiprecision::uint128_t crchighbit;
  boost::multiprecision::uint128_t crcmask;
  boost::multiprecision::uint128_t polynom;


  crcmask    = (((static_cast<boost::multiprecision::uint128_t>(1) << (m_model.width - 1)) - 1) << 1) | 1;
  crchighbit = static_cast<boost::multiprecision::uint128_t>(1) << (m_model.width - 1);
  polynom    = utils::compose128(m_model.poly_hi, m_model.poly);

  for (i = 0; i < 256; i++)
  {
    crc = i;

    if (m_model.ref)
    {
      crc = utils::reflect128(crc, 8);
    }

    crc <<= m_model.width - 8;

    for (j = 0; j < 8; j++)
    {
      bit   = crc & crchighbit;
      crc <<= 1;

      if (bit)
      {
        crc ^= polynom;
      }
    }

    if (m_model.ref)
    {
      crc = utils::reflect128(crc, m_model.width);
    }

    crc &= crcmask;
    m_table_byte128[i] = crc;
  }
}


boost::multiprecision::uint128_t
CrcSolver::crc_bitwise128(model_t *model, boost::multiprecision::uint128_t crc, void const *data, size_t len)
{
  unsigned char *buf = static_cast<unsigned char *>(const_cast<void *>(data));
  boost::multiprecision::uint128_t poly    = utils::compose128(model->poly_hi, model->poly);
  boost::multiprecision::uint128_t crcmask =
    (((static_cast<boost::multiprecision::uint128_t>(1) << (model->width - 1)) - 1) << 1) | 1;

  /* if requested, return the initial CRC */
  if (buf == NULL)
  {
    return utils::compose128(model->init_hi, model->init);
  }

  /* pre-process the CRC */
  crc ^= utils::compose128(model->xorout_hi, model->xorout);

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
      crc ^= (*(buf++));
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
    unsigned shift;

    shift  = 8 - model->width;            /* 0..7 */
    poly <<= shift;
    crc  <<= shift;

    while (len--)
    {
      crc ^= (*(buf++));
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
  else if (model->width <= 8)
  {
    unsigned shift;

    shift  = 8 - model->width;             /* 0..7 */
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
    boost::multiprecision::uint128_t bitmask;
    unsigned shift;

    bitmask = static_cast<boost::multiprecision::uint128_t>(1) << (model->width - 1);
    shift   = model->width - 8;           /* 1..WORDBITS-8 */

    while (len--)
    {
      crc ^= static_cast<boost::multiprecision::uint128_t>((*(buf++))) << shift;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
      crc  = crc & bitmask ? (crc << 1) ^ poly : crc << 1;
    }

    crc &= crcmask;
  }

  /* post-process and return the CRC */
  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  return (crc ^ (utils::compose128(model->xorout_hi, model->xorout))) & crcmask;
}


boost::multiprecision::uint128_t
CrcSolver::crc_zeros128(model_t *model, boost::multiprecision::uint128_t crc, size_t count)
{
  boost::multiprecision::uint128_t poly    = utils::compose128(model->poly_hi, model->poly);
  boost::multiprecision::uint128_t crcmask =
    (((static_cast<boost::multiprecision::uint128_t>(1) << (model->width - 1)) - 1) << 1) | 1;
  boost::multiprecision::uint128_t xorout = utils::compose128(model->xorout_hi, model->xorout);

  /* pre-process the CRC */
  crc ^= xorout;

  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  /* process count zeros */
  if (model->ref)
  {
    crc &= crcmask;

    while (count--)
    {
      crc = ((crc & 1) == 1) ? (crc >> 1) ^ poly : crc >> 1;
    }
  }
  else
  {
    boost::multiprecision::uint128_t bitmask = static_cast<boost::multiprecision::uint128_t>(1) << (model->width - 1);

    while (count--)
    {
      crc = ((crc & bitmask) == 1) ? (crc << 1) ^ poly : crc << 1;
    }

    crc &= crcmask;
  }

  /* post-process and return the CRC */
  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  return (crc ^ xorout) & crcmask;
}


void
CrcSolver::crc_table_bytewise128(model_t *model)
{
  unsigned char k;
  boost::multiprecision::uint128_t crc;

  k = 0;

  do
  {
    crc = crc_bitwise128(model, 0, &k, 1);

    if (model->rev)
    {
      crc = utils::reverse128(crc, model->width);
    }

    if (  (model->width < 8)
       && !model->ref)
    {
      crc <<= 8 - model->width;
    }

    m_table_byte128[k] = crc;
  } while (++k);
}


boost::multiprecision::uint128_t
CrcSolver::crc_bytewise128(model_t *model, boost::multiprecision::uint128_t crc, void const *data, size_t len)
{
  unsigned char *buf = static_cast<unsigned char *>(const_cast<void *>(data));
  boost::multiprecision::uint128_t crcmask =
    (((static_cast<boost::multiprecision::uint128_t>(1) << (model->width - 1)) - 1) << 1) | 1;


  /* if requested, return the initial CRC */
  if (buf == NULL)
  {
    return model->init;
  }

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
      crc = (crc >> 8) ^ m_table_byte128[static_cast<int>((crc ^ (*(buf++))) & 0xff)];
    }
  }
  else if (model->width <= 8)
  {
    unsigned shift;

    shift = 8 - model->width;             /* 0..7 */
    crc <<= shift;

    while (len--)
    {
      crc = m_table_byte128[static_cast<int>(crc ^ (*(buf++)))];
    }

    crc >>= shift;
  }
  else
  {
    unsigned shift;

    shift = model->width - 8;             /* 1..WORDBITS-8 */

    while (len--)
    {
      crc = (crc << 8) ^ m_table_byte128[static_cast<int>(((crc >> shift) ^ (*(buf++))) & 0xff)];
    }

    crc &= crcmask;
  }

  /* post-process and return the CRC */
  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  return crc;
}


void
CrcSolver::crc_table_wordwise128(model_t *model)
{
  unsigned opp = 1;

  opp = *((unsigned char *)(&opp)) ^ model->ref;
  unsigned top = model->ref ? 0 : 128 - (model->width > 8 ? model->width : 8);
  boost::multiprecision::uint128_t xorv = utils::compose128(model->xorout_hi, model->xorout);
  crc_table_bytewise128(model);

  if (  (model->width < 8)
     && !model->ref)
  {
    xorv <<= 8 - model->width;
  }

  for (unsigned k = 0; k < 256; k++)
  {
    boost::multiprecision::uint128_t crc = m_table_byte128[k];
    m_table_word128[0 * 256 + k] = opp ? utils::swap128(crc << top) : crc << top;

    for (unsigned n = 1; n < 16; n++)
    {
      crc ^= xorv;

      if (model->ref)
      {
        crc = (crc >> 8) ^ m_table_byte128[static_cast<int>(crc & 0xff)];
      }
      else if (model->width <= 8)
      {
        crc = m_table_byte128[static_cast<int>(crc)];
      }
      else
      {
        crc = (crc << 8) ^ m_table_byte128[static_cast<int>((crc >> (model->width - 8)) & 0xff)];
      }

      crc ^= xorv;
      m_table_word128[n * 256 + k] = opp ? utils::swap128(crc << top) : crc << top;
    }
  }
}


boost::multiprecision::uint128_t
CrcSolver::crc_wordwise128(model_t *model, boost::multiprecision::uint128_t crc, const void *data, size_t len)
{
  unsigned char *buf = static_cast<unsigned char *>(const_cast<void *>(data));
  unsigned      little, top, shift;
  unsigned      charofword128 = 16;
  unsigned      bitofword128  = 128;

  /* if requested, return the initial CRC */
  if (buf == NULL)
  {
    return utils::compose128(model->init_hi, model->init);
  }

  boost::multiprecision::uint128_t crcmask =
    (((static_cast<boost::multiprecision::uint128_t>(1) << (model->width - 1)) - 1) << 1) | 1;


  /* prepare common constants */
  little = 1;
  little = *((unsigned char *)(&little));
  top    = model->ref ? 0 : bitofword128 - (model->width > 8 ? model->width : 8);
  shift  = model->width <= 8 ? 8 - model->width : model->width - 8;

  /* pre-process the CRC */
  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  /* process the first few bytes up to a word_t boundary, if any */
  if (model->ref)
  {
    crc &= crcmask;

    while (  len
          && ((ptrdiff_t)buf & (charofword128 - 1)))
    {
      crc = (crc >> 8) ^ m_table_byte128[static_cast<int>((crc ^ (*(buf++))) & 0xff)];
      len--;
    }
  }
  else if (model->width <= 8)
  {
    crc <<= shift;

    while (  len
          && ((ptrdiff_t)buf & (charofword128 - 1)))
    {
      crc = m_table_byte128[static_cast<int>((crc ^ (*(buf++))) & 0xff)];
      len--;
    }
  }
  else
  {
    while (  len
          && ((ptrdiff_t)buf & (charofword128 - 1)))
    {
      crc = (crc << 8) ^ m_table_byte128[static_cast<int>(((crc >> shift) ^ (*(buf++))) & 0xff)];
      len--;
    }
  }

  /* process as many word_t's as are available */
  if (len >= charofword128)
  {
    crc <<= top;

    if (little)
    {
      if (!model->ref)
      {
        crc = utils::swap128(crc);
      }

      do
      {
        crc ^= *(word_t const *)buf;

        /*INDENT_DISABLE*/
        crc  =  m_table_word128[static_cast<int>((charofword128 - 1 ) * 256 + ((crc >> 0  ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 2 ) * 256 + ((crc >> 8  ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 3 ) * 256 + ((crc >> 16 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 4 ) * 256 + ((crc >> 24 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 5 ) * 256 + ((crc >> 32 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 6 ) * 256 + ((crc >> 40 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 7 ) * 256 + ((crc >> 48 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 8 ) * 256 + ((crc >> 56 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 9 ) * 256 + ((crc >> 64 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 10) * 256 + ((crc >> 72 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 11) * 256 + ((crc >> 80 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 12) * 256 + ((crc >> 88 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 13) * 256 + ((crc >> 96 ) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 14) * 256 + ((crc >> 104) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 15) * 256 + ((crc >> 112) & 0xff))] ^
                m_table_word128[static_cast<int>((charofword128 - 16) * 256 + ((crc >> 120) & 0xff))];
        buf += charofword128;
        len -= charofword128;
        /*INDENT_ENABLE*/
      } while (len >= charofword128);

      if (!model->ref)
      {
        crc = utils::swap128(crc);
      }
    }
    else
    {
      if (model->ref)
      {
        crc = utils::swap128(crc);
      }

      do
      {
        /*INDENT_DISABLE*/
        crc ^= *(word_t const *)buf;
        crc  =  m_table_word128[static_cast<int>(0  * 256 + ((crc >> 0  )  & 0xff))] ^
                m_table_word128[static_cast<int>(1  * 256 + ((crc >> 8  )  & 0xff))] ^
                m_table_word128[static_cast<int>(2  * 256 + ((crc >> 16 )  & 0xff))] ^
                m_table_word128[static_cast<int>(3  * 256 + ((crc >> 24 )  & 0xff))] ^
                m_table_word128[static_cast<int>(4  * 256 + ((crc >> 32 )  & 0xff))] ^
                m_table_word128[static_cast<int>(5  * 256 + ((crc >> 40 )  & 0xff))] ^
                m_table_word128[static_cast<int>(6  * 256 + ((crc >> 48 )  & 0xff))] ^
                m_table_word128[static_cast<int>(7  * 256 + ((crc >> 56 )  & 0xff))] ^
                m_table_word128[static_cast<int>(8  * 256 + ((crc >> 64 )  & 0xff))] ^
                m_table_word128[static_cast<int>(9  * 256 + ((crc >> 72 )  & 0xff))] ^
                m_table_word128[static_cast<int>(10 * 256 + ((crc >> 80 )  & 0xff))] ^
                m_table_word128[static_cast<int>(11 * 256 + ((crc >> 88 )  & 0xff))] ^
                m_table_word128[static_cast<int>(12 * 256 + ((crc >> 96 )  & 0xff))] ^
                m_table_word128[static_cast<int>(13 * 256 + ((crc >> 104)  & 0xff))] ^
                m_table_word128[static_cast<int>(14 * 256 + ((crc >> 112)  & 0xff))] ^
                m_table_word128[static_cast<int>(15 * 256 + ((crc >> 120)  & 0xff))];
        /*INDENT_ENABLE*/
        buf += charofword128;
        len -= charofword128;
      } while (len >= charofword128);

      if (model->ref)
      {
        crc = utils::swap128(crc);
      }
    }

    crc >>= top;
  }

  /* process any remaining bytes after the last word_t */
  if (model->ref)
  {
    while (len--)
    {
      crc = (crc >> 8) ^ m_table_byte128[static_cast<int>((crc ^ (*(buf++))) & 0xff)];
    }
  }
  else if (model->width <= 8)
  {
    while (len--)
    {
      crc = m_table_byte128[static_cast<int>((crc ^ (*(buf++))) & 0xff)];
    }

    crc >>= shift;
  }
  else
  {
    while (len--)
    {
      crc = (crc << 8) ^ m_table_byte128[static_cast<int>(((crc >> shift) ^ (*(buf++))) & 0xff)];
    }

    crc &= crcmask;
  }

  /* post-process and return the CRC */
  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  return crc;
}


bool
CrcSolver::generateSourceCodeToFile(const QString &dirname, const QString &name)
{
  // create test source files
  FILE    *tfilehandle = NULL;
  FILE    *cfilehandle = NULL;
  FILE    *hfilehandle = NULL;
  char    cfilename[FILENAME_MAX];
  char    algorithm[FILENAME_MAX];
  char    hfilename[FILENAME_MAX];
  char    tfilename[FILENAME_MAX];
  QString cfilenamestr = QDir(dirname).filePath(name + QString(".c"));
  QString hfilenamestr = QDir(dirname).filePath(name + QString(".h"));
  QString tfilenamestr = QDir(dirname).filePath(name + QString("_test.c"));

  ::snprintf(cfilename, FILENAME_MAX, "%s", cfilenamestr.toStdString().c_str());
  ::snprintf(hfilename, FILENAME_MAX, "%s", hfilenamestr.toStdString().c_str());
  ::snprintf(tfilename, FILENAME_MAX, "%s", tfilenamestr.toStdString().c_str());
  ::snprintf(algorithm, FILENAME_MAX, "%s", name.toStdString().c_str());

  tfilehandle = ::fopen(tfilename, "w");

  if (tfilehandle == NULL)
  {
    emit openFileWriteFailed(tfilenamestr, QString(strerror(errno)), "");
    return false;
  }

  cfilehandle = ::fopen(cfilename, "w");

  if (tfilehandle == NULL)
  {
    emit openFileWriteFailed(cfilenamestr, QString(strerror(errno)), "");
    return false;
  }

  hfilehandle = ::fopen(hfilename, "w");

  if (tfilehandle == NULL)
  {
    emit openFileWriteFailed(hfilenamestr, QString(strerror(errno)), "");
    return false;
  }

  // generate the test file
  generateTestFile(tfilehandle, algorithm);

  // generate the c and h file
  ::process_model(&m_model);
  ::crc_gen(&m_model, algorithm, hfilehandle, cfilehandle, 0, tfilehandle);
  ::fprintf(tfilehandle, "\n" "    return 0;\n" "}\n");

  // cleanup
  ::fclose(cfilehandle);
  ::fclose(hfilehandle);
  ::fclose(tfilehandle);
  return true;
}


boost::multiprecision::uint128_t
CrcSolver::calculateCheck()
{
  char   str[] = "123456789";
  word_t crc_hi, crc;

  ::process_model(&m_model);
  ::crc_bitwise_dbl(&m_model, &crc_hi, &crc, NULL, 0);
  ::crc_bitwise_dbl(&m_model, &crc_hi, &crc, (unsigned char const *)str, 9);
  return utils::compose128(crc_hi, crc);
}


void
CrcSolver::generateTestFile(FILE *tfile, char *name)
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
    "int main(void) {\n"
    "    unsigned char data[31];\n"
    "    srandom(time(NULL));\n"
    "    {\n"
    "        uint32_t ran = 1;\n"
    "        size_t n = sizeof(data);\n"
    "        do {\n"
    "            if (ran < 0x100)\n"
    "                ran = (ran << 31) + random();\n"
    "            data[--n] = ran & 0xff;\n"
    "            ran >>= 8;\n"
    "        } while (n);\n"
    "    }\n"
    "    %s init, crc;\n",
    name, m_model.width <= 8  ? "uint8_t"  :
          m_model.width <= 16 ? "uint16_t" :
          m_model.width <= 32 ? "uint32_t" :
          m_model.width <= 64 ? "uint64_t" : "uintmax_t");
  /*INDENT_ENABLE*/
  QString summarystr = generateModelSummary();
  ::fprintf(tfile, "%s", summarystr.toStdString().c_str());
}


QString
CrcSolver::generateModelSummary()
{
  QString     pltxt;
  QTextStream plts(&pltxt);

  // plts.setIntegerBase(16);
  // plts.setFieldWidth(width);
  // plts.setPadChar('0');
  plts << "    \n\n    // CRC Algorithm Details:\n";
  plts << "    // Name   : \"" << m_modelName << "\"\n";
  plts << "    // Width  : " << m_model.width << "\n";
  plts << "    // Poly   : 0x" << utils::uint128ToHexString(utils::compose128(m_model.poly_hi, m_model.poly),
                                                            m_model.width) << "\n";
  plts << "    // Init   : 0x" << utils::uint128ToHexString(utils::compose128(m_model.init_hi, m_model.init),
                                                            m_model.width) << "\n";
  plts << "    // RefIn  : " << (m_model.ref ? QString("True") : QString("False")) << "\n";
  plts << "    // RefOut : " << (m_model.rev ? QString("True") : QString("False")) << "\n";
  plts << "    // XorOut : 0x" << utils::uint128ToHexString(utils::compose128(m_model.xorout_hi, m_model.xorout),
                                                            m_model.width) << "\n";
  plts << "    // Check  : 0x" << utils::uint128ToHexString(utils::compose128(m_model.check_hi, m_model.check),
                                                            m_model.width) << "\n";

  return pltxt;
}


void
CrcSolver::calculateMyRange(const quint64 start,
                            const quint64 end,
                            const int     id,
                            const int     total,
                            quint64       &mys,
                            quint64       &mye)
{
  quint64 piece    = (end - start + 1) / total;
  int     reminder = (end - start + 1) % total;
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
        mys = pstart;
        mye = pend;
        return;
      }

      pstart = pend + 1;
    }
    else
    {
      pstart = end + 1;

      if (id == i)
      {
        mys = 0;
        mye = 0;
        return;
      }
    }
  }
}


quint64
CrcSolver::homogeneousCrc(const char    *data,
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

  memset(&m_model, 0, sizeof(m_model));
  m_model.width   = width;
  m_model.poly    = poly;
  m_model.poly_hi = 0;
  m_model.ref     = refin;
  m_model.rev     = refout;
  ::process_model(&m_model);
  word_t crcval = 0;

  if (len <= 256)
  {
    crcval = ::crc_bitwise(&m_model, 0, NULL, 0);
    crcval = ::crc_bitwise(&m_model, crcval, data, len);
  }
  else if (len <= 256 * 8)
  {
    ::crc_table_bytewise(&m_model);
    crcval = ::crc_bytewise(&m_model, 0, NULL, 0);
    crcval = ::crc_bytewise(&m_model, crcval, data, len);
  }
  else
  {
    ::crc_table_wordwise(&m_model);
    crcval = ::crc_wordwise(&m_model, 0, NULL, 0);
    crcval = ::crc_wordwise(&m_model, crcval, data, len);
  }

  return crcval;
}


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
  int width = m_model.width;
  boost::multiprecision::uint128_t msbmask = static_cast<boost::multiprecision::uint128_t>(1) << (width - 1);
  boost::multiprecision::uint128_t crcmask = ((msbmask - 1) << 1) | 0x01;
  boost::multiprecision::uint128_t poly    = utils::compose128(m_model.poly_hi, m_model.poly);
  boost::multiprecision::uint128_t reg;

  for (int i = 0; i < (1 << m_tblIdxWidth); i++)
  {
    reg = static_cast<boost::multiprecision::uint128_t>(i);

    if (m_model.ref)
    {
      reg = utils::reflect128(reg, m_tblIdxWidth);
    }

    reg = reg << (m_model.width - m_tblIdxWidth + m_crcShift);

    for (int j = 0; j < m_tblIdxWidth; j++)
    {
      if ((reg & (msbmask << m_crcShift)) != 0)
      {
        reg = (reg << 1) ^ (poly << m_crcShift);
      }
      else
      {
        reg = (reg << 1);
      }
    }

    if (m_model.rev)
    {
      reg = utils::reflect128(reg >> m_crcShift, width) << m_crcShift;
    }

    m_table128[i] = (reg >> m_crcShift) & crcmask;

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
    }


void
CrcSolver::generateCrcTable64()
{
  memset(m_table64, 0, sizeof(m_table64));
  int     width   = m_model.width;
  quint64 msbmask = Q_UINT64_C(1) << (width - 1);
  quint64 crcmask = ((msbmask - 1) << 1) | Q_UINT64_C(1);
  quint64 poly    = m_model.poly;
  int     tblsize = 1 << m_tblIdxWidth;

  for (quint64 i = 0; i < tblsize; i++)
  {
    quint64 reg = i;

    if (m_model.ref)
    {
      reg = reflect64(reg, m_tblIdxWidth);
    }

    reg = (reg << (m_model.width - m_tblIdxWidth + m_crcShift));

    for (int j = 0; j < m_tblIdxWidth; j++)
    {
      if ((reg & (msbmask << m_crcShift)) != 0)
      {
        reg = (reg << 1) ^ (poly << m_crcShift);
      }
      else
      {
        reg = reg << 1;
      }
    }

    if (m_model.ref)
    {
      reg = reflect64(reg >> m_crcShift, width) << m_crcShift;
    }

    m_table64[i] = (reg >> m_crcShift) & crcmask;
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
}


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
CrcSolver::crcTableDriven64(const QByteArray &data)
{
  quint64 init    = m_model.init;
  quint64 xorout  = m_model.xorout;
  int     width   = m_model.width;
  quint64 msbmask = Q_UINT64_C(1) << (width - 1);
  quint64 crcmask = ((msbmask - 1) << 1) | Q_UINT64_C(1);
  quint64 reg     = 0;

  if (!m_model.ref)
  {
    reg = init << m_crcShift;

    for (int i = 0; i < data.size(); i++)
    {
      char octet  = data.at(i);
      int  tblidx = ((reg >> (width - m_tblIdxWidth + m_crcShift)) ^ octet) & 0xff;
      reg = ((reg << (m_tblIdxWidth - m_crcShift)) ^ (m_table64[tblidx] << m_crcShift)) & (crcmask << m_crcShift);
    }

    reg = reg >> m_crcShift;
  }
  else
  {
    reg = reflect64(init, width);

    for (int i = 0; i < data.size(); i++)
    {
      char octet  = data.at(i);
      int  tblidx = (reg ^ octet) & 0xFF;
      reg = ((reg >> m_tblIdxWidth) ^ m_table64[tblidx]) & crcmask;
    }

    reg = reflect64(reg, width) & crcmask;
  }

  if (m_model.rev)
  {
    reg = reflect64(reg, width);
  }

  return reg ^ xorout;
}


boost::multiprecision::uint128_t
CrcSolver::crcTableDriven128(const QByteArray &data)
{
  boost::multiprecision::uint128_t init   = utils::compose128(m_model.init_hi, m_model.init);
  boost::multiprecision::uint128_t xorout = utils::compose128(m_model.xorout_hi, m_model.xorout);
  int width = m_model.width;
  boost::multiprecision::uint128_t msbmask = static_cast<boost::multiprecision::uint128_t>(1) << (width - 1);
  boost::multiprecision::uint128_t crcmask = ((msbmask - 1) << 1) | 1;
  boost::multiprecision::uint128_t reg;

  if (!m_model.ref)
  {
    reg = init << m_crcShift;

    for (int i = 0; i < data.size(); i++)
    {
      char octet  = data.at(i);
      int  tblidx = static_cast<int>(((reg >> (width - m_tblIdxWidth + m_crcShift)) ^ octet) & 0xFF);
      reg = ((reg << (m_tblIdxWidth - m_crcShift)) ^ (m_table128[tblidx] << m_crcShift)) & (crcmask << m_crcShift);
    }

    reg = reg >> m_crcShift;
  }
  else
  {
    reg = utils::reflect128(init, width);

    for (int i = 0; i < data.size(); i++)
    {
      char octet  = data.at(i);
      int  tblidx = static_cast<int>((reg ^ octet) & 0xFF);
      reg = ((reg >> m_tblIdxWidth) ^ m_table128[tblidx]) & crcmask;
    }

    reg = utils::reflect128(reg, width) & crcmask;
  }

  if (m_model.rev)
  {
    reg = utils::reflect128(reg, width);
  }

  return reg ^ xorout;
    }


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
