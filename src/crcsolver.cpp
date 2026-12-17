// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <QCoreApplication>
#include <cctype>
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
#include "common_defs.h"
#include "crc_reveng.h"

using uint128_t = boost::multiprecision::uint128_t;

void
CrcSolver::setupCrcModel(const CrcInputParams& input_param)
{
  model_ = {};
  modelName_ = input_param.name;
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
} // CrcSolver::setupCrcModel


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


void
CrcSolver::on_crcCalculateThreadStarted()
{
  startCrcCalculation(inputFilename_, inputDatatype_, inputData_, inputFlag_);

  emit crcCalThreadFinishedSig();
}


void
CrcSolver::startCrcCalculation(const QString &    file_name,
                               const CrcDataType  file_type,
                               const QByteArray & bytes,
                               const std::size_t  flag)
{
  std::size_t processed = 0;
  const bool file = flag & constants::kFlagInputFromFile;
  const auto size = file ? QFileInfo(file_name).size() : bytes.size();
  auto result = file ? calculateFile(file_name, file_type, processed) : calcCrc128(bytes, processed);
  emit ccCalculateDoneSig(result.value_or(0), size, processed, !result.has_value());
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
        emit cfSearchPolyNewPolySig(param, little_endian);
      }, &shared->candidates[order]);
  }

  finish();
} // CrcSolver::crcPolySearch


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

// process_model transforms the parameters in place. Keep the original
// definition intact for subsequent calculations and source generation.
uint128_t
CrcSolver::calcCrc128(const QByteArray& bytes, std::size_t& processed)
{
  model_t model = model_;
  ::process_model(&model);
  processed = static_cast<std::size_t>(bytes.size());
  if (model.width <= 64)
  {
    ::crc_table_bytewise(&model);
    ::crc_table_wordwise(&model, QSysInfo::ByteOrder == QSysInfo::LittleEndian, WORDBITS);
    return ::crc_wordwise(&model, model.init, bytes.constData(), processed);
  }

  uint128_t table[256];
  crc_table_bytewise128(&model, table);
  return crc_bytewise128(&model, utils::compose128(model.init_hi, model.init), bytes.constData(), processed, table);
}


std::optional<uint128_t>
CrcSolver::calculateFile(const QString& path, CrcDataType type, std::size_t& processed)
{
  QFile input(path);
  if (!input.open(QIODevice::ReadOnly))
  {
    emit openFileReadFailedSig(path, input.errorString(), {});
    return std::nullopt;
  }

  model_t model = model_;
  ::process_model(&model);
  uint128_t crc = utils::compose128(model.init_hi, model.init);
  uint128_t table[256];
  if (model.width <= 64)
  {
    ::crc_table_bytewise(&model);
    ::crc_table_wordwise(&model, QSysInfo::ByteOrder == QSysInfo::LittleEndian, WORDBITS);
  }
  else
  {
    crc_table_bytewise128(&model, table);
  }

  const qint64 size = input.size();
  int high = -1;
  int progress = 0;
  while (input.pos() < size)
  {
    if (QThread::currentThread()->isInterruptionRequested())
    {
      return std::nullopt;
    }

    auto bytes = input.read(std::min<qint64>(constants::kOneMegaBytes, size - input.pos()));
    if (bytes.isEmpty())
    {
      emit openFileReadFailedSig(path, input.errorString(), tr("Unexpected end of file"));
      return std::nullopt;
    }

    if (type == CrcDataType::kDATATYPE_HEX_STRING)
    {
      // A pair of hex digits can straddle the read boundary.
      qsizetype count = 0;
      for (char ch : bytes)
      {
        if (ch == ' ' || ch == '\r' || ch == '\n' || ch == '\t' || ch == ',')
          continue;
        const int digit = (ch >= '0' && ch <= '9') ? ch - '0' : (ch | 32) - 'a' + 10;
        if (!std::isxdigit(static_cast<unsigned char>(ch)))
        {
          emit openFileReadFailedSig(path, tr("Invalid hexadecimal character"), {});
          return std::nullopt;
        }
        if (high < 0)
          high = digit;
        else
        {
          bytes[count++] = char((high << 4) | digit);
          high = -1;
        }
      }
      bytes.truncate(count);
    }

    if (model.width <= 64)
      crc = ::crc_wordwise(&model, static_cast<word_t>(crc), bytes.constData(), bytes.size());
    else
      crc = crc_bytewise128(&model, crc, bytes.constData(), bytes.size(), table);
    processed += bytes.size();

    const int percent = int(input.pos() * 100.0 / size);
    if (percent > progress)
    {
      emit updateProcessedBytesSig(input.pos(), size);
      progress = percent;
    }
  }
  if (high >= 0)
  {
    emit openFileReadFailedSig(path, tr("Incomplete hexadecimal byte"), {});
    return std::nullopt;
  }
  return crc;
}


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
  if (model_.width < 2 || model_.width > 64 || !(model_.poly & 1) ||
      !QRegularExpression("^[a-zA-Z_][a-zA-Z_0-9]*$").match(name).hasMatch())
    return false;

  using File = std::unique_ptr<FILE, int (*)(FILE*)>;
  auto open = [&](const QString& suffix) {
    const auto path = QDir(dir_name).filePath(name + suffix);
    File file(std::fopen(QFile::encodeName(path).constData(), "w"), std::fclose);
    if (!file)
      emit openFileWriteFailedSig(path, QString::fromLocal8Bit(strerror(errno)), {});
    return file;
  };
  auto source = open(".c");
  if (!source) return false;
  auto header = open(".h");
  if (!header) return false;
  auto test = open("_test.c");
  if (!test) return false;

  auto algorithm = name.toLatin1();
  generateTestFile(test.get(), algorithm.data(), &model_);
  model_t model = model_;
  ::process_model(&model);
  ::crc_table_combine(&model);
  ::crc_table_bytewise(&model);
  if (::crc_gen(&model, algorithm.data(), QSysInfo::ByteOrder == QSysInfo::LittleEndian,
                WORDBITS, header.get(), source.get()) != 0)
    return false;
  for (auto file : {source.get(), header.get(), test.get()})
  {
    if (std::fflush(file) != 0 || std::ferror(file))
    {
      emit openFileWriteFailedSig(dir_name, tr("Could not write generated code"), {});
      return false;
    }
  }
  return true;
}


uint128_t
CrcSolver::calculateCheck()
{
  word_t crc_hi, crc;
  unsigned char const str[] = "123456789";
  model_t model = model_;
  ::process_model(&model);
  ::crc_bitwise_dbl(&model, &crc_hi, &crc, nullptr, 0);
  ::crc_bitwise_dbl(&model, &crc_hi, &crc, str, 9);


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
        "    if (%s_bit(blot, \"123456789\", 9) != 0x%jX )\n"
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
        "        %s_byte(blot, \"123456789\", 9) != 0x%jX ||\n"
        "        %s_byte(blot, data + 1, sizeof(data) - 1) != crc)\n"
        "        fputs(\"byte-wise mismatch for %s\\n\", stderr), err++;\n",
            name, name, model->check, name, name);

    // Write test code for word-wise function.
    fprintf(testfile,
        "    if (%s_word(0, NULL, 0) != init ||\n"
        "        %s_word(blot, \"123456789\", 9) != 0x%jX ||\n"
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
        "    return err != 0;\n"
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
  // Polynomial zero is excluded. Avoid incrementing UINT64_MAX when
  // the last polynomial belongs to a worker before the last one.
  const quint64 count = end - start + 1;
  const quint64 chunk = count / total;
  const quint64 extra = count % total;
  const quint64 index = id;
  const quint64 size = chunk + (index < extra);
  my_start_poly = size ? start + chunk * index + std::min(index, extra) : 0;
  my_end_poly = size ? my_start_poly + (size - 1) : 0;
}


void
CrcSolver::setInputFilename(const QString inputFilename)
{
  inputFilename_ = inputFilename;
}


void
CrcSolver::setInputDatatype(const CrcDataType& inputDatatype)
{
  inputDatatype_ = inputDatatype;
}


void
CrcSolver::setInputData(const QByteArray& inputData)
{
  inputData_ = inputData;
}


void
CrcSolver::setInputFlag(const std::size_t& inputFlag)
{
  inputFlag_ = inputFlag;
}


void
CrcSolver::setTag(quint64 newTag)
{
  tag_ = newTag;
}


void
CrcSolver::setCrcSearchParam(const CrcSearchParam &newCrcSearchParam)
{
  crcSearchParam_ = newCrcSearchParam;
}
