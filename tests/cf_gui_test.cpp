// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

// Headless integration test of the CRC finder tab: drives the real MainWindow
// (offscreen) through searches, pause/resume, stop and restart.
//
// Build: cmake --build <build-dir> --target cf_gui_test
// Run:   QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=$(mktemp -d) <build-dir>/bin/cf_gui_test

#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

#include "crc_reveng.h"
#include "mainwindow.h"

static int g_failures = 0;

#define CHECK(cond, ...)                                      \
  do {                                                        \
    if (!(cond)) {                                            \
      g_failures++;                                           \
      std::printf("FAIL %s:%d: ", __FILE__, __LINE__);        \
      std::printf(__VA_ARGS__);                               \
      std::printf("\n");                                      \
    }                                                         \
  } while (0)

namespace
{
template<class T>
T*
child(QObject* root, const char* name)
{
  auto w = root->findChild<T*>(name);

  if (!w)
  {
    std::printf("missing widget %s\n", name);
    std::exit(2);
  }

  return w;
}


struct Finished
{
  bool got = false;
  int  found = 0;
  bool stopped = false;
};


Finished
waitFinished(MainWindow& w, int timeout_ms)
{
  Finished f;
  QEventLoop loop;
  QTimer timer;

  timer.setSingleShot(true);

  auto c = QObject::connect(&w, &MainWindow::cfSearchFinishedSig, &loop, [&](int found, bool stopped) {
      f.got = true;
      f.found = found;
      f.stopped = stopped;
      loop.quit();
    });

  QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
  timer.start(timeout_ms);
  loop.exec();
  QObject::disconnect(c);
  return f;
}


void
spin(int ms)
{
  QEventLoop loop;

  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}


void
closeMessageBoxes()
{
  for (auto* tl : QApplication::topLevelWidgets())
  {
    if (auto* mb = qobject_cast<QMessageBox*>(tl); mb && mb->isVisible())
    {
      mb->close();
    }
  }
}


// text of the (non-modal) "search finished" message box, if shown
QString
finishedMessage()
{
  for (auto* tl : QApplication::topLevelWidgets())
  {
    if (auto* mb = qobject_cast<QMessageBox*>(tl); mb && mb->isVisible() &&
        (mb->objectName() == "cfSearchFinishedMessageBox"))
    {
      return mb->text();
    }
  }

  return {};
}


// answer the next modal question box with "Yes"
void
autoConfirmSoon()
{
  QTimer::singleShot(200, []() {
      for (auto* tl : QApplication::topLevelWidgets())
      {
        if (auto* mb = qobject_cast<QMessageBox*>(tl); mb && mb->isVisible() && mb->button(QMessageBox::Yes))
        {
          mb->button(QMessageBox::Yes)->click();
        }
      }
    });
}


void
setInputs(MainWindow& w, const QString& data, const QString& width, const QString& start, const QString& end,
          const QString& byte_order = "Big-endian")
{
  auto order = child<QComboBox>(&w, "cfByteOrderComboBox");

  order->setCurrentIndex(order->findText(byte_order));

  auto combo = child<QComboBox>(&w, "cfWidthValueComboBox");

  combo->setCurrentIndex(combo->findText(width));   // resets the poly range fields
  child<QPlainTextEdit>(&w, "cfInputData")->setPlainText(data);
  child<QLineEdit>(&w, "cfPolyStartValueLineEdit")->setText(start);
  child<QLineEdit>(&w, "cfPolyEndValueLineEdit")->setText(end);
}


struct Shown
{
  QString width, poly, init, xorout, refin, refout, check, byteOrder;
};


Shown
shownResult(MainWindow& w, int index)
{
  child<QComboBox>(&w, "cfResultComboBox")->setCurrentIndex(index);

  auto text = [&](const char* name) {
      return child<QLineEdit>(&w, name)->text();
    };

  return { text("cfResultWidthValueLineEdit"), text("cfResultPolyValueLineEdit"),
           text("cfResultInitValueLineEdit"), text("cfResultXorOutValueLineEdit"),
           text("cfResultRefinValueLineEdit"), text("cfResultRefoutValueLineEdit"),
           text("cfResultCheckValueLineEdit"), text("cfResultByteOrderValueLineEdit") };
}


bool
hasResult(MainWindow& w, const Shown& want)
{
  auto combo = child<QComboBox>(&w, "cfResultComboBox");

  for (int i = 0; i < combo->count(); i++)
  {
    Shown s = shownResult(w, i);

    std::printf("    result %d: %s  [w=%s poly=%s init=%s xorout=%s refin=%s refout=%s check=%s order=%s]\n", i,
                combo->itemText(i).toStdString().c_str(), s.width.toStdString().c_str(),
                s.poly.toStdString().c_str(), s.init.toStdString().c_str(), s.xorout.toStdString().c_str(),
                s.refin.toStdString().c_str(), s.refout.toStdString().c_str(), s.check.toStdString().c_str(),
                s.byteOrder.toStdString().c_str());

    if ((s.width == want.width) && (s.poly == want.poly) && (s.init == want.init) && (s.xorout == want.xorout) &&
        (s.refin == want.refin) && (s.refout == want.refout) && (want.check.isEmpty() || (s.check == want.check)) &&
        (want.byteOrder.isEmpty() || (s.byteOrder == want.byteOrder)))
    {
      return true;
    }
  }

  return false;
}


QString
startText(MainWindow& w)
{
  return child<QPushButton>(&w, "cfStartPushButton")->text();
}


void
clickStart(MainWindow& w)
{
  child<QPushButton>(&w, "cfStartPushButton")->click();
}


const char* kCrc32cData =
  "313233343536373839E3069283\n3132333435363738309BB4494F\n"
  "31323334353637383930F3DBD4FE\n313233343536373839303930AB724EB4\n";

const char* kGsmData =
  "31323368AD\n3132333435AB93\n313233343536373839CE3C\n323334353637383931FE21\n31323334353637384131A3\n";


// CRC-16/ARC values stored little-endian after the data (as in G. Ewing's
// essay); two same-length pairs plus a third length
QString
littleEndianArcData()
{
  crcreveng::Model arc{ 16, 0x8005, 0, 0, true, true };
  QString out;

  for (const char* msg : { "header-0001", "header-0002", "schema block A", "schema block B", "x" })
  {
    auto d = reinterpret_cast<const uint8_t*>(msg);
    std::size_t n = std::strlen(msg);
    uint64_t crc = crcreveng::computeCrc(arc, d, n);
    QByteArray bytes(msg, int(n));

    bytes.append(char(crc & 0xFF));          // low byte first
    bytes.append(char((crc >> 8) & 0xFF));
    out += QString::fromLatin1(bytes.toHex()) + "\n";
  }

  return out;
}


// two long same-length messages: the factoring takes a few seconds
QString
longCrc32Data()
{
  std::mt19937_64 rng(5);
  crcreveng::Model m{ 32, 0x04C11DB7, 0xFFFFFFFF, 0xFFFFFFFF, true, true };
  QString out;

  for (int k = 0; k < 2; k++)
  {
    std::vector<uint8_t> d(32768);

    for (auto& b : d)
    {
      b = uint8_t(rng());
    }

    uint64_t crc = crcreveng::computeCrc(m, d.data(), d.size());
    QByteArray bytes(reinterpret_cast<const char*>(d.data()), int(d.size()));

    out += QString::fromLatin1(bytes.toHex()) + QString("%1\n").arg(crc, 8, 16, QChar('0'));
  }

  return out;
}
} // namespace


int
main(int argc, char* argv[])
{
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
  {
    qputenv("QT_QPA_PLATFORM", "offscreen");
  }

  QApplication app(argc, argv);

  qRegisterMetaType<CrcSolverState>("SolverState");
  qRegisterMetaType<CrcInputParams>("CrcInputParams");

  MainWindow w;

  w.show();

  // Exercise the actual Qt worker thread and queued result signal.
  {
    auto presets = child<QComboBox>(&w, "algorithmsComboBox");
    CHECK(presets->count() == 111, "unexpected preset count");
    presets->setCurrentText("CRC-32/ISO-HDLC");
    auto output = child<QLineEdit>(&w, "ccResultLineEdit");
    child<QPushButton>(&w, "ccCalculatePushButton")->click();
    QElapsedTimer wait;
    wait.start();
    while (output->text().isEmpty() && wait.elapsed() < 5000)
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    CHECK(output->text() == "CBF43926", "unexpected CRC-32 result: %s", qPrintable(output->text()));
    child<QPushButton>(&w, "ccResetPushButton")->click();
    CHECK(output->text().isEmpty() && presets->currentIndex() == 0, "calculator reset failed");
  }

  // 1. CRC-32C over the full 32-bit range
  {
    std::printf("[1] CRC-32C, full 32-bit range\n");
    setInputs(w, kCrc32cData, "32", "1", "FFFFFFFF");
    clickStart(w);
    CHECK(startText(w) == "Pause", "button should read Pause while searching, got %s",
          startText(w).toStdString().c_str());

    auto f = waitFinished(w, 60000);

    CHECK(f.got && !f.stopped && (f.found >= 1), "CRC-32C search did not finish with results");
    CHECK(startText(w) == "Start", "button should read Start after the search");
    CHECK(hasResult(w, { "32", "1EDC6F41", "FFFFFFFF", "FFFFFFFF", "True", "True", "E3069283" }),
          "CRC-32C result not shown");

    QString msg = finishedMessage();

    CHECK(msg.contains("Found"), "completion message missing");
    CHECK(!msg.contains("Note:"), "no hints expected for well-determined data, got: %s", msg.toStdString().c_str());
    closeMessageBoxes();
  }

  // 2. hex poly range with letters, and no leftover data from search 1
  {
    std::printf("[2] CRC-16/GSM, poly range 0FFF..1FFF\n");
    setInputs(w, kGsmData, "16", "0FFF", "1FFF");
    clickStart(w);

    auto f = waitFinished(w, 60000);

    CHECK(f.got && (f.found >= 1), "GSM search did not finish with results");
    CHECK(child<QLineEdit>(&w, "cfPolyStartValueLineEdit")->text() == "FFF", "poly start was not kept as hex");
    CHECK(child<QLineEdit>(&w, "cfPolyEndValueLineEdit")->text() == "1FFF", "poly end was not kept as hex");
    CHECK(hasResult(w, { "16", "1021", "0", "FFFF", "False", "False", "CE3C" }), "CRC-16/GSM result not shown");
    closeMessageBoxes();
  }

  // 3. pause + resume right after starting (solvers may already be done),
  //    then a further search must still run normally
  {
    std::printf("[3] pause/resume race, then restart\n");
    setInputs(w, kCrc32cData, "32", "1", "FFFFFFFF");
    clickStart(w);
    clickStart(w);
    CHECK(startText(w) == "Resume", "button should read Resume when paused");
    clickStart(w);
    CHECK(startText(w) == "Pause", "button should read Pause after resume");

    auto f = waitFinished(w, 60000);

    CHECK(f.got && (f.found >= 1), "search after pause/resume did not finish with results");
    closeMessageBoxes();

    setInputs(w, kGsmData, "16", "1", "FFFF");
    clickStart(w);
    f = waitFinished(w, 60000);
    CHECK(f.got && (f.found >= 1), "search after a pause/resume cycle hung or failed");
    closeMessageBoxes();
  }

  QString long_data = longCrc32Data();

  // 4. a paused long search must not progress; resuming completes it
  {
    std::printf("[4] pause holds a long search, resume completes it\n");
    setInputs(w, long_data, "32", "1", "FFFFFFFF");

    QElapsedTimer t;

    t.start();
    clickStart(w);
    spin(300);
    clickStart(w);   // pause
    CHECK(startText(w) == "Resume", "button should read Resume");

    auto f = waitFinished(w, 12000);

    CHECK(!f.got, "search finished while paused");
    clickStart(w);   // resume
    f = waitFinished(w, 120000);
    CHECK(f.got && !f.stopped && (f.found >= 1), "long search did not complete after resume");
    CHECK(hasResult(w, { "32", "4C11DB7", "FFFFFFFF", "FFFFFFFF", "True", "True", "CBF43926" }),
          "CRC-32 result not shown for long data");

    // the catalogue algorithm is listed before coincidental matches
    CHECK(child<QComboBox>(&w, "cfResultComboBox")->itemText(0) == "CRC-32/ISO-HDLC",
          "catalogue match should be listed first, got %s",
          child<QComboBox>(&w, "cfResultComboBox")->itemText(0).toStdString().c_str());

    // one same-length pair: the message explains the ambiguity
    QString msg = finishedMessage();

    std::printf("    message: %s\n", msg.toStdString().c_str());
    CHECK(msg.contains("coincidental") && msg.contains("same length"), "ambiguity hints missing");
    std::printf("    total %.1f s (including 12 s paused)\n", t.elapsed() / 1000.0);
    closeMessageBoxes();
  }

  // 5. stop a long search from the progress dialog, then search again
  {
    std::printf("[5] stop from the progress dialog, then restart\n");
    setInputs(w, long_data, "32", "1", "FFFFFFFF");
    clickStart(w);
    spin(700);

    QElapsedTimer t;

    t.start();
    autoConfirmSoon();

    auto stop = qApp->findChild<QPushButton*>("wipStopPushButton");

    for (auto* tl : QApplication::topLevelWidgets())
    {
      if (!stop)
      {
        stop = tl->findChild<QPushButton*>("wipStopPushButton");
      }
    }

    CHECK(stop != nullptr, "progress dialog stop button not found");

    if (stop)
    {
      stop->click();
    }

    auto f = waitFinished(w, 15000);

    CHECK(f.got && f.stopped, "stop did not end the search");
    CHECK(startText(w) == "Start", "button should read Start after stop");
    std::printf("    stopped %.2f s after the request\n", t.elapsed() / 1000.0);
    closeMessageBoxes();

    setInputs(w, kGsmData, "16", "1", "FFFF");
    clickStart(w);
    f = waitFinished(w, 60000);
    CHECK(f.got && !f.stopped && (f.found >= 1), "search after stop failed");
    closeMessageBoxes();
  }

  // 6. CRC byte order option
  {
    std::printf("[6] CRC stored little-endian\n");

    Shown arc_le{ "16", "8005", "0", "0", "True", "True", "BB3D", "Little-endian" };
    QString data = littleEndianArcData();

    setInputs(w, data, "16", "1", "FFFF", "Little-endian");
    clickStart(w);

    auto f = waitFinished(w, 60000);

    CHECK(f.got && (f.found >= 1), "little-endian search failed");
    CHECK(hasResult(w, arc_le), "CRC-16/ARC not found with little-endian byte order");
    closeMessageBoxes();

    std::printf("    try both:\n");
    setInputs(w, data, "16", "1", "FFFF", "Try both");
    clickStart(w);
    f = waitFinished(w, 60000);
    CHECK(f.got && (f.found >= 1), "try-both search failed");
    CHECK(hasResult(w, arc_le), "CRC-16/ARC (little-endian) not found when trying both orders");

    auto combo = child<QComboBox>(&w, "cfResultComboBox");
    bool tagged = false;

    for (int i = 0; i < combo->count(); i++)
    {
      tagged = tagged || combo->itemText(i).contains("little-endian");
    }

    CHECK(tagged, "little-endian results should be tagged when both orders are searched");
    closeMessageBoxes();

    std::printf("    big-endian only:\n");
    setInputs(w, data, "16", "1", "FFFF", "Big-endian");
    clickStart(w);
    f = waitFinished(w, 60000);
    CHECK(f.got, "big-endian search failed");
    CHECK(!hasResult(w, { "16", "8005", "0", "0", "True", "True", "BB3D", "" }),
          "CRC-16/ARC must not match when the CRC is read big-endian");
    closeMessageBoxes();
  }

  if (g_failures)
  {
    std::printf("%d GUI FAILURE(S)\n", g_failures);
    return 1;
  }

  std::printf("ALL GUI TESTS PASSED\n");
  return 0;
}
