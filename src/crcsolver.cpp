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
#include "crc_reveng.h"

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


namespace
{
// Samples with the CRC read from the last ceil(width/8) bytes in the given
// byte order. Returns false if some value has bits above the CRC width
// (possible when width is not a multiple of 8): that order cannot be right.
bool
buildSamples(const QList<QByteArray>&        data_list,
             const int                       width,
             const bool                      little_endian,
             std::vector<crcreveng::Sample>& samples)
{
  int crc_bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  quint64 mask = crcreveng::widthMask(width);

  samples.clear();

  for (const auto& full : data_list)
  {
    if (full.size() <= crc_bytes)
    {
      continue;
    }

    auto bytes = reinterpret_cast<const uint8_t*>(full.constData());
    std::size_t data_len = std::size_t(full.size() - crc_bytes);
    crcreveng::Sample sample;
    quint64 crc = 0;

    for (int i = 0; i < crc_bytes; i++)
    {
      int idx = little_endian ? (crc_bytes - 1 - i) : i;   // most significant first

      crc = (crc << 8) | bytes[data_len + std::size_t(idx)];
    }

    if (crc & ~mask)
    {
      return false;
    }

    sample.data.assign(bytes, bytes + data_len);
    sample.crc = crc;
    samples.push_back(std::move(sample));
  }

  return !samples.empty();
}


// Use the catalogue entry (name and canonical init/xorout) when an
// equivalent predefined algorithm reproduces every sample.
CrcInputParams
makeResultParams(const crcreveng::Model& model, const std::vector<crcreveng::Sample>& samples)
{
  for (const auto& algm : constants::kPredefinedCrcAlgorithms)
  {
    if ((algm.width != model.width) || (algm.poly_h != 0) || (algm.poly != model.poly) ||
        (algm.refin != model.refin) || (algm.refout != model.refout) || (algm.init_h != 0) || (algm.xorout_h != 0))
    {
      continue;
    }

    crcreveng::Model known{ model.width, algm.poly, algm.init, algm.xorout, algm.refin, algm.refout };
    bool all_match = true;

    for (const auto& s : samples)
    {
      if (crcreveng::computeCrc(known, s.data.data(), s.data.size()) != s.crc)
      {
        all_match = false;
        break;
      }
    }

    if (all_match)
    {
      return algm;
    }
  }

  static const QByteArray kCheckStr("123456789");
  int nibbles = (model.width + 3) / 4;
  CrcInputParams param{};

  param.width = quint8(model.width);
  param.refin = model.refin;
  param.refout = model.refout;
  param.poly = model.poly;
  param.init = model.init;
  param.xorout = model.xorout;
  param.check = crcreveng::computeCrc(model,
                                      reinterpret_cast<const uint8_t*>(kCheckStr.constData()),
                                      std::size_t(kCheckStr.size()));
  param.checkstr = QString::fromLatin1(kCheckStr);
  param.name = QString("CRC-%1 poly=%2 init=%3 xorout=%4 refin=%5 refout=%6")
                 .arg(model.width)
                 .arg(model.poly, nibbles, 16, QChar('0'))
                 .arg(model.init, nibbles, 16, QChar('0'))
                 .arg(model.xorout, nibbles, 16, QChar('0'))
                 .arg(model.refin ? "T" : "F")
                 .arg(model.refout ? "T" : "F")
                 .toUpper()
                 .replace("POLY", "poly")
                 .replace("INIT", "init")
                 .replace("XOROUT", "xorout")
                 .replace("REFIN", "refin")
                 .replace("REFOUT", "refout");
  return param;
}
} // namespace


void
CrcSolver::crcPolySearch(const CrcSearchParam& search_param)
{
  auto id = int(tag_ & 0xFF);
  auto total_solvers = int(tag_ >> 8);

  if (myId_ != id)
  {
    return;
  }

  // a new search always starts from scratch, whatever state a previous one left
  state_ = CrcSolverState::kSTATE_WORKING;

  const QString search_op_name = tr("Searching for CRC models ...");
  const QString plan_op_name = tr("Analyzing data (factoring polynomials) ...");
  int found = 0;
  QString elapsed_time_str = "00:00:00";
  QString total_time_str = "00:00:00";
  QString remain_time_str = "00:00:00";
  QElapsedTimer elapsed_timer;
  QElapsedTimer refresh_timer;

  elapsed_timer.start();
  refresh_timer.start();

  auto finish = [&]() {
      if (myId_ == 0)
      {
        total_time_str = utils::secondsToDhms(quint64(elapsed_timer.elapsed()) / 1000);
        emit updateMainWindowStatusBarMsgSig(tr("Search for CRC models completed"), 0);
        emit updateWipGuiInfoSig(search_op_name, QString(tr("Found %1 matching CRC model(s)")).arg(found), 100.0f,
                                 total_time_str, "00:00:00", total_time_str, CrcSolverState::kSTATE_READY);
      }

      state_ = CrcSolverState::kSTATE_READY;
      emit cfSearchPolyCompletedSig();
    };

  // one sample set per byte order to search: [0] big-endian, [1] little-endian
  std::vector<crcreveng::Sample> samples[2];
  bool active[2] = { false, false };
  int crc_bytes = (search_param.width + CHAR_BIT - 1) / CHAR_BIT;

  for (int order = 0; order <= 1; order++)
  {
    bool wanted = (search_param.byteOrder == CrcByteOrder::Both) ||
                  (search_param.byteOrder == (order ? CrcByteOrder::LittleEndian : CrcByteOrder::BigEndian));

    // a 1-byte CRC reads the same either way: search it once, labelled as asked
    if ((crc_bytes == 1) && (search_param.byteOrder == CrcByteOrder::Both) && (order == 1))
    {
      wanted = false;
    }

    active[order] = wanted && buildSamples(search_param.data, search_param.width, order == 1, samples[order]);
  }

  if (!active[0] && !active[1])
  {
    finish();
    return;
  }

  auto should_stop = [&]() {
      QCoreApplication::processEvents();   // delivers pause/resume requests

      while (state_ == CrcSolverState::kSTATE_PAUSED)
      {
        if (QThread::currentThread()->isInterruptionRequested())
        {
          return true;
        }

        if (myId_ == 0)
        {
          emit updateMainWindowStatusBarMsgSig(tr("The search process is paused"), 0);
        }

        QThread::msleep(100);
        QCoreApplication::processEvents();
      }

      return QThread::currentThread()->isInterruptionRequested() || (state_ != CrcSolverState::kSTATE_WORKING);
    };

  auto make_progress = [&](const QString& op_name) {
      return [&, op_name](double fraction) {
          if ((myId_ != 0) || (refresh_timer.elapsed() < 1000) || (fraction <= 0.0))
          {
            return;
          }

          qint64 elapsed_ms = elapsed_timer.elapsed();
          auto duration_ms = qint64(double(elapsed_ms) / fraction);

          elapsed_time_str = utils::secondsToDhms(quint64(elapsed_ms) / 1000);
          total_time_str = utils::secondsToDhms(quint64(duration_ms) / 1000);
          remain_time_str = utils::secondsToDhms(quint64(duration_ms - elapsed_ms) / 1000);

          emit updateMainWindowStatusBarMsgSig(QString("%1 %2% completed").arg(op_name).arg(fraction * 100, 0, 'f', 2),
                                               0);
          emit updateWipGuiInfoSig(op_name, QString(tr("Found %1 matching CRC model(s)")).arg(found),
                                   float(fraction * 100), elapsed_time_str, remain_time_str, total_time_str,
                                   CrcSolverState::kSTATE_WORKING);
          refresh_timer.restart();
        };
    };

  // 1. factoring, done once over the whole range and shared by all solvers
  auto shared = search_param.shared;
  bool plan_ready = false;

  if (!shared || (myId_ == 0))
  {
    if (!shared)
    {
      shared = std::make_shared<CrcSearchShared>();
    }

    if (myId_ == 0)
    {
      emit updateWipGuiInfoSig(plan_op_name, QString(), 0.0f, "00:00:00", "00:00:00", "00:00:00",
                               CrcSolverState::kSTATE_WORKING);
    }

    crcreveng::Candidates candidates[2];
    bool complete = true;
    int plans = int(active[0]) + int(active[1]);
    int planned = 0;

    for (int order = 0; (order <= 1) && complete; order++)
    {
      if (!active[order])
      {
        continue;
      }

      crcreveng::SearchOptions plan_options;
      auto progress = make_progress(plan_op_name);

      plan_options.width = search_param.width;
      plan_options.polyStart = search_param.polystart;
      plan_options.polyEnd = search_param.polyend;
      plan_options.shouldStop = should_stop;
      plan_options.progress = [&, progress](double fraction) {
          progress((planned + fraction) / plans);
        };

      candidates[order] = crcreveng::findCandidates(samples[order], plan_options);
      complete = candidates[order].complete;
      planned++;
    }

    QMutexLocker lock(&shared->mutex);

    shared->candidates[0] = std::move(candidates[0]);
    shared->candidates[1] = std::move(candidates[1]);
    shared->done = complete;
    shared->aborted = !shared->done;
    plan_ready = shared->done;
    shared->ready.wakeAll();
  }
  else
  {
    QMutexLocker lock(&shared->mutex);

    while (!shared->done && !shared->aborted && !QThread::currentThread()->isInterruptionRequested())
    {
      shared->ready.wait(&shared->mutex, 200);
    }

    plan_ready = shared->done;
  }

  if (!plan_ready)
  {
    finish();
    return;
  }

  // 2. evaluate the candidates / scan within this solver's slice of the range
  quint64 my_start_poly = 0;
  quint64 my_end_poly = 0;

  calculateMyRange(search_param.polystart, search_param.polyend, id, total_solvers, my_start_poly, my_end_poly);

  // an empty slice is reported as (0, 0); a single-poly slice has start == end
  if (((my_start_poly == 0) && (my_end_poly == 0)) || (my_end_poly < my_start_poly))
  {
    finish();
    return;
  }

  crcreveng::SearchOptions options;

  options.width = search_param.width;
  options.polyStart = my_start_poly;
  options.polyEnd = my_end_poly;
  options.shouldStop = should_stop;
  options.progress = make_progress(search_op_name);

  // candidates are immutable once done is set, so no lock is needed here
  for (int order = 0; order <= 1; order++)
  {
    if (!active[order])
    {
      continue;
    }

    bool little_endian = (order == 1) || ((crc_bytes == 1) && (search_param.byteOrder == CrcByteOrder::LittleEndian));

    crcreveng::search(samples[order], options, [&](const crcreveng::Model& model) {
        auto param = makeResultParams(model, samples[order]);

        found++;
        LOG_INFO("found CRC model: %s (%s CRC)", param.name.toStdString().c_str(),
                 little_endian ? "little-endian" : "big-endian");
        emit cfSearchPolyNewPolySig(param, little_endian);
      }, &shared->candidates[order]);
  }

  finish();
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
  // a request can arrive after this solver finished its slice (or before the
  // next search starts): an idle solver must stay ready
  if ((state_ != CrcSolverState::kSTATE_WORKING) && (state_ != CrcSolverState::kSTATE_PAUSED))
  {
    return;
  }

  state_ = paused ? CrcSolverState::kSTATE_PAUSED : CrcSolverState::kSTATE_WORKING;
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
