// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

// Native regression tests for the exact C ABI compiled to WebAssembly.

#include "crc_reveng.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

extern "C"
{
uint64_t crc_compute(int, uint64_t, uint64_t, uint64_t, int, int, const uint8_t*, std::size_t);
uint64_t crc_compute128(int, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                        int, int, const uint8_t*, std::size_t, uint64_t*);
int crc_self_test();
int crc_reverse(const uint8_t*, const uint32_t*, const uint32_t*, const uint64_t*,
                std::size_t, int, uint64_t, uint64_t);
const void* crc_reverse_result_ptr();
std::size_t crc_reverse_result_count();
uint32_t crc_reverse_assessment();
int crc_plan(const uint8_t*, const uint32_t*, const uint32_t*, const uint64_t*,
             std::size_t, int, uint64_t, uint64_t);
int crc_reverse_with_plan(const uint8_t*, const uint32_t*, const uint32_t*, const uint64_t*,
                          std::size_t, int, uint64_t, uint64_t, const uint64_t*,
                          const uint32_t*, std::size_t, uint32_t, int);
const uint64_t* crc_plan_poly_ptr();
const uint32_t* crc_plan_counts_ptr();
std::size_t crc_plan_poly_count();
uint32_t crc_plan_need_scan();
int crc_plan_complete();
}

namespace
{
struct ReverseResult
{
  uint64_t poly;
  uint64_t init;
  uint64_t xorout;
  uint64_t check;
  uint32_t width;
  uint32_t flags;
};

int failures = 0;

#define CHECK(condition, message) \
  do { if (!(condition)) { std::fprintf(stderr, "FAIL:%d: %s\n", __LINE__, message); failures++; } } while (0)

std::vector<uint8_t> fromHex(const char* text)
{
  std::vector<uint8_t> out;
  const std::size_t len = std::strlen(text);
  auto nibble = [](char c) -> unsigned {
      if ((c >= '0') && (c <= '9')) return static_cast<unsigned>(c - '0');
      if ((c >= 'a') && (c <= 'f')) return static_cast<unsigned>(c - 'a' + 10);
      return static_cast<unsigned>(c - 'A' + 10);
    };
  for (std::size_t i = 0; i < len; i += 2)
  {
    out.push_back(static_cast<uint8_t>((nibble(text[i]) << 4) | nibble(text[i + 1])));
  }
  return out;
}

void testKnownChecks()
{
  const auto data = fromHex("313233343536373839");
  struct Known
  {
    int width;
    uint64_t poly;
    uint64_t init;
    uint64_t xorout;
    bool refin;
    bool refout;
    uint64_t check;
  };
  const Known known[] = {
    { 32, 0x04C11DB7, 0xFFFFFFFF, 0xFFFFFFFF, true, true, 0xCBF43926 },
    { 32, 0x1EDC6F41, 0xFFFFFFFF, 0xFFFFFFFF, true, true, 0xE3069283 },
    { 16, 0x1021, 0xFFFF, 0, false, false, 0x29B1 },
    { 16, 0x8005, 0, 0, true, true, 0xBB3D },
    { 5, 0x05, 0x1F, 0x1F, true, true, 0x19 },
    { 64, 0x42F0E1EBA9EA3693ULL, ~0ULL, ~0ULL, true, true, 0x995DC9BBDF1939FAULL },
    { 12, 0x80F, 0, 0, false, true, 0xDAF },
  };

  for (const auto& k : known)
  {
    const auto got = crc_compute(k.width, k.poly, k.init, k.xorout, k.refin, k.refout,
                                 data.data(), data.size());
    CHECK(got == k.check, "known CRC check value mismatch");
  }
}

void testWideCalculation()
{
  using u128 = unsigned __int128;
  const auto data = fromHex("313233343536373839");
  uint64_t hi = 0;
  const uint64_t lo = crc_compute128(82, 0x0308c, 0x0111011401440411ULL, 0, 0, 0, 0,
                                     1, 1, data.data(), data.size(), &hi);
  const u128 got = (u128(hi) << 64) | lo;
  const u128 expected = (u128(0x09ea8) << 64) | 0x3f625023801fd612ULL;
  CHECK(got == expected, "CRC-82/DARC check value mismatch");

  std::mt19937_64 rng(82);
  for (int iteration = 0; iteration < 80; iteration++)
  {
    const int width = 65 + static_cast<int>(rng() % 64);
    const u128 mask = (width == 128) ? ~u128(0) : ((u128(1) << width) - 1);
    const u128 poly = (((u128(rng()) << 64) | rng()) & mask) | 1;
    const u128 init = ((u128(rng()) << 64) | rng()) & mask;
    const u128 xorout = ((u128(rng()) << 64) | rng()) & mask;
    const bool refin = (rng() & 1) != 0;
    const bool refout = (rng() & 1) != 0;
    std::vector<uint8_t> bytes(64 + rng() % 3000);
    for (auto& byte : bytes) byte = static_cast<uint8_t>(rng());

    const u128 msb = u128(1) << (width - 1);
    u128 reg = init;
    for (uint8_t byte : bytes)
    {
      if (refin) byte = static_cast<uint8_t>(crcreveng::reflectBits(byte, 8));
      for (int bit = 7; bit >= 0; bit--)
      {
        const bool top = ((reg & msb) != 0) ^ (((byte >> bit) & 1) != 0);
        reg = (reg << 1) & mask;
        if (top) reg ^= poly;
      }
    }
    if (refout)
    {
      u128 reflected = 0;
      u128 value = reg;
      for (int bit = 0; bit < width; bit++)
      {
        reflected = (reflected << 1) | (value & 1);
        value >>= 1;
      }
      reg = reflected;
    }
    const u128 reference = (reg ^ xorout) & mask;
    hi = 0;
    const uint64_t wide_lo = crc_compute128(width,
        static_cast<uint64_t>(poly >> 64), static_cast<uint64_t>(poly),
        static_cast<uint64_t>(init >> 64), static_cast<uint64_t>(init),
        static_cast<uint64_t>(xorout >> 64), static_cast<uint64_t>(xorout),
        refin, refout, bytes.data(), bytes.size(), &hi);
    const u128 actual = (u128(hi) << 64) | wide_lo;
    if (actual != reference)
    {
      std::fprintf(stderr, "FAIL: wide mismatch width=%d len=%zu iter=%d actual=%llX:%llX expected=%llX:%llX\n",
                   width, bytes.size(), iteration, (unsigned long long)(actual >> 64), (unsigned long long)actual,
                   (unsigned long long)(reference >> 64), (unsigned long long)reference);
      failures++;
      return;
    }
  }
}

void testFastPathsAgainstReference()
{
  std::mt19937_64 rng(0xD3A11);
  const std::array<std::size_t, 12> lengths{ 0, 1, 9, 63, 64, 65, 255, 256, 1024, 2047, 2048, 4097 };

  for (int iteration = 0; iteration < 300; iteration++)
  {
    const int width = 1 + static_cast<int>(rng() % 64);
    const uint64_t mask = crcreveng::widthMask(width);
    const crcreveng::Model model{
      width,
      (rng() & mask) | 1,
      rng() & mask,
      rng() & mask,
      (rng() & 1) != 0,
      (rng() & 1) != 0
    };

    for (const auto len : lengths)
    {
      std::vector<uint8_t> data(len);
      for (auto& byte : data) byte = static_cast<uint8_t>(rng());

      const auto expected = crcreveng::computeCrc(model, data.data(), data.size());
      const auto actual = crc_compute(model.width, model.poly, model.init, model.xorout,
                                      model.refin, model.refout, data.data(), data.size());
      if (actual != expected)
      {
        std::fprintf(stderr, "FAIL: fast CRC mismatch, width=%d len=%zu iteration=%d\n",
                     width, len, iteration);
        failures++;
        return;
      }
    }
  }
}

void testReverseApi()
{
  const char* frames[] = {
    "313233343536373839E3069283",
    "3132333435363738309BB4494F",
    "31323334353637383930F3DBD4FE",
    "313233343536373839303930AB724EB4",
  };
  std::vector<uint8_t> packed;
  std::vector<uint32_t> offsets;
  std::vector<uint32_t> lengths;
  std::vector<uint64_t> crcs;

  for (const char* frame : frames)
  {
    auto bytes = fromHex(frame);
    const std::size_t data_len = bytes.size() - 4;
    uint64_t crc = 0;
    for (std::size_t i = data_len; i < bytes.size(); i++) crc = (crc << 8) | bytes[i];
    offsets.push_back(static_cast<uint32_t>(packed.size()));
    lengths.push_back(static_cast<uint32_t>(data_len));
    crcs.push_back(crc);
    packed.insert(packed.end(), bytes.begin(), bytes.begin() + data_len);
  }

  const int status = crc_reverse(packed.data(), offsets.data(), lengths.data(), crcs.data(),
                                 crcs.size(), 32, 1, 0xFFFFFFFFULL);
  CHECK(status == 0, "reverse API returned an error");
  CHECK(crc_reverse_result_count() == 1, "reverse API did not return exactly one CRC-32C model");
  CHECK(crc_reverse_assessment() == 0, "strong samples were assessed as ambiguous");

  if (crc_reverse_result_count() == 1)
  {
    const auto* result = static_cast<const ReverseResult*>(crc_reverse_result_ptr());
    CHECK(result[0].poly == 0x1EDC6F41, "wrong recovered polynomial");
    CHECK(result[0].init == 0xFFFFFFFF, "wrong recovered init");
    CHECK(result[0].xorout == 0xFFFFFFFF, "wrong recovered xorout");
    CHECK(result[0].check == 0xE3069283, "wrong recovered check value");
    CHECK(result[0].flags == 3, "wrong recovered reflection flags");
  }

  CHECK(crc_plan(packed.data(), offsets.data(), lengths.data(), crcs.data(), crcs.size(),
                 32, 1, 0xFFFFFFFFULL) == 0, "candidate planning failed");
  CHECK(crc_plan_complete() == 1, "candidate plan is incomplete");
  CHECK(crc_reverse_with_plan(packed.data(), offsets.data(), lengths.data(), crcs.data(), crcs.size(),
                              32, 1, 0xFFFFFFFFULL, crc_plan_poly_ptr(), crc_plan_counts_ptr(),
                              crc_plan_poly_count(), crc_plan_need_scan(), crc_plan_complete()) == 0,
        "planned reverse search failed");
  CHECK(crc_reverse_result_count() == 1, "planned reverse search missed CRC-32C");
  if (crc_reverse_result_count() == 1)
  {
    const auto* result = static_cast<const ReverseResult*>(crc_reverse_result_ptr());
    CHECK(result[0].poly == 0x1EDC6F41, "planned reverse search returned the wrong polynomial");
  }
}
} // namespace

int main()
{
  testKnownChecks();
  testWideCalculation();
  testFastPathsAgainstReference();
  testReverseApi();
  CHECK(crc_self_test() == 1, "polynomial arithmetic self-test failed");

  if (failures != 0)
  {
    std::fprintf(stderr, "%d failure(s)\n", failures);
    return 1;
  }
  std::puts("All native WebAssembly-wrapper tests passed");
  return 0;
}
