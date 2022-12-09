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
#include <QSysInfo>
#include <QList>
#include <QPair>

#include "crcsolver.h"
#include "crcgen.h"
#include "crcdbl.h"
#include "crc_utils.h"
#include "constants.h"
#include "logger.h"
#include "common_defs.h"

using uint128_t = boost::multiprecision::uint128_t;

void
CrcSolver::setupCrcModel(const CrcInputParams& input_param)
{
  modelName_ = input_param.name;
  model_.name = const_cast<char *>(modelName_.toStdString().c_str());
  model_.width = input_param.width;
  model_.poly = input_param.poly;
  model_.poly_hi = input_param.poly_h;
  model_.init = input_param.init;
  model_.init_hi = input_param.init_h;
  model_.ref = input_param.refin;
  model_.rev = input_param.refout;
  model_.xorout = input_param.xorout;
  model_.xorout_hi = input_param.xorout_h;
  model_.check = input_param.check;
  model_.check_hi = input_param.check_h;
  model_.res = 0;
  model_.res_hi = 0;
  model_.back = 0;
  model_.cycle = 0;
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
CrcSolver::setModelName(const QString& model_name)
{
  modelName_ = model_name;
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


void
CrcSolver::on_crcCalculateThreadStarted()
{
  LOG_INFO("thread started");
  startCrcCalculation(inputFilename_, inputDatatype_, inputData_, inputFlag_);

  emit crcCalThreadFinishedSig();
}


void
CrcSolver::startCrcCalculation(const QString &    file_name,
                               const CrcDataType  file_type,
                               const QByteArray & bytes,
                               const std::size_t  flag)
{
  uint128_t res = 0;
  std::size_t processed_bytes = 0;

  state_ = CrcSolverState::kSTATE_WORKING;

  if (flag & constants::kFlagInputFromFile)
  {
    res = calcCrc128(file_name, file_type, flag, processed_bytes);

    emit ccCalculateDoneSig(res, QFileInfo(file_name).size(), processed_bytes, 0);
  }
  else if (flag & constants::kFlagDirectInput)
  {
    res = calcCrc128(bytes, processed_bytes);

    emit ccCalculateDoneSig(res, bytes.size(), processed_bytes, 0);
  }
}


void
CrcSolver::on_polySearchThreadStart()
{
  crcPolySearch(crcSearchParam_);
}


void
CrcSolver::crcPolySearch(const CrcSearchParam& search_param)
{
  Q_UNUSED(search_param);

  auto id = tag_ & 0xFF;
  auto my_total_polys = tag_ >> 8;

  // auto interrupted = false;

  if ((myId_ != int(id)) || (state_ != CrcSolverState::kSTATE_READY))
  {
    return;
  }

  state_ = CrcSolverState::kSTATE_WORKING;

  QList<CrcSearchResult> search_results;
  quint64 my_start_poly = 0;
  quint64 my_end_poly = 0;

  calculateMyRange(search_param.polystart,
                   search_param.polyend,
                   int(id),
                   int(my_total_polys),
                   my_start_poly,
                   my_end_poly);

#if 0
  LOG_INFO(
    "received signal to start search for poly on thread %p, id = %d, total = %d,tag = %x, start = %llX,end = %llX",
    static_cast<void *>(QThread::currentThreadId()),
    int(id),
    int(my_total_polys),
    (unsigned int)tag_,
    my_start_poly,
    my_end_poly);
#endif

  if ((my_start_poly == 0) || (my_end_poly == 0) || (my_start_poly >= my_end_poly))
  {
    emit cfSearchPolyCompletedSig();
    return;
  }

  auto category = getDataCategory(search_param.data);
  auto my_search_param = search_param;
  my_search_param.polystart = my_start_poly;
  my_search_param.polyend = my_end_poly;
  QList<CrcSearchResult> results;

  switch (category)
  {
    case DataCategory::OneEntry:
      results = handleOneEntryData(my_search_param);
      break;

    case DataCategory::TwoEntriesSameSize:
      results = handleTwoEntriesSameSizeData(my_search_param);
      break;

    case DataCategory::TwoEntriesDiffSize:
      results = handleTwoEntriesDiffSizeData(my_search_param);
      break;

    case DataCategory::ThreeMoreEntriesDiffSize:
      results = handleThreeMoreEntriesDiffSizeData(my_search_param);
      break;

    case DataCategory::ThreeMoreEntriesTwoSameSize:
      results = handleThreeMoreEntriesTwoSameSizeData(my_search_param);
      break;

    default:
      emit cfSearchPolyCompletedSig();
      return;
  }

#if 0
  auto crc1 = utils::extractCrcValue(search_param.data1, search_param.width);
  auto crc2 = utils::extractCrcValue(search_param.data2, search_param.width);
  auto crc_bytes = (search_param.width + 7) / 8;
  auto data_bytes = search_param.data1.size() - crc_bytes;
  auto total_polys = my_end_poly - my_start_poly;
  auto curr_prog = 0.0;
  qint64 elapsed_ms = 0;
  qint64 duration_ms = 0;
  QString elapsed_time_str;
  QString total_time_str;
  QString remain_time_str;
  QElapsedTimer elapsedtimer;
  QElapsedTimer refreshtimer;

  elapsedtimer.start();
  refreshtimer.start();

#if 0
  if (myId_ == 0)
  {
    emit updateMainWindowStatusBarMsgSig(tr("Searching for polynominals ..."), 0);
    auto wip_extra_info = QString(tr(""));
    auto wip_op_name = QString(tr("Searching for polynominals ..."));
    emit updateWipGuiInfoSig(wip_op_name, wip_extra_info, 0.0, "00:00:01", "00:00:01", "00:00:01",
                             CrcSolverState::kSTATE_WORKING);
  }
#endif
  // check predefined algorithms first
  auto data1 = QByteArray(search_param.data1.constData(), data_bytes);
  auto data2 = QByteArray(search_param.data2.constData(), data_bytes);

  if (myId_ == 0)
  {
    searchKnownAlgms(data1, data2, search_param.width, crc1, crc2);
  }

  //
  // traverse all the polys one by one
  //
  QCoreApplication::processEvents();
  QList<QPair<bool, bool>> reflect_options;
  reflect_options.append(qMakePair(true, true));
  reflect_options.append(qMakePair(true, false));
  reflect_options.append(qMakePair(false, true));
  reflect_options.append(qMakePair(false, false));
  auto refin = false;
  auto refout = false;

  for (auto curr_poly = my_start_poly; curr_poly <= my_end_poly; curr_poly++)
  {
    // if stop request received during checking predefined algorithms,no need to continue
    if (QThread::currentThread()->isInterruptionRequested())
    {
      LOG_INFO("thread %d interrupted", myId_);
      break;
    }

    if (curr_poly & 0x01)
    {
      foreach(auto reflect_option, reflect_options)
      {
        refin = reflect_option.first;
        refout = reflect_option.second;

        quint64 tmp_crc1 = calcHomogeneousCRC(data1, curr_poly, search_param.width, refin, refout);
        quint64 tmp_crc2 = calcHomogeneousCRC(data2, curr_poly, search_param.width, refin, refout);

        if ((tmp_crc1 ^ tmp_crc2) == (crc1 ^ crc2))
        {
          LOG_INFO(">>>>>find poly candidate as 0x%llX, refin: %d, refout: %d", curr_poly, refin, refout);


          auto name = QString("CRC-%1-%2")
                        .arg(search_param.width, 2, 10, QChar('0'))
                        .arg(curr_poly, (search_param.width + 3) / 4, 16, QChar('0')).toUpper();
          auto wip_extra_info = QString(tr("find %1 match polynominals")).arg(search_results.size());
          auto wip_op_name = QString(tr("Searching for polynominals ..."));
          emit updateWipGuiInfoSig(wip_op_name, wip_extra_info, curr_prog * 100, elapsed_time_str, remain_time_str,
                                   total_time_str, CrcSolverState::kSTATE_WORKING);
        }
      }
    }

    quint64 calculated = curr_poly - my_start_poly;
    curr_prog = float(calculated) / float(total_polys);

    if ((refreshtimer.elapsed() >= 1000) && (myId_ == 0))
    {
      elapsed_ms = elapsedtimer.elapsed();
      duration_ms = qint64(elapsed_ms / curr_prog);
      elapsed_time_str = utils::secondsToDhms(quint64(elapsed_ms) / 1000);
      total_time_str = utils::secondsToDhms(quint64(duration_ms) / 1000);
      remain_time_str = utils::secondsToDhms(quint64(duration_ms - elapsed_ms) / 1000);
      QString status_msg = QString("Searching polynominal from 0x%1 to 0x%2, %3% completed")
                             .arg(search_param.polystart, 0, 16)
                             .arg(search_param.polyend, 0, 16)
                             .arg(double(curr_prog) * 100, 0, 'f', 2);

      emit updateMainWindowStatusBarMsgSig(status_msg, 0);

      refreshtimer.restart();
    }

    while (state_ == CrcSolverState::kSTATE_PAUSED)
    {
      QCoreApplication::processEvents();

      // this is to handle the stop request during the pause state
      if (QThread::currentThread()->isInterruptionRequested())
      {
        interrupted = true;
        state_ = CrcSolverState::kSTATE_READY;
        break;
      }

      if (myId_ == 0)
      {
        auto wip_extra_info = QString("The search process is paused now");
        auto wip_op_name = QString(tr("Searching for polynominals ..."));

        emit updateWipGuiInfoSig(wip_op_name, wip_extra_info, curr_prog * 100, elapsed_time_str, remain_time_str,
                                 total_time_str, CrcSolverState::kSTATE_PAUSED);
        emit updateMainWindowStatusBarMsgSig(tr("The search process is paused"), 0);
      }
    }

    // this is to handle the stop request received during pause state
    if (interrupted == true)
    {
      break;
    }

    // this is to handle stop request during regular search process
    if (QThread::currentThread()->isInterruptionRequested()
        || (state_ != CrcSolverState::kSTATE_WORKING))
    {
      interrupted = true;
      state_ = CrcSolverState::kSTATE_READY;
      break;
    }
  }

  if (myId_ == 0)
  {
    auto wip_extra_info = QString("Find total %1 matched polynominals").arg(search_results.size());
    auto wip_op_name = QString(tr("Searching for polynominals ..."));

    emit updateMainWindowStatusBarMsgSig(tr("Search for polynominal completed"), 0);
    emit updateWipGuiInfoSig(wip_op_name, wip_extra_info, 1.0 * 100, total_time_str, "00:00:00", total_time_str,
                             CrcSolverState::kSTATE_READY);
  }

  emit cfSearchPolyCompletedSig();
  state_ = CrcSolverState::kSTATE_READY;
#endif
} // CrcSolver::crcPolySearch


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

  int id = tag & 0xFF;
  int total = tag >> 8;
  int interrupted = false;

  if (myId_ == id)
  {
    state_ = CrcSolverState::kSTATE_WORKING;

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
      LOG_ERROR("data1.size %d is not the same as data2.size %d", int(data1.size()), int(data2.size()));
      emit cfSearchPolyCompletedSig();
      state_ = CrcSolverState::kSTATE_READY;
      return;
    }

    if (!mys || !mye)
    {
      emit cfSearchPolyCompletedSig();
      state_ = CrcSolverState::kSTATE_READY;

      return;
    }

    quint64 C1_val = utils::extractCrcValue(data1, width);
    quint64 C2_val = utils::extractCrcValue(data2, width);
    quint64 C3_val = utils::extractCrcValue(data3, width);
    int crc_bytes = (width + 7) / 8;
    int len = data1.size() - crc_bytes;
    int len3 = data3.size() - crc_bytes;
    quint64 total = mye - mys;
    float curr_prog = 0.0;
    qint64 elapsed_ms = 0;
    qint64 duration_ms = 0;
    QString elapsed_time_str;
    QString total_time_str;
    QString remain_time_str;
    QElapsedTimer elapsedtimer;
    QElapsedTimer refreshtimer;

    elapsedtimer.start();
    refreshtimer.start();

    emit updateMainWindowStatusBarMsgSig(tr("Searching for CRC models ..."), 0);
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
    int num_of_defines = constants::kPredefinedCrcAlgorithms.size();
    int j = 0;

    for (const auto &param : constants::kPredefinedCrcAlgorithms)
    {
      QCoreApplication::processEvents();

      if ((param.width == width) && (myId_ == 0))
      {
        emit updateMainWindowStatusBarMsgSig(QString(tr("Checking predefined algorithm: %1").arg(param.name)), 0);
        std::size_t processed_bytes;

        // need reset the model everything before a new crc calculation.
        // the model information will be changed during the calculation process
        setupCrcModel(param);
        QByteArray indata1 = QByteArray(data1.constData(), len);
        uint128_t crcval1 = calcCrc128(indata1, processed_bytes);
        quint64 crc1hi, crc1lo;
        utils::decompose128(crcval1, crc1hi, crc1lo);

        QByteArray indata2 = QByteArray(data2.constData(), len);
        uint128_t crcval2 = calcCrc128(indata2, processed_bytes);
        quint64 crc2hi, crc2lo;
        utils::decompose128(crcval2, crc2hi, crc2lo);

        QByteArray indata3 = QByteArray(data3.constData(), len3);
        uint128_t crcval3 = calcCrc128(indata3, processed_bytes);
        quint64 crc3hi, crc3lo;
        utils::decompose128(crcval3, crc3hi, crc3lo);

        if ((crc1lo == C1_val) && (crc2lo == C2_val) && (crc3lo == C3_val))
        {
          emit cfSearchParamsNewParamSig(param);
        }
      }

      // update the WorkInProgress Dialog GUI information now
      QString wippredefinedinfo(tr("Checking prefined algorithm: %1 ...").arg(param.name));

      curr_prog = (((j++) + 1) * 1.0f) / (num_of_defines * 1.0f);

      if ((refreshtimer.elapsed() >= 1000) && (myId_ == 0))
      {
        elapsed_ms = elapsedtimer.elapsed();
        duration_ms = static_cast<qint64>(elapsed_ms / curr_prog);
        elapsed_time_str = utils::secondsToDhms(static_cast<quint64>(elapsed_ms) / 1000);
        total_time_str = utils::secondsToDhms(static_cast<quint64>(duration_ms) / 1000);
        remain_time_str = utils::secondsToDhms(static_cast<quint64>(duration_ms - elapsed_ms) / 1000);
        /*INDENT_DISABLE*/
        QString status_msg = QString("Searching for prefined polynominal, %1% completed")
                                .arg(static_cast<double>(curr_prog*  100), 6, 'f', 2, ' ');
        /*INDENT_ENABLE*/
        emit updateMainWindowStatusBarMsgSig(status_msg, 0);
        emit updateWipGuiInfoSig(wipopname, wippredefinedinfo, curr_prog * 100, elapsed_time_str, remain_time_str,
                                 total_time_str, CrcSolverState::kSTATE_WORKING);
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
          state_ = CrcSolverState::kSTATE_READY;
          break;
        }

        if (myId_ == 0)
        {
          wipextrainfo = QString("The search process is paused");
          emit updateWipGuiInfoSig(wipopname, wipextrainfo, curr_prog * 100, elapsed_time_str, remain_time_str,
                                   total_time_str, CrcSolverState::kSTATE_PAUSED);
          emit updateMainWindowStatusBarMsgSig(tr("The search process is paused"), 0);
        }
      }

      // to handle the interrupt request received during pause state
      if ((interrupted == true) || (state_ != CrcSolverState::kSTATE_WORKING))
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
      if (interrupted || (state_ != CrcSolverState::kSTATE_WORKING))
      {
        break;
      }

      QCoreApplication::processEvents();

      if (poly & 0x01)
      {
        quint64 D1 = calcHomogeneousCRC(data1, poly, width, refin, refout);
        quint64 D2 = calcHomogeneousCRC(data2, poly, width, refin, refout);

        if (((D1 ^ D2)) == ((C1_val ^ C2_val)))
        {
          LOG_INFO("find poly candidate as 0x%llX", poly);
          CrcInputParams param;
          param.width = quint8(width);
          param.poly_h = 0;
          param.poly = poly;
          param.refin = refin;
          param.refout = refout;
          param.init_h = 0;
          param.init = 0;
          param.xorout_h = 0;
          param.xorout = 0;
          param.check_h = 0;
          param.check = 0;
          param.checkstr = "123456789";
          param.name =
            QString("CRC-%1-%2").arg(width, 2, 10, QChar('0')).arg(poly, (width + 3) / 4, 16, QChar('0')).toUpper();

          // caculate the init and xor

          // verify the params with all three data

          // emit cfSearchPolyNewPoly(param);
        }
      }

      quint64 calculated = poly - mys;
      curr_prog = (calculated * 1.0f) / (total * 1.0f);

      if ((refreshtimer.elapsed() >= 1000) && (myId_ == 0))
      {
        elapsed_ms = elapsedtimer.elapsed();
        duration_ms = qint32(elapsed_ms / curr_prog);
        elapsed_time_str = utils::secondsToDhms(quint64(elapsed_ms) / 1000);
        total_time_str = utils::secondsToDhms(quint64(duration_ms) / 1000);
        remain_time_str = utils::secondsToDhms(quint64(duration_ms - elapsed_ms) / 1000);

        // INDENT_DISABLE
                QString status_msg = QString("Searching polynominal from 0x%1 to 0x%2, %3% completed")
                                        .arg(polystart, 0, 16)
                                        .arg(polyend, 0, 16)
                                        .arg(double(curr_prog)*  100, 0, 'f', 2);

                wipextrainfo = QString(tr("Reflect Input: %1, Reflect Output: %2"))
                                   .arg(refin ? "True" : "False")
                                   .arg(refout ? "True" : "False");
        // INDENT_ENABLE
        emit updateMainWindowStatusBarMsgSig(status_msg, 0);
        emit updateWipGuiInfoSig(wipopname, wipextrainfo, curr_prog * 100, elapsed_time_str, remain_time_str,
                                 total_time_str, CrcSolverState::kSTATE_WORKING);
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
          emit updateWipGuiInfoSig(wipopname, wipextrainfo, curr_prog * 100, elapsed_time_str, remain_time_str,
                                   total_time_str, CrcSolverState::kSTATE_PAUSED);
          emit updateMainWindowStatusBarMsgSig(tr("The search process is paused"), 0);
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
        state_ = CrcSolverState::kSTATE_READY;
        break;
      }
    }

    if (myId_ == 0)
    {
      emit updateMainWindowStatusBarMsgSig(tr("Search for polynominal completed"), 0);
      emit updateWipGuiInfoSig(wipopname, wipextrainfo, 1.0 * 100, total_time_str, "00:00:00", total_time_str,
                               CrcSolverState::kSTATE_READY);
    }

    emit cfSearchPolyCompletedSig();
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


quint8 *
CrcSolver::removeBOM(quint8 *data, qint32& size)
{
  // utf-8
  if ((data[0] == 0xEF) && (data[1] == 0xBB) && (data[2] == 0xBF))
  {
    size = 3;
    return data + 3;
  }

  // utf-16-BE
  if ((data[0] == 0xFE) && (data[1] == 0xFF))
  {
    size = 2;
    return data + 2;
  }

  // utf-16-LE
  if ((data[0] == 0xFF) && (data[1] == 0xFE))
  {
    size = 2;
    return data + 2;
  }

  // utf-32-BE
  if ((data[0] == 0x00) && (data[1] == 0x00) && (data[2] == 0xFE) && (data[3] == 0xFF))
  {
    size = 4;
    return data + 4;
  }

  // utf-32-LE
  if ((data[0] == 0xFF) && (data[1] == 0xFE) && (data[2] == 0x00) && (data[3] == 0x00))
  {
    size = 4;
    return data + 4;
  }

  // utf-7
  if ((data[0] == 0x2B) && (data[1] == 0x2F) && (data[2] == 0x76) && (data[3] == 0x38))
  {
    size = 4;
    return data + 4;
  }

  // utf-7
  if ((data[0] == 0x2B) && (data[1] == 0x2F) && (data[2] == 0x76) && (data[3] == 0x39))
  {
    size = 4;
    return data + 4;
  }

  // utf-7
  if ((data[0] == 0x2B) && (data[1] == 0x2F) && (data[2] == 0x76) && (data[3] == 0x2B))
  {
    size = 4;
    return data + 4;
  }

  // utf-7
  if ((data[0] == 0x2B) && (data[1] == 0x2F) && (data[2] == 0x76) && (data[3] == 0x2F))
  {
    size = 4;
    return data + 4;
  }

  // utf-7
  if ((data[0] == 0x2B) && (data[1] == 0x2F) && (data[2] == 0x76) && (data[3] == 0x38) && (data[4] == 0x2D))
  {
    size = 5;
    return data + 5;
  }

  // utf-1
  if ((data[0] == 0xF7) && (data[1] == 0x64) && (data[2] == 0x4C))
  {
    size = 3;
    return data + 3;
  }

  // utf-ebcdic
  if ((data[0] == 0xDD) && (data[1] == 0x73) && (data[2] == 0x66) && (data[3] == 0x73))
  {
    size = 4;
    return data + 4;
  }

  // scsu
  if ((data[0] == 0x0E) && (data[1] == 0xFE) && (data[2] == 0xFF))
  {
    size = 3;
    return data + 3;
  }

  // bocu-1
  if ((data[0] == 0xFB) && (data[1] == 0xEE) && (data[2] == 0x28))
  {
    size = 3;
    return data + 3;
  }

  // gb-18030
  if ((data[0] == 0x84) && (data[1] == 0x31) && (data[2] == 0x95) && (data[3] == 0x33))
  {
    size = 4;
    return data + 4;
  }

  return data;
} // CRCSolver::removeBOM


#if 0
uint128_t
CrcSolver::calcCrcHexFile128(const QString& file_name, std::size_t& processed_bytes)
{
  QFile inputfile(file_name);

  processed_bytes = 0;

  qint64 totalSize = 0;

  if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
  {
    totalSize = inputfile.size();

    if (totalSize == 0)
    {
      emit openFileReadFailedSig(file_name, tr("File is empty or cannot be read"), "");

      return model_.init;
    }

    word_t crc64 = 0;
    word_t crc64_h = 0;
    uint128_t crc128;

    ::process_model(&model_);

    if (totalSize <= 256)
    {
      ::crc_bitwise_dbl(&model_, &crc64_h, &crc64, nullptr, 0);

      // read all the data in one shot

      QByteArray content;

      while (true)
      {
        QByteArray lineread = inputfile.readLine();

        processed_bytes += lineread.size();

        if ((lineread.size() == 0) || (processed_bytes > std::size_t(totalSize)))
        {
          processed_bytes -= lineread.size();
          break;
        }

        content += lineread;
      }

      QByteArray hexba = QByteArray::fromHex(content);
      ::crc_bitwise_dbl(&model_,
                        &crc64_h,
                        &crc64,
                        reinterpret_cast<unsigned const char *>(hexba.data()),
                        size_t(hexba.size()));

      return utils::compose128(crc64_h, crc64);
    }
    else
    {
      genCrcTableBytewise128(&model_);
      crc128 = calcCrcBytewise128(&model_, 0, nullptr, 0);
      processed_bytes = 0;

      QByteArray content;

      while (!QThread::currentThread()->isInterruptionRequested())
      {
        QByteArray lineread = inputfile.readLine();

        processed_bytes += std::size_t(lineread.size());

        if ((lineread.size() == 0) || (processed_bytes > std::size_t(totalSize)))
        {
          processed_bytes -= lineread.size();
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
    emit openFileReadFailedSig(file_name, inputfile.errorString(), "");

    return model_.init;
  }
} // CrcSolver::calcCrcHexFile128


quint64
CrcSolver::calcCrcHexFile64(const QString& file_name, std::size_t& processed_bytes)
{
  QFile inputfile(file_name);

  processed_bytes = 0;

  qint64 totalsize = 0;

  if (inputfile.open(QIODevice::ReadOnly | QFile::Text))
  {
    totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailedSig(file_name, tr("File is empty or cannot read"), "");

      return model_.init;
    }

    auto crc64 = quint64(model_.init);
    ::process_model(&model_);
    ::crc_table_bytewise(&model_);
    ::crc_table_wordwise(&model_, QSysInfo::ByteOrder, WORDBITS);
    QByteArray baBuffer(constants::kOneMegaBytes, '0');

    if (totalsize <= 256)
    {
      crc64 = ::crc_bitwise(&model_, 0, nullptr, 0);

      QByteArray ba = inputfile.readAll();

      processed_bytes = std::size_t(ba.size());

      QByteArray hexba = QByteArray::fromHex(ba);

      crc64 = ::crc_bitwise(&model_, crc64, hexba.constData(), static_cast<std::size_t>(hexba.size()));
    }
    else if (totalsize <= 256 * 8)
    {
      crc64 = ::crc_bytewise(&model_, 0, nullptr, 0);

      QByteArray ba = inputfile.readAll();

      processed_bytes = std::size_t(ba.size());

      QByteArray hexba = QByteArray::fromHex(ba);

      crc64 = ::crc_bytewise(&model_, crc64, hexba.constData(), static_cast<std::size_t>(hexba.size()));
    }
    else
    {
      // start to calculate and update gui
      int preprogress = 0;
      int curr_prog = 0;

      crc64 = ::crc_wordwise(&model_, 0, nullptr, 0);

      while (!QThread::currentThread()->isInterruptionRequested())
      {
        QByteArray lineread = inputfile.readLine();

        processed_bytes += lineread.size();

        if ((lineread.size() == 0) || (processed_bytes > std::size_t(totalsize)))
        {
          processed_bytes -= lineread.size();
          break;
        }

        QByteArray ba = QByteArray::fromHex(lineread);

        crc64 = ::crc_wordwise(&model_, crc64, ba.constData(), static_cast<std::size_t>(ba.size()));
        curr_prog = int((processed_bytes * 100.0) / totalsize);

        if (curr_prog - preprogress >= 1)
        {
          emit updateProcessedBytesSig(qint64(processed_bytes), totalsize);

          preprogress = curr_prog;
        }

        QCoreApplication::processEvents();
      }
    }

    inputfile.close();
    return crc64;
  }
  else
  {
    emit openFileReadFailedSig(file_name, inputfile.errorString(), "");

    return model_.init;
  }
} // CrcSolver::calcCrcHexFile64


uint128_t
CrcSolver::calcCrcHexFile(const QString& file_name, std::size_t& processed_bytes)
{
  if (model_.width <= 64)
  {
    quint64 crc64 = calcCrcHexFile64(file_name, processed_bytes);

    return utils::compose128(0, crc64);
  }
  else if (model_.width <= 128)
  {
    return calcCrcHexFile128(file_name, processed_bytes);
  }
  else
  {
    return utils::compose128(model_.init_hi, model_.init);
  }
}


#endif

uint128_t
CrcSolver::calcCrcBinaryFile128(const QString& file_name, const CrcDataType datatype, std::size_t& processed_bytes)
{
  QFile inputfile(file_name);
  uint128_t crc128 = utils::compose128(model_.init_hi, model_.init);

  processed_bytes = 0;
  // LOG_ENTER();

  if (inputfile.open(QIODevice::ReadOnly))
  {
    qint64 totalsize = inputfile.size();

    if (totalsize == 0)
    {
      emit openFileReadFailedSig(file_name, tr("File is Empty or Cannot Read"), "");

      return crc128;
    }

    int preprogress = 0;
    int curr_prog = 0;
    qint64 readbytes = 0;
    qint64 leftbytes = totalsize - readbytes;

    // start to calculate crc
    ::process_model(&model_);

    uint128_t byte_table[256];

    crc_table_bytewise128(&model_, byte_table);
    crc128 = crc_bytewise128(&model_, 0, nullptr, 0, byte_table);

    auto readbuffer = QSharedPointer<QByteArray>(new QByteArray);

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
        emit openFileReadFailedSig(file_name, inputfile.errorString(), extra);

        break;
      }

      if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
      {
        QByteArray hexba = QByteArray::fromHex(*readbuffer.get());

        crc128 = crc_bytewise128(&model_,
                                 crc128,
                                 static_cast<void const *>(hexba.data()),
                                 std::size_t(hexba.size()),
                                 byte_table);
        processed_bytes += std::size_t(hexba.size());
      }
      else
      {
        crc128 = crc_bytewise128(&model_,
                                 crc128,
                                 static_cast<void const *>(readbuffer->data()),
                                 std::size_t(reads),
                                 byte_table);
        processed_bytes += std::size_t(reads);
      }

      curr_prog = int((readbytes * 100.0) / totalsize);

      if (curr_prog - preprogress >= 1)
      {
        emit updateProcessedBytesSig(readbytes, totalsize);

        preprogress = curr_prog;
      }
    }

    inputfile.close();
    return crc128;
  }
  else
  {
    emit openFileReadFailedSig(file_name, inputfile.errorString(), "");

    return crc128;
  }
} // CrcSolver::calcCrc128BinaryFile128


quint64
CrcSolver::calcCrcBinaryFile64(const QString& file_name, const CrcDataType datatype, std::size_t& processed_bytes)
{
  QFile inputfile(file_name);
  QByteArray hexba;

  processed_bytes = 0;

  if (inputfile.open(QIODevice::ReadOnly))
  {
    qint64 totalsize = inputfile.size();

    LOG_INFO("file_name: %s, data type: %d, total size: %d",
             file_name.toStdString().c_str(),
             int(datatype),
             int(totalsize));

    if (totalsize == 0)
    {
      emit openFileReadFailedSig(file_name, tr("File is empty or cannot read"), "");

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
        hexba = QByteArray::fromHex(ba);
        crc64 = ::crc_bitwise(&model_, crc64, hexba.data(), size_t(hexba.size()));
        processed_bytes = size_t(hexba.size());
      }
      else
      {
        crc64 = ::crc_bitwise(&model_, crc64, ba.data(), size_t(ba.size()));
        processed_bytes = size_t(ba.size());
      }
    }
    else if (totalsize <= 256 * 8)
    {
      ::crc_table_bytewise(&model_);
      crc64 = ::crc_bytewise(&model_, 0, nullptr, 0);

      QByteArray ba = inputfile.readAll();

      if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
      {
        hexba = QByteArray::fromHex(ba);
        crc64 = ::crc_bytewise(&model_, crc64, hexba.data(), size_t(hexba.size()));
        processed_bytes = size_t(hexba.size());
      }
      else
      {
        crc64 = ::crc_bytewise(&model_, crc64, ba.data(), size_t(ba.size()));
        processed_bytes = size_t(ba.size());
      }
    }
    else
    {
      // start to calculate and update gui
      int preprogress = 0;
      int curr_prog = 0;
      qint64 readbytes = 0;
      qint64 leftbytes = totalsize - readbytes;
      ::crc_table_bytewise(&model_);
      ::crc_table_wordwise(&model_, QSysInfo::ByteOrder, WORDBITS);

      crc64 = ::crc_wordwise(&model_, 0, nullptr, 0);
      processed_bytes = 0;

      QSharedPointer<QByteArray> readbuffer = QSharedPointer<QByteArray>(new QByteArray);

      readbuffer->reserve(2 * constants::kOneMegaBytes);

      while ((leftbytes > 0) && (!QThread::currentThread()->isInterruptionRequested()))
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
          emit openFileReadFailedSig(file_name, inputfile.errorString(), extra);

          inputfile.close();
          return crc64;
        }

        if (datatype == CrcDataType::kDATATYPE_HEX_STRING)
        {
          hexba = QByteArray::fromHex(*readbuffer.get());
          crc64 = ::crc_wordwise(&model_, crc64, hexba.constData(), std::size_t(hexba.size()));
          processed_bytes += std::size_t(hexba.size());
        }
        else
        {
          crc64 = ::crc_wordwise(&model_, crc64, readbuffer->data(), std::size_t(reads));
          processed_bytes += std::size_t(reads);
        }

        curr_prog = int((readbytes * 100.0) / totalsize);

        if (curr_prog - preprogress >= 1)
        {
          emit updateProcessedBytesSig(readbytes, totalsize);

          preprogress = curr_prog;
        }

        QCoreApplication::processEvents();
      }
    }

    LOG_INFO("calcCrcBinaryFile64 Done");
    inputfile.close();
    return crc64;
  }
  else
  {
    emit openFileReadFailedSig(file_name, inputfile.errorString(), "");

    return model_.init;
  }
} // CrcSolver::calcCrcBinaryFile64


uint128_t
CrcSolver::calcCrcBinaryFile(const QString& file_name, const CrcDataType datatype, std::size_t& processed_bytes)
{
  if (model_.width <= 64)
  {
    quint64 crc64 = calcCrcBinaryFile64(file_name, datatype, processed_bytes);

    return utils::compose128(0, crc64);
  }
  else if (model_.width <= 128)
  {
    return calcCrcBinaryFile128(file_name, datatype, processed_bytes);
  }
  else
  {
    processed_bytes = 0;
    return utils::compose128(model_.init_hi, model_.init);
  }
}


uint128_t
CrcSolver::calcCrc128(const QByteArray& inData, std::size_t& processed_bytes)
{
  processed_bytes = 0;

  if (inData.size() == 0)
  {
    return utils::compose128(model_.init_hi, model_.init);
  }

  processed_bytes = static_cast<std::size_t>(inData.size());

  if (model_.width <= 64)
  {
    ::process_model(&model_);
    ::crc_table_bytewise(&model_);
    ::crc_table_wordwise(&model_, QSysInfo::ByteOrder, WORDBITS);

    word_t crc64;
    auto data_ptr = (const void *)inData.constData();

    crc64 = ::crc_wordwise(&model_, 0, nullptr, 0);
    crc64 = ::crc_wordwise(&model_, crc64, data_ptr, inData.size());
    return utils::compose128(0, crc64);
  }
  else if (model_.width <= 128)
  {
#ifdef USE_CRC_ANY_API
    ::process_model(&model_);
    word_t crc_hi, crc;
    auto data_ptr = (unsigned char const *)inData.constData();
    crc_bitwise_dbl(&model_, &crc_hi, &crc, nullptr, 0);
    crc_bitwise_dbl(&model_, &crc_hi, &crc, data_ptr, inData.size());
    return utils::compose128(crc_hi, crc);
#else
    ::process_model(&model_);
    uint128_t byte_table[256];
    crc_table_bytewise128(&model_, byte_table);
    auto crc128 = crc_bytewise128(&model_, 0, nullptr, 0, byte_table);
    return crc_bytewise128(&model_, crc128, inData.constData(), inData.size(), byte_table);
#endif
  }
  else
  {
    return utils::compose128(model_.init_hi, model_.init);
  }
} // CrcSolver::calcCrc128


uint128_t
CrcSolver::calcCrc128(const QString& file_name, const CrcDataType type, std::size_t flag, std::size_t& processed_bytes)
{
  Q_UNUSED(flag);

  uint128_t res = 0;

  switch (type)
  {
    case CrcDataType::kDATATYPE_BINARY_DATA:
      res = calcCrcBinaryFile(file_name, type, processed_bytes);
      break;

#if 0
    case CrcDataType::kDATATYPE_HEX_STRING:
      res = calcCrcHexFile(file_name, processed_bytes);
      break;
#endif
    default:
      processed_bytes = 0;
  }

  return res;
} // CrcSolver::calcCrc128


void
CrcSolver::crc_table_bytewise128(model_t *model, uint128_t* byte_table)
{
  if (!model)
  {
    return;
  }

  unsigned char k = 0;

  do
  {
    word_t hi = 0;
    word_t lo = 0;
    ::crc_bitwise_dbl(model, &hi, &lo, &k, 1);
    auto crc = utils::compose128(quint64(hi), quint64(lo));

    if (model->rev)
    {
      crc = utils::reverse128(crc, model->width);
    }

    if ((model->width < 8) && !model->ref)
    {
      crc <<= (8 - model->width);
    }

    byte_table[k] = crc;
  } while (++k);
} // CrcSolver::crc_table_bytewise128


uint128_t
CrcSolver::crc_bytewise128(model_t *model, uint128_t crc, void const *data, size_t len, uint128_t* byte_table)
{
  unsigned char *buf = static_cast<unsigned char *>(const_cast<void *>(data));

  /* if requested, return the initial CRC*/
  if (buf == nullptr)
  {
    return utils::compose128(model->init_hi, model->init);
  }

  int width = model->width;
  uint128_t msbmask = static_cast<uint128_t>(1) << (width - 1);
  uint128_t crcmask = ((msbmask - 1) << 1) | 1;

  /* pre-process the CRC*/
  if (model->rev)
  {
    crc = utils::reverse128(crc, model->width);
  }

  /* process the input data a byte at a time*/
  if (model->ref)
  {
    crc &= crcmask;

    while (len--)
    {
      crc = (crc >> 8) ^ byte_table[static_cast<quint8>((crc ^ (*(buf++))) & 0xff)];
    }
  }
  else if (model->width <= 8)
  {
    unsigned shift;

    shift = 8 - model->width;             /* 0..7 */
    crc <<= shift;

    while (len--)
    {
      crc = byte_table[static_cast<quint8>(crc ^ (*(buf++)))];
    }

    crc >>= shift;
  }
  else
  {
    unsigned shift = model->width - 8;            /* 1..WORDBITS-8 */

    while (len--)
    {
      crc = (crc << 8) ^ byte_table[static_cast<quint8>(((crc >> shift) ^ (*(buf++))) & 0xff)];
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
CrcSolver::generateSourceCodeToFile(const QString& dir_name, const QString& name)
{
  // create test source files
  FILE *tfilehandle = nullptr;
  FILE *cfilehandle = nullptr;
  FILE *hfilehandle = nullptr;
  char cfilename[FILENAME_MAX];
  char algorithm[FILENAME_MAX];
  char hfilename[FILENAME_MAX];
  char tfilename[FILENAME_MAX];

  memset(cfilename, 0, sizeof(cfilename));
  memset(algorithm, 0, sizeof(algorithm));
  memset(hfilename, 0, sizeof(hfilename));
  memset(tfilename, 0, sizeof(tfilename));

  QString cfilenamestr = QDir(dir_name).filePath(name + QString(".c"));
  QString hfilenamestr = QDir(dir_name).filePath(name + QString(".h"));
  QString tfilenamestr = QDir(dir_name).filePath(name + QString("_test.c"));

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
  generateTestFile(tfilehandle, algorithm, &model_);

  // generate the c and h file
  ::process_model(&model_);
  ::crc_table_bytewise(&model_);
  ::crc_gen(&model_, algorithm, QSysInfo::ByteOrder, WORDBITS, hfilehandle, cfilehandle);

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


CrcSolver::uint128_t
CrcSolver::calculateCheck(const QString &definition)
{
  model_t model;

  model.name = NULL;

  char *line = (char *)definition.toLatin1().data();
  int ret = ::read_model(&model, line, 0);
  word_t crc_hi = 0, crc = 0;

  if (ret == 0)
  {
    ::process_model(&model);

    const unsigned char test_input[] = "123456789";
    ::crc_bitwise_dbl(&model, &crc_hi, &crc, NULL, 0);
    ::crc_bitwise_dbl(&model, &crc_hi, &crc, test_input, 9);
  }

  if (model.name)
  {
    free(model.name);
    model.name = nullptr;
  }

  return utils::compose128(crc_hi, crc);
}


void
CrcSolver::generateTestFile(FILE *testfile, char *name, model_t *model)
{
  if (!testfile || !name)
  {
    return;
  }

  /*INDENT_DISABLE*/
    fprintf(testfile,
        "#include <stdio.h>\n"
        "#include <stdlib.h>\n"
        "#include <stdint.h>\n"
        "#include <time.h>\n"
        "#include \"%s.h\"\n"
        "\n"
        "int main(void) {\n"
        "    unsigned char data[31];\n"
        "    {\n"
        "        unsigned max = (unsigned)RAND_MAX + 1;\n"
        "        int shft = 0;\n"
        "        do {\n"
        "            max >>= 1;\n"
        "            shft++;\n"
        "        } while (max > 256);\n"
        "        srand(time(NULL));\n"
        "        for (int i = 0; i < 997; i++)\n"
        "            (void)rand();\n"
        "        size_t n = sizeof(data);\n"
        "        do {\n"
        "            data[--n] = rand() >> shft;\n"
        "        } while (n);\n"
        "    }\n"
        "    uintmax_t init, blot, crc;\n"
        "    size_t cut = sizeof(data) - 23;\n"
        "    int err = 0;\n",
      name);

    QString summarystr = generateModelSummary();
    fprintf(testfile, "%s", summarystr.toStdString().c_str());
    fprintf(testfile,
        "\n"
        "    init = %s_bit(0, NULL, 0);\n"
        "    blot = init | ~((((uintmax_t)1 << (%d - 1)) << 1) - 1);\n"
        "    if (%s_bit(blot, \"123456789\", 9) != 0x%lX )\n"
        "        fputs(\"bit-wise mismatch for %s\\n\", stderr), err++;\n"
        "    crc = %s_bit(blot, data + 1, sizeof(data) - 1);\n",
             name, model->width, name, model->check, name, name);
    // Write test code for small number of bits function.
    if (model->ref)
        fprintf(testfile,
        "    if (%s_bit(blot, \"\\xda\", 1) !=\n"
        "        %s_rem(%s_rem(blot, 0xda, 3), 0x1b, 5))\n"
        "        fputs(\"small bits mismatch for %s\\n\", stderr), err++;\n",
                name, name, name, name);
    else
        fprintf(testfile,
        "    if (%s_bit(blot, \"\\xda\", 1) !=\n"
        "        %s_rem(%s_rem(blot, 0xda, 3), 0xd0, 5))\n"
        "        fputs(\"small bits mismatch for %s\\n\", stderr), err++;\n",
                name, name, name, name);

    // Write test code for byte-wise function.
    fprintf(testfile,
        "    if (%s_byte(0, NULL, 0) != init ||\n"
        "        %s_byte(blot, \"123456789\", 9) != 0x%lX ||\n"
        "        %s_byte(blot, data + 1, sizeof(data) - 1) != crc)\n"
        "        fputs(\"byte-wise mismatch for %s\\n\", stderr), err++;\n",
            name, name, model->check, name, name);

    // Write test code for word-wise function.
    fprintf(testfile,
        "    if (%s_word(0, NULL, 0) != init ||\n"
        "        %s_word(blot, \"123456789\", 9) != 0x%lX ||\n"
        "        %s_word(blot, data + 1, sizeof(data) - 1) != crc)\n"
        "        fputs(\"word-wise mismatch for %s\\n\", stderr), err++;\n",
            name, name, model->check, name, name);

    // Write test code for combination function.
    fprintf(testfile,
        "    if (%s_comb(\n"
        "            %s_byte(init, data + 1, cut - 1),\n"
        "            %s_byte(init, data + cut, 23), 23) != crc)\n"
        "        fputs(\"combination mismatch for %s\\n\", stderr), err++;\n",
            name, name, name, name);
    fprintf(testfile,
        "\n"
        "    // done\n"
        "    fputs(err ? \"** verification failed\\n\" :\n"
        "                \"-- all good\\n\", stderr);\n"
        "    return 0;\n"
        "}\n");
  /*INDENT_ENABLE*/
} // CrcSolver::generateTestFile


QString
CrcSolver::generateModelSummary()
{
  QString pltxt;
  QTextStream plts(&pltxt);

  // plts.setIntegerBase(16);
  // plts.setFieldWidth(width);
  // plts.setPadChar('0');
  plts << "    \n\n    // CRC Algorithm Details:\n";
  plts << "    // Name   : \"" << modelName_ << "\"\n";
  plts << "    // Width  : " << model_.width << "\n";
  plts << "    // Poly   : 0x" <<
    utils::uint128ToHexString(utils::compose128(model_.poly_hi, model_.poly), model_.width) << "\n";
  plts << "    // Init   : 0x" <<
    utils::uint128ToHexString(utils::compose128(model_.init_hi, model_.init), model_.width) << "\n";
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
                            quint64 &     my_start_poly,
                            quint64 &     my_end_poly)
{
  quint64 piece = (end - start + 1) / static_cast<quint64>(total);
  quint64 reminder = (end - start + 1) % static_cast<quint64>(total);
  quint64 pstart = start;
  quint64 pend = pstart;

  // LOG_TRACE("piece = %llu", piece);

  for (int i = 0; i < total; i++)
  {
    // LOG_TRACE("id = %d, pstart = %llX", id, pstart);

    if (pstart <= end)
    {
      pend = pstart + piece - 1;

      if (reminder > 0)
      {
        pend += 1;
        reminder -= 1;
      }

      if (pend > end)
      {
        pend = end;
      }

      // LOG_TRACE("id = %d, pend = %llX", id, pend);

      if (id == i)
      {
        my_start_poly = pstart;
        my_end_poly = pend;
        return;
      }

      pstart = pend + 1;
    }
    else
    {
      pstart = end + 1;

      if (id == i)
      {
        my_start_poly = 0;
        my_end_poly = 0;
        return;
      }
    }
  }
} // CrcSolver::calculateMyRange


quint64
CrcSolver::calcHomogeneousCRC(const QByteArray& bytes,
                              const quint64     poly,
                              const int         width,
                              const bool        refin,
                              const bool        refout)
{
  if (!bytes.size()
      || !poly)
  {
    return 0;
  }

  model_t local_model;

  updateModel(width, poly, refin, refout, 0, 0, local_model);
  ::process_model(&local_model);

  word_t crcval = 0;

  if (bytes.size() <= 256)
  {
    crcval = ::crc_bitwise(&local_model, 0, nullptr, 0);
    crcval = ::crc_bitwise(&local_model, crcval, bytes.constData(), static_cast<std::size_t>(bytes.size()));
  }
  else if (bytes.size() <= 256 * 8)
  {
    ::crc_table_bytewise(&local_model);
    crcval = ::crc_bytewise(&local_model, 0, nullptr, 0);
    crcval = ::crc_bytewise(&local_model, crcval, bytes.constData(), static_cast<std::size_t>(bytes.size()));
  }
  else
  {
    ::crc_table_bytewise(&local_model);
    ::crc_table_wordwise(&local_model, QSysInfo::ByteOrder, WORDBITS);
    crcval = ::crc_wordwise(&local_model, 0, nullptr, 0);
    crcval = ::crc_wordwise(&local_model, crcval, bytes.constData(), static_cast<std::size_t>(bytes.size()));
  }

  return crcval;
} // CrcSolver::calcHomogeneousCRC


quint64
CrcSolver::reflect64(quint64 data, const int width)
{
  quint64 res = data & Q_UINT64_C(1);

  for (int i = 0; i < width - 1; i++)
  {
    data >>= 1;
    res = (res << 1) | (data & Q_UINT64_C(1));
  }

  return res;
}


quint64
CrcSolver::calculateTnI64(model_t* model, qint64 len)
{
  if (model_.width > 64)
  {
    LOG_ERROR("width %d is not supported, out of range", model_.width);
    return 0;
  }

  ::process_model(model);
  ::crc_table_bytewise(model);

  quint64 tni_val = model->init;
  quint64 msbmask = Q_UINT64_C(1) << (model->width - 1);
  quint64 crcmask = ((msbmask - 1) << 1) | 1;

  if (model_.ref)
  {
    tni_val = reflect64(tni_val, model->width);
  }

  if (!model_.ref)
  {
    while (len--)
    {
      tni_val = (tni_val << 8) ^ model->table_byte[((tni_val >> (model_.width - 8)) & 0xff)];
      tni_val &= crcmask;
    }
  }
  else
  {
    while (len--)
    {
      tni_val = (tni_val >> 8) ^ model->table_byte[(tni_val & 0xff)];
      tni_val &= crcmask;
    }
  }

  return tni_val;
} // CrcSolver::calculateTnI64


void
CrcSolver::calculateTnMatrix64(qint64 data_len)
{
  Q_UNUSED(data_len);
#if 0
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
#endif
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

    Q_ASSERT_X((src >= 0 && src < mat.size()), __func__, "out of range");
    Q_ASSERT_X((dst >= 0 && dst < mat.size()), __func__, "out of range");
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

    Q_ASSERT_X((src >= 0 && src < mat.size()), __func__, "out of range");
    Q_ASSERT_X((dst >= 0 && dst < mat.size()), __func__, "out of range");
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

  LOG_INFO("There are total %d unique init values found\n", int(initVals_.size()));

  for (auto const& value: initVals_)
  {
    LOG_INFO("!!!! Finally found 0x%08llX :)\n", value);
  }
} // CRC::gaussianElimination


QString
CrcSolver::inputFilename() const
{
  return inputFilename_;
}


void
CrcSolver::setInputFilename(const QString inputFilename)
{
  inputFilename_ = inputFilename;
}


CrcDataType
CrcSolver::inputDatatype() const
{
  return inputDatatype_;
}


void
CrcSolver::setInputDatatype(const CrcDataType& inputDatatype)
{
  inputDatatype_ = inputDatatype;
}


QByteArray
CrcSolver::inputData() const
{
  return inputData_;
}


void
CrcSolver::setInputData(const QByteArray& inputData)
{
  inputData_ = inputData;
}


std::size_t
CrcSolver::inputFlag() const
{
  return inputFlag_;
}


void
CrcSolver::setInputFlag(const std::size_t& inputFlag)
{
  inputFlag_ = inputFlag;
}


quint64
CrcSolver::tag() const
{
  return tag_;
}


void
CrcSolver::setTag(quint64 newTag)
{
  tag_ = newTag;
}


const CrcSearchParam &
CrcSolver::crcSearchParam() const
{
  return crcSearchParam_;
}


void
CrcSolver::setCrcSearchParam(const CrcSearchParam &newCrcSearchParam)
{
  crcSearchParam_ = newCrcSearchParam;
}


quint64
CrcSolver::crc64(const CrcInputParams& param, const QByteArray &data) const
{
  model_t model;

  updateModel(param.width, param.poly, param.refin, param.refout, param.init, param.xorout, model);
  return crc64(model, data);
}


quint64
CrcSolver::crc64(const model_t& model, const QByteArray &data) const
{
  model_t local_model;
  auto data_ptr = (void const *)data.constData();

  memcpy(&local_model, &model, sizeof(local_model));
  ::process_model(&local_model);

  if (data.size() <= 256)
  {
    auto crc = ::crc_bitwise(&local_model, 0, nullptr, 0);

    return ::crc_bitwise(&local_model, crc, data_ptr, data.size());
  }

  if (data.size() <= 256 * 8)
  {
    ::crc_table_bytewise(&local_model);

    auto crc = ::crc_bytewise(&local_model, 0, nullptr, 0);

    return ::crc_bytewise(&local_model, crc, data_ptr, data.size());
  }

  ::crc_table_bytewise(&local_model);
  ::crc_table_wordwise(&local_model, QSysInfo::ByteOrder, WORDBITS);

  auto crc = ::crc_wordwise(&local_model, 0, nullptr, 0);

  return ::crc_wordwise(&local_model, crc, data_ptr, data.size());
}


void
CrcSolver::updateResultFromAlgorithm(const CrcInputParams &param, CrcSearchResult &result) const
{
  result.name = param.name;
  result.width = param.width;
  result.poly = param.poly;
  result.refin = param.refin;
  result.refout = param.refout;
  result.init = param.init;
  result.xorout = param.xorout;
}


void
CrcSolver::updateResultFromModel(const model_t& model, CrcSearchResult& result) const
{
  result.name = "unknown";
  result.width = model.width;
  result.poly = model.poly;
  result.refin = model.ref;
  result.refout = model.rev;
  result.init = model.init;
  result.xorout = model.xorout;
}


bool
CrcSolver::findPolyInResult(const quint64 poly, const QList<CrcSearchResult> &results)
{
  if (results.size())
  {
    foreach(auto result, results)
    {
      if (result.poly == poly)
      {
        return true;
      }
    }
  }

  return false;
}


#if 0
void
CrcSolver::searchKnownAlgms(const QByteArray &      data1,
                            const QByteArray &      data2,
                            const quint64           crc_width,
                            const quint64           crc1,
                            const quint64           crc2,
                            QList<CrcSearchResult> &results) const
{
  foreach(const auto &algorithm, constants::kPredefinedCrcAlgorithms)
  {
    QCoreApplication::processEvents();

    if (algorithm.width == crc_width)
    {
      auto temp_crc1 = crc64(algorithm, data1);
      auto temp_crc2 = crc64(algorithm, data2);

      if ((crc2 == temp_crc2) && (crc1 == temp_crc1))
      {
        CrcSearchResult temp_result;

        updateResultFromAlgorithm(algorithm, temp_result);
        results.append(temp_result);
      }
    }
  }
}


#endif

DataCategory
CrcSolver::getDataCategory(const QList<QByteArray>& data_list) const
{
  if (data_list.size() == 0)
  {
    return DataCategory::Invalid;
  }

  if (data_list.size() == 1)
  {
    return DataCategory::OneEntry;
  }

  if ((data_list.size() == 2) && (data_list[0].size() == data_list[1].size()))
  {
    return DataCategory::TwoEntriesSameSize;
  }

  if ((data_list.size() == 2) && (data_list[0].size() != data_list[1].size()))
  {
    return DataCategory::TwoEntriesDiffSize;
  }

  if ((data_list.size() >= 3) && (hasSameSizeData(data_list)))
  {
    return DataCategory::ThreeMoreEntriesTwoSameSize;
  }

  return DataCategory::ThreeMoreEntriesDiffSize;
}


bool
CrcSolver::hasSameSizeData(const QList<QByteArray>& data_list) const
{
  QHash<int, int> data_size_hash;

  foreach(const auto&data, data_list)
  {
    if (data_size_hash[data.size()] >= 1)
    {
      return true;
    }

    data_size_hash[data.size()] = 1;
  }
  return false;
}


QList<CrcSearchResult>
CrcSolver::handleOneEntryData(const CrcSearchParam& search_param)
{
  QList<CrcSearchResult> results;
  auto data_crc = extractDataCrc(search_param.data.constFirst(), search_param.width);

  searchKnownAlgms(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  crc64ForceSearch(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  return results;
}


QList<CrcSearchResult>
CrcSolver::handleTwoEntriesDiffSizeData(const CrcSearchParam& search_param)
{
  QList<CrcSearchResult> results;
  auto data_crc_0 = extractDataCrc(search_param.data[0], search_param.width);
  auto data_crc_1 = extractDataCrc(search_param.data[1], search_param.width);


  searchKnownAlgms(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  crc64ForceSearch(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  return results;
}


QList<CrcSearchResult>
CrcSolver::handleTwoEntriesSameSizeData(const CrcSearchParam& search_param)
{
  QList<CrcSearchResult> results;

  searchKnownAlgms(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  crc64ForceSearch(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  return results;
}


QList<CrcSearchResult>
CrcSolver::handleThreeMoreEntriesDiffSizeData(const CrcSearchParam& search_param)
{
  QList<CrcSearchResult> results;

  searchKnownAlgms(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  crc64ForceSearch(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);
  return results;
}


QList<CrcSearchResult>
CrcSolver::handleThreeMoreEntriesTwoSameSizeData(const CrcSearchParam& search_param)
{
  QList<CrcSearchResult> results;

  searchKnownAlgms(search_param.polystart, search_param.polyend, search_param.width, search_param.data, results);

  auto sorted_data_list = search_param.data;

  sortDatalist(sorted_data_list);

  auto two_same_size_data = removeFirstTwoSameSizeData(sorted_data_list);
  auto first_diff_size_data = removeFirstDiffSizeData(sorted_data_list);

  sorted_data_list.squeeze();

  return results;
}


QList<CrcSearchResult>
CrcSolver::crc64ForceSearch(const quint64            poly_start,
                            const quint64            poly_end,
                            const int                width,
                            const QList<QByteArray>& sorted_data_list,
                            QList<CrcSearchResult> & results) const
{
#if 0
  LOG_INFO("thread %d starts to force search from poly 0x%llX to 0x%llX in %d data entries",
           int(myId_),
           poly_start,
           poly_end,
           int(sorted_data_list.size()));
  dumpDatalist(sorted_data_list);
#endif
  auto reflect_options = genReflectOptions();
  auto xin_xout_options = genXinXoutOptions(width);

  foreach(const auto& reflect, reflect_options)
  {
    foreach(const auto& xinxout, xin_xout_options)
    {
      for (auto poly = poly_start; poly <= poly_end; poly++)
      {
        model_t model;

        updateModel(width, poly, reflect.first, reflect.second, xinxout.first, xinxout.second, model);

        if ((sorted_data_list.size() == 1))
        {
          auto data_crc = extractDataCrc(sorted_data_list.constFirst(), width);

          if (crc64(const_cast<model_t&>(model), data_crc.first.constData()) == data_crc.second)
          {
            CrcSearchResult result;

            updateResultFromModel(model, result);
            updateSearchResults(result, results);
            dumpCrcSearchResult(result);
          }
        }
        else
        {
          auto data_crc = extractDataCrc(sorted_data_list.constFirst(), width);

          if (crc64(const_cast<model_t&>(model), data_crc.first) == data_crc.second)
          {
            bool match_all = true;

            for (int idx = 1; idx < sorted_data_list.size(); idx++)
            {
              auto data_crc = extractDataCrc(sorted_data_list[idx], width);

              if (crc64(const_cast<model_t&>(model), data_crc.first) != data_crc.second)
              {
                match_all = false;
                break;
              }
            }

            if (match_all)
            {
              CrcSearchResult result;

              updateResultFromModel(model, result);
              updateSearchResults(result, results);
              dumpCrcSearchResult(result);
            }
          }
        }
      }
    }
  }
  return results;
}


const ReflectOptions
CrcSolver::genReflectOptions() const
{
  ReflectOptions reflect_options;

  reflect_options.append(qMakePair(true, true));
  reflect_options.append(qMakePair(true, false));
  reflect_options.append(qMakePair(false, true));
  reflect_options.append(qMakePair(false, false));
  return reflect_options;
}


const XinXoutOptions
CrcSolver::genXinXoutOptions(const int width) const
{
  XinXoutOptions in_out_options;

  in_out_options.append(qMakePair(GEN_MASK64(width), GEN_MASK64(width)));
  in_out_options.append(qMakePair(0, 0));
  in_out_options.append(qMakePair(GEN_MASK64(width), 0));
  in_out_options.append(qMakePair(0, GEN_MASK64(width)));
  return in_out_options;
}


const QByteArray&
CrcSolver::findShortestData(const QList<QByteArray> data_list)
{
  auto sorted_data_list = data_list;

  sortDatalist(sorted_data_list);
  return sorted_data_list.constFirst();
}


void
CrcSolver::sortDatalist(QList<QByteArray>& data_list)
{
  auto sortRuleLamba = [] (const QByteArray& a1, const QByteArray& a2) ->bool
  {
    return a1.size() < a2.size();
  };

  std::sort(data_list.begin(), data_list.end(), sortRuleLamba);
#if 0
  foreach(const auto& data, data_list)
  {
    LOG_INFO("%d", int(data.size()));
  }
#endif
}


CrcDataValuePair
CrcSolver::extractDataCrc(const QByteArray& full_data, const int crc_width) const
{
  auto crc_value = utils::extractCrcValue(full_data, crc_width);
  auto crc_bytes = (crc_width + CHAR_BIT - 1) / CHAR_BIT;
  auto data_bytes = full_data.size() - crc_bytes;
  auto data = QByteArray(full_data.constData(), data_bytes);

  return qMakePair(data, crc_value);
}


void
CrcSolver::dumpCrcSearchResult(const CrcSearchResult &result) const
{
  LOG_INFO("ID: %d, Width: %d, Poly: 0x%llX, init: 0x%llX, xout: 0x%llX, Ref: %d, Rev: %d",
           int(myId_),
           int(result.width),
           result.poly,
           result.init,
           result.xorout,
           result.refin,
           result.refout);
}


void
CrcSolver::dumpDatalist(const QList<QByteArray> &data_list) const
{
  foreach(const auto& data,
          data_list)
  {
    LOG_INFO("data: %s", data.toHex(' ').toStdString().c_str());
  }
}


void
CrcSolver::searchKnownAlgms(const quint64 poly_start, const quint64 poly_end, const int crc_width,
                            const QList<QByteArray>& sorted_data_list, QList<CrcSearchResult>& results)
{
  foreach(const auto& algorithm, constants::kPredefinedCrcAlgorithms)
  {
    QCoreApplication::processEvents();

    if ((algorithm.width == crc_width) && (algorithm.poly >= poly_start) && (algorithm.poly <= poly_end))
    {
      auto data_crc = extractDataCrc(sorted_data_list.constFirst(), crc_width);

      if (crc64(algorithm, data_crc.first) == data_crc.second)
      {
        if (sorted_data_list.size() == 1)
        {
          CrcSearchResult result;

          updateResultFromAlgorithm(algorithm, result);
          updateSearchResults(result, results);
          dumpCrcSearchResult(result);
        }
        else
        {
          // use this algorithm to verify other data
          auto all_matched = true;

          for (auto i = 1; i < sorted_data_list.size(); i++)
          {
            auto data_crc = extractDataCrc(sorted_data_list[i], crc_width);

            if (crc64(algorithm, data_crc.first) != data_crc.second)
            {
              all_matched = false;
              break;
            }
          }

          if (all_matched == true)
          {
            CrcSearchResult result;

            updateResultFromAlgorithm(algorithm, result);
            updateSearchResults(result, results);
            dumpCrcSearchResult(result);
          }
        }
      }
    }
  }
}


void
CrcSolver::updateModel(const int     width,
                       const quint64 poly,
                       const bool    ref,
                       const bool    rev,
                       const quint64 init,
                       const quint64 xout,
                       model_t &     model) const
{
  memset(&model, 0, sizeof(model));
  model.width = width;
  model.poly = poly;
  model.ref = ref;
  model.rev = rev;
  model.init = init;
  model.xorout = xout;
}


void
CrcSolver::updateSearchResults(const CrcSearchResult &result, QList<CrcSearchResult> &known_results) const
{
  foreach(const auto& r, known_results)
  {
    if ((r.width == result.width) && (r.poly == result.poly) && (r.refin == result.refin) &&
        (r.refout == result.refout) && (r.init == result.init) && (r.xorout == result.xorout))
    {
      continue;
    }

    known_results.append(result);
  }
}


QList<QByteArray>
CrcSolver::removeFirstTwoSameSizeData(QList<QByteArray>& sorted_data_list) const
{
  QList<QByteArray> list;

  for (int i = 1; i < sorted_data_list.size(); i++)
  {
    if (sorted_data_list[i - 1].size() == sorted_data_list[i].size())
    {
      list = sorted_data_list.mid(i - 1, 2);
      sorted_data_list.removeAt(i - 1);
      sorted_data_list.removeAt(i);
      break;
    }
  }

  return list;
}


QByteArray
CrcSolver::removeFirstDiffSizeData(QList<QByteArray> &sorted_data_list) const
{
  for (int i = 1; i < sorted_data_list.size(); i++)
  {
    if (sorted_data_list[i - 1].size() != sorted_data_list[i].size())
    {
      auto res = sorted_data_list[i - 1];

      sorted_data_list.removeAt(i - 1);
      return res;
    }
  }

  return sorted_data_list.first();
}
