// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Denali contributors

// Standalone tests for src/crc_reveng.{h,cpp}.
// Build: see tests/CMakeLists.txt (target reveng_test).

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <tuple>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "crc_reveng.h"

extern "C" {
#include "model.h"
#include "crc.h"
}

using namespace crcreveng;

static int g_failures = 0;

#define CHECK(cond, ...)                                       \
  do {                                                         \
    if (!(cond)) {                                             \
      g_failures++;                                            \
      std::printf("FAIL %s:%d: ", __FILE__, __LINE__);         \
      std::printf(__VA_ARGS__);                                \
      std::printf("\n");                                       \
    }                                                          \
  } while (0)


static std::vector<uint8_t>
fromHex(const std::string& s)
{
  std::vector<uint8_t> v;

  for (std::size_t i = 0; i + 1 < s.size(); i += 2)
  {
    v.push_back(uint8_t(std::stoul(s.substr(i, 2), nullptr, 16)));
  }

  return v;
}


// "data||crc" hex string with a big-endian CRC of ceil(width/8) bytes.
static Sample
sampleFromHex(const std::string& hex, int width)
{
  auto all = fromHex(hex);
  std::size_t nb = (width + 7) / 8;
  Sample s;

  s.data.assign(all.begin(), all.end() - nb);
  s.crc = 0;

  for (std::size_t i = all.size() - nb; i < all.size(); i++)
  {
    s.crc = (s.crc << 8) | all[i];
  }

  return s;
}


static bool
contains(const std::vector<Model>& v, const Model& m)
{
  for (const auto& x : v)
  {
    if (x == m)
    {
      return true;
    }
  }

  return false;
}


// Same algorithm: identical CRC on assorted messages of many lengths.
static bool
containsEquivalent(const std::vector<Model>& v, const Model& m)
{
  std::mt19937_64 rng(99);

  for (const auto& x : v)
  {
    if ((x.width != m.width) || (x.poly != m.poly) || (x.refin != m.refin) || (x.refout != m.refout))
    {
      continue;
    }

    bool same = true;

    for (int len = 0; len < 40 && same; len++)
    {
      std::vector<uint8_t> d(len);

      for (auto& b : d)
      {
        b = uint8_t(rng());
      }

      same = computeCrc(x, d.data(), d.size()) == computeCrc(m, d.data(), d.size());
    }

    if (same)
    {
      return true;
    }
  }

  return false;
}


static void
printModel(const char* tag, const Model& m)
{
  std::printf("  %s w=%d poly=0x%llX init=0x%llX xorout=0x%llX refin=%d refout=%d\n", tag, m.width,
              (unsigned long long)m.poly, (unsigned long long)m.init, (unsigned long long)m.xorout, m.refin,
              m.refout);
}


static uint64_t
crcanyCrc(const Model& m, const std::vector<uint8_t>& data)
{
  model_t cm;

  std::memset(&cm, 0, sizeof(cm));
  cm.width = m.width;
  cm.poly = m.poly;
  cm.init = m.init;
  cm.xorout = m.xorout;
  cm.ref = m.refin;
  cm.rev = m.refout;
  process_model(&cm);

  word_t crc = crc_bitwise(&cm, 0, nullptr, 0);

  return crc_bitwise(&cm, crc, data.data(), data.size());
}


static void
testComputeAgainstKnownChecks()
{
  const uint8_t* chk = reinterpret_cast<const uint8_t*>("123456789");
  struct K { Model m; uint64_t check; } known[] = {
    { { 32, 0x04C11DB7, 0xFFFFFFFF, 0xFFFFFFFF, true, true }, 0xCBF43926 },     // CRC-32
    { { 32, 0x1EDC6F41, 0xFFFFFFFF, 0xFFFFFFFF, true, true }, 0xE3069283 },     // CRC-32C
    { { 16, 0x1021, 0xFFFF, 0x0000, false, false }, 0x29B1 },                   // CCITT-FALSE
    { { 16, 0x8005, 0x0000, 0x0000, true, true }, 0xBB3D },                     // ARC
    { { 16, 0x1021, 0x0000, 0xFFFF, false, false }, 0xCE3C },                   // GSM
    { { 5, 0x05, 0x1F, 0x1F, true, true }, 0x19 },                              // CRC-5/USB
    { { 64, 0x42F0E1EBA9EA3693ULL, ~0ULL, ~0ULL, true, true }, 0x995DC9BBDF1939FAULL }, // CRC-64/XZ
    { { 12, 0x80F, 0x000, 0x000, false, true }, 0xDAF },                        // CRC-12/UMTS
  };

  for (const auto& k : known)
  {
    uint64_t got = computeCrc(k.m, chk, 9);
    CHECK(got == k.check, "check w=%d poly=0x%llX got 0x%llX want 0x%llX", k.m.width,
          (unsigned long long)k.m.poly, (unsigned long long)got, (unsigned long long)k.check);
  }
}


static void
testComputeAgainstCrcany(std::mt19937_64& rng)
{
  for (int iter = 0; iter < 2000; iter++)
  {
    Model m;

    m.width = 1 + int(rng() % 64);
    m.poly = (rng() & widthMask(m.width)) | 1;
    m.init = rng() & widthMask(m.width);
    m.xorout = rng() & widthMask(m.width);
    m.refin = rng() & 1;
    m.refout = rng() & 1;

    std::vector<uint8_t> data(rng() % 600);

    for (auto& b : data)
    {
      b = uint8_t(rng());
    }

    uint64_t a = computeCrc(m, data.data(), data.size());
    uint64_t b = crcanyCrc(m, data);

    if (a != b)
    {
      CHECK(false, "computeCrc != crcany (len %zu)", data.size());
      printModel("model", m);
      return;
    }
  }
}


static std::vector<Model>
runSearch(const std::vector<Sample>& samples, int width, uint64_t lo, uint64_t hi)
{
  SearchOptions opt;

  opt.width = width;
  opt.polyStart = lo;
  opt.polyEnd = hi;
  return search(samples, opt);
}


static void
testRepoSampleData()
{
  // search_data.txt: CRC-32C
  {
    std::vector<Sample> s = {
      sampleFromHex("313233343536373839E3069283", 32),
      sampleFromHex("3132333435363738309BB4494F", 32),
      sampleFromHex("31323334353637383930F3DBD4FE", 32),
      sampleFromHex("313233343536373839303930AB724EB4", 32),
    };
    auto r = runSearch(s, 32, 1, 0xFFFFFFFF);
    Model want{ 32, 0x1EDC6F41, 0xFFFFFFFF, 0xFFFFFFFF, true, true };

    CHECK(contains(r, want), "CRC-32C not found (%zu results)", r.size());
    CHECK(r.size() == 1, "CRC-32C: expected 1 result, got %zu", r.size());

    for (auto& m : r)
    {
      printModel("crc32c", m);
    }
  }

  // tests/search.txt set 1: width 16, poly 0x8007, init 0, xorout 0, reflected
  {
    std::vector<Sample> s = {
      sampleFromHex("3132333435363738390694", 16),
      sampleFromHex("3233343536373839302E3A", 16),
      sampleFromHex("323334353637383931917B", 16),
      sampleFromHex("3233343536373839313295D0", 16),
    };
    auto r = runSearch(s, 16, 1, 0xFFFF);
    Model want{ 16, 0x8007, 0, 0, true, true };

    for (auto& m : r)
    {
      printModel("search.txt#1", m);
    }

    CHECK(contains(r, want), "search.txt#1 model not found (%zu results)", r.size());
  }

  // tests/search.txt set 2: width 16, poly 0x8007, init 0x1357, xorout 0x2468, reflected.
  {
    std::vector<Sample> s = {
      sampleFromHex("3132333435363738396BF8", 16),
      sampleFromHex("3233343536373839304356", 16),
      sampleFromHex("323334353637383931FC17", 16),
      sampleFromHex("323334353637383931320CF0", 16),
    };
    auto r = runSearch(s, 16, 1, 0xFFFF);
    Model want{ 16, 0x8007, 0x1357, 0x2468, true, true };

    for (auto& m : r)
    {
      printModel("search.txt#2", m);
    }

    CHECK(containsEquivalent(r, want), "search.txt#2 model not found (%zu results)", r.size());
  }

  // tests/search.txt: CRC-16/GSM
  {
    std::vector<Sample> s = {
      sampleFromHex("31323368AD", 16),
      sampleFromHex("3132333435AB93", 16),
      sampleFromHex("313233343536373839CE3C", 16),
      sampleFromHex("323334353637383931FE21", 16),
      sampleFromHex("31323334353637384131A3", 16),
    };
    auto r = runSearch(s, 16, 1, 0xFFFF);
    Model want{ 16, 0x1021, 0x0000, 0xFFFF, false, false };

    for (auto& m : r)
    {
      printModel("gsm", m);
    }

    CHECK(contains(r, want), "CRC-16/GSM not found (%zu results)", r.size());
  }
}


static std::vector<uint8_t>
randomBytes(std::mt19937_64& rng, std::size_t n)
{
  std::vector<uint8_t> v(n);

  for (auto& b : v)
  {
    b = uint8_t(rng());
  }

  return v;
}


// Random models with arbitrary init/xorout, two same-length pairs and two
// different lengths: should be found over the full poly range via gcd.
static void
testRandomModelsGcdPath(std::mt19937_64& rng)
{
  for (int iter = 0; iter < 300; iter++)
  {
    Model m;

    m.width = 3 + int(rng() % 62);
    m.poly = (rng() & widthMask(m.width)) | 1;
    m.init = rng() & widthMask(m.width);
    m.xorout = rng() & widthMask(m.width);
    m.refin = rng() & 1;
    m.refout = rng() & 1;

    std::vector<Sample> s;
    std::size_t len1 = 4 + rng() % 20;
    std::size_t len2 = len1 + 1 + rng() % 20;

    for (std::size_t len : { len1, len1, len2, len2 })
    {
      Sample x;

      x.data = randomBytes(rng, len);
      x.crc = computeCrc(m, x.data.data(), x.data.size());
      s.push_back(x);
    }

    auto r = runSearch(s, m.width, 1, widthMask(m.width));

    if (!containsEquivalent(r, m))
    {
      CHECK(false, "gcd path: random model not recovered (%zu results)", r.size());
      printModel("want", m);

      for (auto& x : r)
      {
        printModel("got ", x);
      }
    }
  }
}


// Three samples of distinct lengths only: brute force over the range plus
// linear solve for init (no same-length pair available).
static void
testRandomModelsScanPath(std::mt19937_64& rng)
{
  for (int iter = 0; iter < 30; iter++)
  {
    Model m;

    m.width = 4 + int(rng() % 13);   // keep the scan cheap: up to 16 bits
    m.poly = (rng() & widthMask(m.width)) | 1;
    m.init = rng() & widthMask(m.width);
    m.xorout = rng() & widthMask(m.width);
    m.refin = rng() & 1;
    m.refout = rng() & 1;

    std::vector<Sample> s;

    for (std::size_t len : { 5, 9, 14, 20 })
    {
      Sample x;

      x.data = randomBytes(rng, len);
      x.crc = computeCrc(m, x.data.data(), x.data.size());
      s.push_back(x);
    }

    auto r = runSearch(s, m.width, 1, widthMask(m.width));

    if (!containsEquivalent(r, m))
    {
      CHECK(false, "scan path: random model not recovered (%zu results)", r.size());
      printModel("want", m);
    }
  }
}


// Single message: only common init/xorout values are considered.
static void
testSingleSample()
{
  Model want{ 16, 0x1021, 0xFFFF, 0x0000, false, false };   // CCITT-FALSE
  Sample s;

  s.data = fromHex("31323334353637383931323334");
  s.crc = computeCrc(want, s.data.data(), s.data.size());

  auto r = runSearch({ s }, 16, 0x1021, 0x1021);

  CHECK(contains(r, want), "single sample: CCITT-FALSE not found");

  // an exact poly range (start == end) must still be searched
  auto r2 = runSearch({ s }, 16, 0x1000, 0x1100);
  CHECK(contains(r2, want), "single sample range: CCITT-FALSE not found");
}


// Essay scenario: init only partially determined, multiple solutions.
static void
testSingularInitSystem()
{
  // CRC-16/ARC poly has a fixed point (0xc001 per the essay), so the init
  // system is singular: both init values must be reported.
  Model want{ 16, 0x8005, 0x0000, 0x0000, true, true };
  std::vector<Sample> s;

  for (std::string str : { "hello world", "hello worle", "a longer message here" })
  {
    Sample x;

    x.data.assign(str.begin(), str.end());
    x.crc = computeCrc(want, x.data.data(), x.data.size());
    s.push_back(x);
  }

  auto r = runSearch(s, 16, 1, 0xFFFF);

  CHECK(contains(r, want), "ARC not found");

  // init 0x8003 / xorout 0xC001 is the same algorithm (fixed point 0xC001
  // of the reflected register): it must be collapsed, not reported twice.
  int arc_count = 0;

  for (auto& m : r)
  {
    arc_count += (m.poly == 0x8005) && m.refin && m.refout;
  }

  CHECK(arc_count == 1, "ARC equivalent models not collapsed (%d)", arc_count);

  for (auto& m : r)
  {
    printModel("arc", m);
  }
}


static bool
modelLess(const Model& a, const Model& b)
{
  return std::tie(a.poly, a.init, a.xorout, a.refin, a.refout) < std::tie(b.poly, b.init, b.xorout, b.refin, b.refout);
}


// The factoring path must return exactly what an exhaustive scan returns,
// for consistent samples and for random (mostly inconsistent) ones.
static void
testFactoringMatchesScan(std::mt19937_64& rng)
{
  const std::vector<std::vector<std::size_t>> layouts = {
    { 9 },             // single sample (restricted)
    { 6, 11 },         // two lengths (restricted)
    { 8, 8 },          // one same-length pair
    { 5, 9, 14 },      // distinct lengths only
    { 7, 7, 12 },      // pair + one more
    { 4, 4, 9, 9 },    // two pairs
    { 3, 10, 6, 13 },  // four distinct lengths
  };

  for (int iter = 0; iter < 400; iter++)
  {
    int w = 3 + int(rng() % 10);   // up to 12 bits keeps the scan cheap
    const auto& layout = layouts[iter % layouts.size()];
    bool consistent = (iter / layouts.size()) % 2 == 0;
    Model m{ w, (rng() & widthMask(w)) | 1, rng() & widthMask(w), rng() & widthMask(w), bool(rng() & 1),
             bool(rng() & 1) };

    if (layout.size() <= 2 && !(layout.size() == 2 && layout[0] == layout[1]))
    {
      // restricted layouts only find common init/xorout values
      m.init = (rng() & 1) ? widthMask(w) : 0;
      m.xorout = (rng() & 1) ? widthMask(w) : 0;
    }

    std::vector<Sample> s;

    for (std::size_t len : layout)
    {
      Sample x;

      x.data = randomBytes(rng, len);
      x.crc = consistent ? computeCrc(m, x.data.data(), x.data.size()) : (rng() & widthMask(w));
      s.push_back(x);
    }

    // random sub-range so the range filtering is exercised too
    uint64_t lo = 1;
    uint64_t hi = widthMask(w);

    if (iter % 3 == 0)
    {
      lo = rng() & widthMask(w);
      hi = lo + (rng() & widthMask(w)) / 2;
    }

    SearchOptions fast;

    fast.width = w;
    fast.polyStart = lo;
    fast.polyEnd = hi;

    SearchOptions slow = fast;

    slow.disableFactoring = true;

    auto a = search(s, fast);
    auto b = search(s, slow);

    std::sort(a.begin(), a.end(), modelLess);
    std::sort(b.begin(), b.end(), modelLess);

    if (a != b)
    {
      CHECK(false, "factoring vs scan mismatch: w=%d layout#%zu consistent=%d (%zu vs %zu results)", w,
            iter % layouts.size(), consistent, a.size(), b.size());
      return;
    }

    bool all_same_length = std::all_of(layout.begin(), layout.end(), [&](std::size_t n) {
        return n == layout[0];
      });
    bool found = containsEquivalent(a, m);

    if (all_same_length && (layout.size() > 1))
    {
      // init is unrecoverable from same-length samples: only poly/reflection
      found = std::any_of(a.begin(), a.end(), [&](const Model& x) {
          return (x.poly == m.poly) && (x.refin == m.refin) && (x.refout == m.refout);
        });
    }

    if (consistent && (m.poly >= lo) && (m.poly <= hi) && !found)
    {
      CHECK(false, "factoring: true model missing, w=%d layout#%zu", w, iter % layouts.size());
      printModel("want", m);
      return;
    }
  }
}


// Widths where scanning the poly range is impossible (2^63 polys).
static void
testWideCrcsWithoutScanning(std::mt19937_64& rng)
{
  auto timed = [](const char* name, const std::vector<Sample>& s, int w, const Model& want) {
      auto t0 = std::chrono::steady_clock::now();
      SearchOptions o;

      o.width = w;
      o.polyStart = 1;
      o.polyEnd = widthMask(w);

      // the range is far too big to scan: fail loudly instead of hanging
      o.shouldStop = [t0]() {
          return std::chrono::steady_clock::now() - t0 > std::chrono::seconds(20);
        };

      auto r = search(s, o);
      double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

      std::printf("  %-34s %8.1f ms, %zu result(s)\n", name, ms, r.size());
      CHECK(containsEquivalent(r, want), "%s: model not found", name);
    };

  auto make = [&](const Model& m, std::vector<std::size_t> lens) {
      std::vector<Sample> s;

      for (auto len : lens)
      {
        Sample x;

        x.data = randomBytes(rng, len);
        x.crc = computeCrc(m, x.data.data(), x.data.size());
        s.push_back(x);
      }

      return s;
    };

  Model crc64xz{ 64, 0x42F0E1EBA9EA3693ULL, ~0ULL, ~0ULL, true, true };
  Model crc32{ 32, 0x04C11DB7, 0xFFFFFFFF, 0xFFFFFFFF, true, true };
  Model odd64{ 64, (rng() | 1), rng(), rng(), false, true };

  timed("CRC-64/XZ one same-length pair", make(crc64xz, { 40, 40, 23 }), 64, crc64xz);
  timed("CRC-64/XZ distinct lengths", make(crc64xz, { 17, 30, 44, 61 }), 64, crc64xz);
  timed("CRC-64/XZ single 200-byte sample", make(crc64xz, { 200 }), 64, crc64xz);
  timed("CRC-32 single sample", make(crc32, { 32 }), 32, crc32);
  timed("CRC-32 two different lengths", make(crc32, { 20, 33 }), 32, crc32);
  timed("random 64-bit, 1 pair, 1KB messages", make(odd64, { 1024, 1024, 700 }), 64, odd64);
  timed("random 64-bit, distinct, 1KB", make(odd64, { 1000, 1100, 1300 }), 64, odd64);
}


static void
testAssessInput()
{
  auto mk = [](std::vector<std::size_t> lens) {
      std::vector<Sample> s;
      uint8_t v = 1;

      for (auto len : lens)
      {
        Sample x;

        x.data.assign(len, v++);
        x.crc = v;
        s.push_back(x);
      }

      return s;
    };

  auto a = assessInput(mk({ 9 }));
  CHECK(a.initRestricted && a.polyWeak && !a.initUndetermined, "assess: single sample");

  a = assessInput(mk({ 9, 9 }));
  CHECK(!a.initRestricted && a.polyWeak && a.initUndetermined, "assess: one same-length pair");

  a = assessInput(mk({ 9, 9, 9 }));
  CHECK(!a.polyWeak && a.initUndetermined, "assess: three same-length samples");

  a = assessInput(mk({ 9, 9, 10, 12 }));
  CHECK(!a.initRestricted && !a.polyWeak && !a.initUndetermined, "assess: CRC-32C sample layout");

  a = assessInput(mk({ 5, 9, 14 }));
  CHECK(a.polyWeak && !a.initUndetermined, "assess: three distinct lengths");

  a = assessInput(mk({ 5, 9, 14, 20 }));
  CHECK(!a.polyWeak, "assess: four distinct lengths");

  auto dup = mk({ 9 });
  dup.push_back(dup[0]);
  a = assessInput(dup);
  CHECK(a.initRestricted && a.polyWeak, "assess: duplicate sample adds nothing");
}


int
main()
{
  std::mt19937_64 rng(12345);

  CHECK(detail::selfTest(), "internal polynomial arithmetic self-test failed");
  testComputeAgainstKnownChecks();
  testAssessInput();
  testComputeAgainstCrcany(rng);
  testRepoSampleData();
  testSingleSample();
  testSingularInitSystem();
  testRandomModelsGcdPath(rng);
  testRandomModelsScanPath(rng);
  testFactoringMatchesScan(rng);
  testWideCrcsWithoutScanning(rng);

  if (g_failures)
  {
    std::printf("%d FAILURE(S)\n", g_failures);
    return 1;
  }

  std::printf("ALL TESTS PASSED\n");
  return 0;
}
