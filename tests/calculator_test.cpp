// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "constants.h"
#include "crc_utils.h"
#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #condition); return 1; \
  } } while (false)

int main(int argc, char **argv)
{
  QCoreApplication app(argc, argv);
  QTemporaryDir dir;
  CHECK(dir.isValid());
  CrcSolver solver;
  std::size_t processed = 0;
  for (const auto& model : constants::kPredefinedCrcAlgorithms)
  {
    const auto check = utils::compose128(model.check_h, model.check);
    const auto poly = utils::compose128(model.poly_h, model.poly);
    const auto reversed = utils::polyNormal2Reversed128(poly, model.width);
    CHECK(utils::polyReversed2Normal128(reversed, model.width) == poly);
    solver.setupCrcModel(model);
    CHECK(solver.calculateCheck() == check);
    for (int repeat = 0; repeat < 2; ++repeat)
    {
      CHECK(solver.calcCrc128(model.checkstr.toLatin1(), processed) == check);
      CHECK(processed == 9);
    }
  }
  // Execute the generated combination routine too. A missing table used
  // to leave the generated self-test in an infinite loop.
  if (argc == 2)
  {
    for (const auto& model : constants::kPredefinedCrcAlgorithms)
    {
      if (model.name != "CRC-3/GSM" && model.name != "CRC-32/ISO-HDLC" && model.name != "CRC-64/XZ")
        continue;
      solver.setupCrcModel(model);
      CHECK(solver.generateSourceCodeToFile(dir.path(), "model"));
      QProcess process;
      process.setWorkingDirectory(dir.path());
      process.setProcessChannelMode(QProcess::ForwardedChannels);
      process.start(QString::fromLocal8Bit(argv[1]), {"model.c", "model_test.c", "-o", "check"});
      CHECK(process.waitForFinished(30000) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0);
      process.start(dir.filePath("check"), {});
      CHECK(process.waitForFinished(5000) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0);
    }
  }
  CHECK(utils::polyReversed2Normal128(0, 32) == 0);
  CHECK(utils::polyReversed2Normal128(1, 8) == 128);

  int completed = 0;
  int errors = 0;
  bool cancelled = false;
  CrcSolver::uint128_t result;
  QObject::connect(&solver, &CrcSolver::ccCalculateDoneSig,
                   [&](const auto& value, std::size_t, std::size_t count, bool stopped) {
                     ++completed;
                     result = value;
                     processed = count;
                     cancelled = stopped;
                   });
  QObject::connect(&solver, &CrcSolver::openFileReadFailedSig, [&] { ++errors; });
  const auto hex = CrcDataType::kDATATYPE_HEX_STRING;
  const auto raw = CrcDataType::kDATATYPE_BINARY_DATA;
  auto run = [&](const QByteArray& data, CrcDataType type) {
    QFile file(dir.filePath("data"));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) return false;
    file.close();
    const int before = completed;
    solver.startCrcCalculation(file.fileName(), type, {}, constants::kFlagInputFromFile);
    return completed == before + 1;
  };

  const QByteArray bytes("123456789");
  const QByteArray split = QByteArray(constants::kOneMegaBytes - 1, ' ') + "31 32,33\n343536373839";
  for (const auto& model : constants::kPredefinedCrcAlgorithms)
  {
    if (model.name != "CRC-32/ISO-HDLC" && model.name != "CRC-82/DARC") continue;
    solver.setupCrcModel(model);
    const auto check = utils::compose128(model.check_h, model.check);
    CHECK(run(bytes, raw) && !cancelled && result == check && processed == 9);
    CHECK(run(split, hex) && !cancelled && result == check && processed == 9);
    const auto data = bytes.repeated(120000);
    const auto expected = solver.calcCrc128(data, processed);
    CHECK(run(data, raw) && !cancelled && result == expected && processed == std::size_t(data.size()));
    if (model.width == 32)
    {
      CHECK(run({}, raw) && result == 0 && processed == 0);
      CHECK(solver.generateSourceCodeToFile(dir.path(), "crc32"));
      CHECK(QFile::exists(dir.filePath("crc32_test.c")));
      CHECK(dir.isValid() && QDir(dir.path()).mkdir("blocked.h"));
      CHECK(!solver.generateSourceCodeToFile(dir.path(), "blocked"));
      CHECK(!solver.generateSourceCodeToFile(dir.path(), "../bad"));
    }
  }
  CHECK(completed == 7 && errors == 0);
  CHECK(run("AB C", hex) && cancelled && errors == 1);
  CHECK(run("AB GG", hex) && cancelled && errors == 2);
  return 0;
}
