// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

// Browser-facing C ABI for QtCrcRev's CRC calculator and reverse-engineering engine.
// Keep Qt and JavaScript out of this file so the same API can be tested natively.

#include "crc_reveng.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
constexpr std::size_t kMaxReverseResults = 10000;

struct ReverseResult
{
  uint64_t poly;
  uint64_t init;
  uint64_t xorout;
  uint64_t check;
  uint32_t width;
  uint32_t flags;   // bit 0: refin, bit 1: refout
};

static_assert(sizeof(ReverseResult) == 40, "JavaScript DataView expects 40-byte results");

// Cached byte tables avoid rebuilding them for every calculation. Eight tables
// allow eight input bytes per iteration (slicing-by-8) for large inputs. The
// arithmetic remains in the canonical, non-reflected register domain used by
// crcreveng::computeCrc, including for reflected Rocksoft models.
class FastCrc
{
public:
  uint64_t run(int width, uint64_t poly, uint64_t init, uint64_t xorout,
               bool refin, bool refout, const uint8_t* data, std::size_t len)
  {
    prepare(width, poly, refin, len >= 2048);

    uint64_t reg = init & mask_;
    const bool slice = len >= 2048;

    if (slice)
    {
      while (len >= 8)
      {
        uint64_t next = 0;

        for (int j = 0; j < 8; j++)
        {
          const int shift = width_ - 8 * (j + 1);
          const uint64_t reg_byte = (shift >= 0) ? (reg >> shift) : (reg << -shift);
          const uint8_t byte = refin_ ? reverseByte(data[j]) : data[j];

          next ^= tables_[7 - j][(reg_byte ^ byte) & 0xff];
        }

        reg = next;
        data += 8;
        len -= 8;
      }
    }

    const int shift = width_ - 8;

    while (len-- > 0)
    {
      const uint8_t byte = refin_ ? reverseByte(*data++) : *data++;
      reg = ((reg << 8) ^ tables_[0][(reg >> shift) ^ byte]) & mask_;
    }

    if (refout)
    {
      reg = crcreveng::reflectBits(reg, width_);
    }

    return (reg ^ xorout) & mask_;
  }

private:
  static uint8_t reverseByte(uint8_t value)
  {
    static const auto table = [] {
        std::array<uint8_t, 256> out{};
        for (unsigned i = 0; i < out.size(); i++)
        {
          out[i] = static_cast<uint8_t>(crcreveng::reflectBits(i, 8));
        }
        return out;
      }();

    return table[value];
  }

  void prepare(int width, uint64_t poly, bool refin, bool need_slicing)
  {
    if ((width != width_) || (poly != poly_) || (refin != refin_))
    {
      width_ = width;
      poly_ = poly;
      refin_ = refin;
      mask_ = crcreveng::widthMask(width);
      msb_ = uint64_t(1) << (width - 1);
      have_slicing_ = false;
      buildFirstTable();
    }

    if (need_slicing && !have_slicing_)
    {
      buildSlicingTables();
    }
  }

  uint64_t stepByte(uint64_t reg) const
  {
    for (int bit = 0; bit < 8; bit++)
    {
      const bool top = (reg & msb_) != 0;
      reg = (reg << 1) & mask_;
      if (top)
      {
        reg ^= poly_;
      }
    }
    return reg;
  }

  void buildFirstTable()
  {
    for (unsigned value = 0; value < 256; value++)
    {
      uint64_t reg = 0;

      for (int bit = 7; bit >= 0; bit--)
      {
        const bool top = ((reg & msb_) != 0) ^ (((value >> bit) & 1) != 0);
        reg = (reg << 1) & mask_;
        if (top)
        {
          reg ^= poly_;
        }
      }

      tables_[0][value] = reg;
    }
  }

  void buildSlicingTables()
  {
    for (int table = 1; table < 8; table++)
    {
      for (unsigned value = 0; value < 256; value++)
      {
        tables_[table][value] = stepByte(tables_[table - 1][value]);
      }
    }
    have_slicing_ = true;
  }

  int width_ = 0;
  uint64_t poly_ = 0;
  bool refin_ = false;
  bool have_slicing_ = false;
  uint64_t mask_ = 0;
  uint64_t msb_ = 0;
  std::array<std::array<uint64_t, 256>, 8> tables_{};
};

// Wide calculator for the catalogue's 65–128 bit models. It mirrors FastCrc,
// using compiler lowerings for portable 128-bit shifts and XORs on wasm32.
class WideCrc
{
public:
  using u128 = unsigned __int128;

  u128 run(int width, u128 poly, u128 init, u128 xorout, bool refin, bool refout,
           const uint8_t* data, std::size_t len)
  {
    prepare(width, poly, refin, len >= 2048);
    u128 reg = init & mask_;
    const bool slice = len >= 2048;

    if (slice)
    {
      while (len >= 8)
      {
        // For widths above 64, the low (width - 64) register bits have
        // not shifted out after eight bytes; retain their direct contribution.
        u128 next = (reg << 64) & mask_;
        for (int j = 0; j < 8; j++)
        {
          const int shift = width_ - 8 * (j + 1);
          const u128 reg_byte = (shift >= 0) ? (reg >> shift) : (reg << -shift);
          const uint8_t byte = refin_ ? reverseByte(data[j]) : data[j];
          next ^= tables_[7 - j][static_cast<uint8_t>((reg_byte ^ byte) & 0xff)];
        }
        reg = next;
        data += 8;
        len -= 8;
      }
    }

    const int shift = width_ - 8;
    while (len-- > 0)
    {
      const uint8_t byte = refin_ ? reverseByte(*data++) : *data++;
      const uint8_t index = static_cast<uint8_t>(((reg >> shift) ^ byte) & 0xff);
      reg = ((reg << 8) ^ tables_[0][index]) & mask_;
    }

    if (refout)
    {
      reg = reflect(reg, width_);
    }
    return (reg ^ xorout) & mask_;
  }

  u128 reference(int width, u128 poly, u128 init, u128 xorout, bool refin, bool refout,
                 const uint8_t* data, std::size_t len)
  {
    const u128 mask = (width == 128) ? ~u128(0) : ((u128(1) << width) - 1);
    const u128 msb = u128(1) << (width - 1);
    u128 reg = init & mask;

    for (std::size_t i = 0; i < len; i++)
    {
      const uint8_t byte = refin ? reverseByte(data[i]) : data[i];
      for (int bit = 7; bit >= 0; bit--)
      {
        const bool top = ((reg & msb) != 0) ^ (((byte >> bit) & 1) != 0);
        reg = (reg << 1) & mask;
        if (top)
        {
          reg ^= poly;
        }
      }
    }

    if (refout)
    {
      reg = reflect(reg, width);
    }
    return (reg ^ xorout) & mask;
  }

private:
  static uint8_t reverseByte(uint8_t value)
  {
    static const auto table = [] {
        std::array<uint8_t, 256> out{};
        for (unsigned i = 0; i < out.size(); i++)
        {
          out[i] = static_cast<uint8_t>(crcreveng::reflectBits(i, 8));
        }
        return out;
      }();
    return table[value];
  }

  static u128 reflect(u128 value, int width)
  {
    // Reflect the low `width` bits: mask first so the result matches for any
    // input (not just already-masked register values), then reverse all 128
    // bits one byte at a time (using the 8-bit table) and shift the result
    // down to `width` bits. A width of zero reflects nothing; return 0 rather
    // than shifting by 128.
    if (width <= 0) return 0;
    const u128 mask = (width == 128) ? ~u128(0) : ((u128(1) << width) - 1);
    value &= mask;

    u128 out = 0;
    for (int i = 0; i < 16; i++)
    {
      out = (out << 8) | reverseByte(static_cast<uint8_t>(value & 0xff));
      value >>= 8;
    }
    return out >> (128 - width);
  }

  void prepare(int width, u128 poly, bool refin, bool need_slicing)
  {
    if ((width != width_) || (poly != poly_) || (refin != refin_))
    {
      width_ = width;
      poly_ = poly;
      refin_ = refin;
      mask_ = (width == 128) ? ~u128(0) : ((u128(1) << width) - 1);
      msb_ = u128(1) << (width - 1);
      have_slicing_ = false;
      buildFirstTable();
    }
    if (need_slicing && !have_slicing_)
    {
      buildSlicingTables();
    }
  }

  u128 stepByte(u128 reg) const
  {
    for (int bit = 0; bit < 8; bit++)
    {
      const bool top = (reg & msb_) != 0;
      reg = (reg << 1) & mask_;
      if (top)
      {
        reg ^= poly_;
      }
    }
    return reg;
  }

  void buildFirstTable()
  {
    for (unsigned value = 0; value < 256; value++)
    {
      u128 reg = 0;
      for (int bit = 7; bit >= 0; bit--)
      {
        const bool top = ((reg & msb_) != 0) ^ (((value >> bit) & 1) != 0);
        reg = (reg << 1) & mask_;
        if (top)
        {
          reg ^= poly_;
        }
      }
      tables_[0][value] = reg;
    }
  }

  void buildSlicingTables()
  {
    for (int table = 1; table < 8; table++)
    {
      for (unsigned value = 0; value < 256; value++)
      {
        tables_[table][value] = stepByte(tables_[table - 1][value]);
      }
    }
    have_slicing_ = true;
  }

  int width_ = 0;
  u128 poly_ = 0;
  bool refin_ = false;
  bool have_slicing_ = false;
  u128 mask_ = 0;
  u128 msb_ = 0;
  std::array<std::array<u128, 256>, 8> tables_{};
};

WideCrc g_wide_crc;
FastCrc g_fast_crc;
std::vector<ReverseResult> g_reverse_results;
uint32_t g_reverse_assessment = 0;
crcreveng::Candidates g_plan_candidates;
std::vector<uint64_t> g_plan_polys;
std::array<uint32_t, 4> g_plan_counts{};
uint32_t g_plan_need_scan = 0;
bool g_plan_complete = false;

bool validWidth(int width)
{
  return (width >= 1) && (width <= 64);
}

bool loadSamples(const uint8_t* data, const uint32_t* offsets, const uint32_t* lengths,
                 const uint64_t* crcs, std::size_t count, int width,
                 std::vector<crcreveng::Sample>& samples)
{
  if (!validWidth(width) || (count == 0) || (data == nullptr) ||
      (offsets == nullptr) || (lengths == nullptr) || (crcs == nullptr))
  {
    return false;
  }

  const uint64_t mask = crcreveng::widthMask(width);
  samples.clear();
  samples.reserve(count);

  for (std::size_t i = 0; i < count; i++)
  {
    if (((lengths[i] > 0) && (offsets[i] == UINT32_MAX)) || (crcs[i] & ~mask))
    {
      return false;
    }

    crcreveng::Sample sample;
    const uint8_t* begin = data + offsets[i];
    sample.data.assign(begin, begin + lengths[i]);
    sample.crc = crcs[i];
    samples.push_back(std::move(sample));
  }

  return true;
}

void assess(const std::vector<crcreveng::Sample>& samples)
{
  const auto a = crcreveng::assessInput(samples);
  g_reverse_assessment = (a.initRestricted ? 1U : 0U) |
                         (a.initUndetermined ? 2U : 0U) |
                         (a.polyWeak ? 4U : 0U);
}

int runReverse(const std::vector<crcreveng::Sample>& samples, int width,
               uint64_t poly_start, uint64_t poly_end, const crcreveng::Candidates* candidates)
{
  g_reverse_results.clear();
  assess(samples);

  int found = 0;
  bool limit_hit = false;
  crcreveng::SearchOptions options;
  options.width = width;
  options.polyStart = poly_start;
  options.polyEnd = poly_end;
  options.shouldStop = [&] { return limit_hit; };

  const auto models = crcreveng::search(samples, options, [&](const crcreveng::Model&) {
      found++;
      limit_hit = found >= static_cast<int>(kMaxReverseResults);
    }, candidates);

  static constexpr uint8_t check_data[] = "123456789";
  g_reverse_results.reserve(std::min(models.size(), kMaxReverseResults));

  for (const auto& model : models)
  {
    if (g_reverse_results.size() == kMaxReverseResults)
    {
      break;
    }

    g_reverse_results.push_back(ReverseResult{
      model.poly,
      model.init,
      model.xorout,
      crcreveng::computeCrc(model, check_data, 9),
      static_cast<uint32_t>(model.width),
      static_cast<uint32_t>((model.refin ? 1U : 0U) | (model.refout ? 2U : 0U))
    });
  }

  return limit_hit ? 2 : 0;
}
} // namespace

extern "C"
{
// uint64_t arguments and the return value map to JavaScript BigInt (Emscripten
// now uses BigInt for i64 by default), so no precision is lost above 53 bits.
uint64_t crc_compute(int width, uint64_t poly, uint64_t init, uint64_t xorout,
                     int refin, int refout, const uint8_t* data, std::size_t len)
{
  if (!validWidth(width) || ((data == nullptr) && (len != 0)))
  {
    return 0;
  }

  if ((width >= 8) && (len >= 64))
  {
    return g_fast_crc.run(width, poly, init, xorout, refin != 0, refout != 0, data, len);
  }

  const crcreveng::Model model{ width, poly, init, xorout, refin != 0, refout != 0 };
  return crcreveng::computeCrc(model, data, len);
}

uint64_t crc_compute128(int width, uint64_t poly_hi, uint64_t poly_lo,
                        uint64_t init_hi, uint64_t init_lo,
                        uint64_t xorout_hi, uint64_t xorout_lo,
                        int refin, int refout, const uint8_t* data,
                        std::size_t len, uint64_t* result_hi)
{
  if ((width < 65) || (width > 128) || (result_hi == nullptr) ||
      ((data == nullptr) && (len != 0)))
  {
    return 0;
  }

  using u128 = WideCrc::u128;
  const u128 poly = (u128(poly_hi) << 64) | poly_lo;
  const u128 init = (u128(init_hi) << 64) | init_lo;
  const u128 xorout = (u128(xorout_hi) << 64) | xorout_lo;
  const u128 result = (len >= 64)
                    ? g_wide_crc.run(width, poly, init, xorout, refin != 0, refout != 0, data, len)
                    : g_wide_crc.reference(width, poly, init, xorout, refin != 0, refout != 0, data, len);
  *result_hi = static_cast<uint64_t>(result >> 64);
  return static_cast<uint64_t>(result);
}

int crc_self_test()
{
  return crcreveng::detail::selfTest() ? 1 : 0;
}

// samples_data is a concatenation of all messages. sample_offsets and
// sample_lengths describe each message; sample_crcs contains numeric CRCs (not
// serialized big-/little-endian bytes). The worker copies results immediately
// after this call, before another search can replace them.
int crc_reverse(const uint8_t* samples_data, const uint32_t* sample_offsets,
                const uint32_t* sample_lengths, const uint64_t* sample_crcs,
                std::size_t sample_count, int width, uint64_t poly_start,
                uint64_t poly_end)
{
  std::vector<crcreveng::Sample> samples;
  if (!loadSamples(samples_data, sample_offsets, sample_lengths, sample_crcs,
                   sample_count, width, samples))
  {
    return 1;
  }
  return runReverse(samples, width, poly_start, poly_end, nullptr);
}

// Phase 1 of a parallel browser search: factor once, then copy the compact
// candidate lists to workers. Each worker gets its own Wasm memory, so this
// needs no SharedArrayBuffer or cross-origin isolation headers.
int crc_plan(const uint8_t* samples_data, const uint32_t* sample_offsets,
             const uint32_t* sample_lengths, const uint64_t* sample_crcs,
             std::size_t sample_count, int width, uint64_t poly_start,
             uint64_t poly_end)
{
  std::vector<crcreveng::Sample> samples;
  if (!loadSamples(samples_data, sample_offsets, sample_lengths, sample_crcs,
                   sample_count, width, samples))
  {
    return 1;
  }
  assess(samples);

  crcreveng::SearchOptions options;
  options.width = width;
  options.polyStart = poly_start;
  options.polyEnd = poly_end;
  g_plan_candidates = crcreveng::findCandidates(samples, options);
  g_plan_complete = g_plan_candidates.complete;
  g_plan_polys.clear();
  g_plan_need_scan = 0;

  for (int refin = 0; refin <= 1; refin++)
  {
    for (int refout = 0; refout <= 1; refout++)
    {
      const int index = refin * 2 + refout;
      const auto& polys = g_plan_candidates.polys[refin][refout];
      g_plan_counts[index] = static_cast<uint32_t>(polys.size());
      g_plan_polys.insert(g_plan_polys.end(), polys.begin(), polys.end());
      if (g_plan_candidates.needScan[refin][refout])
      {
        g_plan_need_scan |= uint32_t(1) << index;
      }
    }
  }

  return 0;
}

// Phase 2: evaluate a sub-range using the shared phase-1 candidates.
int crc_reverse_with_plan(const uint8_t* samples_data, const uint32_t* sample_offsets,
                          const uint32_t* sample_lengths, const uint64_t* sample_crcs,
                          std::size_t sample_count, int width, uint64_t poly_start,
                          uint64_t poly_end, const uint64_t* plan_polys,
                          const uint32_t* plan_counts, std::size_t plan_total,
                          uint32_t plan_need_scan, int plan_complete)
{
  std::vector<crcreveng::Sample> samples;
  if (!loadSamples(samples_data, sample_offsets, sample_lengths, sample_crcs,
                   sample_count, width, samples) ||
      (plan_polys == nullptr) || (plan_counts == nullptr))
  {
    return 1;
  }

  crcreveng::Candidates candidates;
  candidates.complete = plan_complete != 0;
  std::size_t offset = 0;

  for (int refin = 0; refin <= 1; refin++)
  {
    for (int refout = 0; refout <= 1; refout++)
    {
      const int index = refin * 2 + refout;
      const std::size_t count = plan_counts[index];
      if ((count > plan_total) || (offset > plan_total - count))
      {
        return 1;
      }
      candidates.polys[refin][refout].assign(plan_polys + offset, plan_polys + offset + count);
      candidates.needScan[refin][refout] = (plan_need_scan & (uint32_t(1) << index)) != 0;
      offset += count;
    }
  }

  if (offset != plan_total)
  {
    return 1;
  }
  return runReverse(samples, width, poly_start, poly_end, &candidates);
}

const uint64_t* crc_plan_poly_ptr()
{
  return g_plan_polys.data();
}

const uint32_t* crc_plan_counts_ptr()
{
  return g_plan_counts.data();
}

std::size_t crc_plan_poly_count()
{
  return g_plan_polys.size();
}

uint32_t crc_plan_need_scan()
{
  return g_plan_need_scan;
}

int crc_plan_complete()
{
  return g_plan_complete ? 1 : 0;
}

const ReverseResult* crc_reverse_result_ptr()
{
  return g_reverse_results.data();
}

std::size_t crc_reverse_result_count()
{
  return g_reverse_results.size();
}

uint32_t crc_reverse_assessment()
{
  return g_reverse_assessment;
}
} // extern "C"
