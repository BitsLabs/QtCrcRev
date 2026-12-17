// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

/*
 * crc_reveng.cpp -- recover CRC parameters from sample messages.
 *
 * ============================================================================
 * OVERVIEW
 * ============================================================================
 *
 * Input:  m samples (d_k, c_k): message bytes d_k of length n_k and the CRC
 *         value c_k found with them; the CRC width w; a poly search range.
 * Output: every Rocksoft model (poly, init, xorout, refin, refout) that
 *         reproduces c_k for every sample.
 *
 * Notation (all arithmetic is over GF(2): "+" and "-" are both XOR)
 *
 *   P(x)  = x^w + poly(x)          the generator polynomial (poly is odd)
 *   d(x)  message as a polynomial: its first bit is the highest power. With
 *         refin the bits of every byte are reversed first (LSB goes first).
 *   I     init, the initial register value of the "direct" algorithm
 *   F     xorout
 *   R     bit reflection over w bits if refout, identity otherwise. R is
 *         linear and R(R(v)) = v, so R(a ^ b) = R(a) ^ R(b).
 *
 * The CRC register is a polynomial of degree < w. One step of the direct
 * (non-augmented) algorithm is "multiply by x mod P, then add the input bit
 * times P's low part", so after a message of n bytes the register holds
 *
 *   reg = I * x^(8n) + d(x) * x^w   (mod P)                         (1)
 *
 *   - I * x^(8n): the init value shifted through 8n zero bits
 *   - H(d) = d(x) * x^w mod P: the "homogeneous" CRC (init = xorout = 0)
 *
 * and the reported value is c = R(reg) ^ F. Applying R to both sides:
 *
 *   R(c) = H(d) ^ I * x^(8n) ^ R(F)   (mod P)                        (2)
 *
 * Everything below is a consequence of (2) being affine in I and F.
 *
 * Step 1 -- find P without knowing I and F (Searcher::computeCandidates)
 *
 *   Write A_k = d_k(x) * x^w + R(c_k), a plain polynomial computable from the
 *   sample alone. By (2), A_k == I * x^(8 n_k) + R(F) (mod P).
 *
 *   a) Two samples of equal length n: subtracting cancels I and F:
 *        A_a + A_b == 0 (mod P), i.e. P divides (d_a+d_b)(x)*x^w + R(c_a+c_b).
 *      This is G. Ewing's "difference message" idea, generalized to any
 *      difference, not just single-bit ones.
 *
 *   b) Three different lengths n_0 < n_j, n_k: with V_k = A_k + A_0
 *        V_k == I * x^(8 n_0) * (1 + x^(8 (n_k - n_0)))    (mod P)
 *      so with E_k = 1 + x^(8 (n_k - n_0)):
 *        V_j * E_k + V_k * E_j == I x^(8 n_0) (E_j E_k + E_k E_j) == 0.
 *      I is eliminated as well, without ever being known.
 *
 *   c) 1-2 samples only: assume I, F in {0, all-ones} (the usual values);
 *      then A_k + I x^(8 n_k) + R(F) == 0 (mod P) for each of the 4 choices.
 *
 *   Every valid P divides each such polynomial, hence their gcd G. Instead
 *   of trying all 2^w polys, G is factored (only irreducible factors of
 *   degree <= w are needed) and all products of degree exactly w are
 *   enumerated. Each one is a candidate poly. This works the same for
 *   w = 64, where scanning the range would take 2^63 steps.
 *
 *   If factoring is not worth it (tiny poly range) or impossible (no
 *   constraint, too many small factors), the range is scanned instead,
 *   using the cheap test of (a) as a filter.
 *
 * Step 2 -- solve for I (Searcher::evaluate / solveInit)
 *
 *   For a candidate P, H(d_k) and X_k = x^(8 n_k) mod P are known numbers.
 *   With y_k = R(c_k) ^ H(d_k), (2) reads y_k = I*X_k ^ R(F). Subtracting
 *   sample 0 removes F:
 *
 *     I * (X_k ^ X_0) = y_k ^ y_0   (mod P),   k = 1 .. m-1           (3)
 *
 *   "multiply by a fixed polynomial mod P" is a linear map, i.e. a w x w
 *   bit matrix, so (3) is a linear system over GF(2) in the w bits of I
 *   (the (T^n1 + T^n2) I = K equation of Ewing's essay). It is solved by
 *   Gaussian elimination; all solutions are enumerated when there are few.
 *
 * Step 3 -- F and verification
 *
 *   F = R(y_0 ^ I * X_0). Every model is finally checked against every
 *   sample with the reference CRC (computeCrc), so the steps above only
 *   need to produce a superset of the answers.
 *
 * Code map
 *
 *   Field, Homog               w-bit arithmetic mod P, homogeneous CRC
 *   BigPoly helpers            arbitrary-length polynomials (gcd, ...)
 *   ModReducer, Reducer        fast reduction mod a fixed huge polynomial
 *   polyMul / karatsuba        fast multiplication (PCLMUL + Karatsuba)
 *   smallFactors, ...          factoring (distinct/equal-degree)
 *   enumerateDivisors          degree-w divisors from the factors
 *   Searcher                   the search, steps 1-3 above
 * ============================================================================
 */

#include "crc_reveng.h"

#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <map>
#include <memory>
#include <random>

namespace crcreveng
{
namespace
{
using u64  = uint64_t;
using u128 = unsigned __int128;

constexpr u64 kStopCheckInterval = 4096;
constexpr u64 kMaxEnumNodes = u64(1) << 24;   // divisor enumeration budget


constexpr std::array<uint8_t, 256>
makeRev8()
{
  std::array<uint8_t, 256> t{};

  for (int i = 0; i < 256; i++)
  {
    // Bit-reverse a byte directly. This must not call reflectBits, which
    // reads from kRev8 (the table being built here) and would observe it
    // zero-initialized during static initialization.
    uint8_t v = static_cast<uint8_t>(i);
    uint8_t r = 0;
    for (int bit = 0; bit < 8; bit++)
    {
      r = static_cast<uint8_t>((r << 1) | (v & 1));
      v = static_cast<uint8_t>(v >> 1);
    }
    t[i] = r;
  }

  return t;
}


constexpr std::array<uint8_t, 256> kRev8 = makeRev8();

// ---------------------------------------------------------------------------
// Fixed-width arithmetic modulo P (P = x^w + poly), canonical bit order:
// bit i holds the coefficient of x^i. A value is a polynomial of degree < w,
// exactly like the CRC register.
// ---------------------------------------------------------------------------
struct Field
{
  int w;
  u64 mask;
  u64 msb;
  u64 poly;

  Field(int width, u64 p)
    : w(width), mask(widthMask(width)), msb(u64(1) << (width - 1)), poly(p)
  {
  }

  // r * x mod P: shift left; if a term x^w falls out, replace it by
  // x^w == poly (mod P). This is one zero-input step of the CRC register.
  u64 timesX(u64 r) const
  {
    return (r & msb) ? (((r << 1) ^ poly) & mask) : ((r << 1) & mask);
  }

  // a * b mod P, Horner scheme over the bits of b (high to low):
  // r = (...((b_{w-1} a) x + b_{w-2} a) x + ...) mod P.
  u64 mulmod(u64 a, u64 b) const
  {
    u64 r = 0;

    for (int i = w - 1; i >= 0; i--)
    {
      r = timesX(r);

      if ((b >> i) & 1)
      {
        r ^= a;
      }
    }

    return r;
  }

  // X_n = x^(8n) mod P: the factor by which the init value is multiplied
  // after n message bytes, see (1). Short messages: step 8n times; long
  // ones: square-and-multiply on the exponent 8n.
  u64 xPow8n(u64 n) const
  {
    if (w == 1)
    {
      return 1;   // P = x + 1
    }

    u64 bits = n * 8;

    if (bits <= u64(4) * w * w)
    {
      u64 r = 1;

      for (u64 i = 0; i < bits; i++)
      {
        r = timesX(r);
      }

      return r;
    }

    u64 result = 1;
    u64 base = timesX(1);

    while (bits)
    {
      if (bits & 1)
      {
        result = mulmod(result, base);
      }

      base = mulmod(base, base);
      bits >>= 1;
    }

    return result;
  }
};


// Homogeneous CRC register (init = 0, no output reflection, no xorout) of
// data using the direct algorithm: equals d(x) * x^w mod P.
//
// The direct algorithm XORs each input bit into the bit shifted out at the
// top, so the message enters "already multiplied by x^w"; that is why the
// result is d(x) * x^w mod P rather than d(x) mod P. Passing reg != 0 starts
// from that register value instead, which gives the full CRC before refout
// and xorout (used by computeCrc).
//
// refin is handled by reversing the bits of every input byte, which is the
// same as feeding the byte LSB first.
class Homog
{
public:
  Homog(const Field& f, bool refin)
    : f_(f), refin_(refin)
  {
  }

  u64 run(const uint8_t* p, std::size_t len, u64 reg = 0)
  {
    // byte-at-a-time table version: building the table costs 256 * 8 steps,
    // so it only pays off for longer inputs
    if ((f_.w >= 8) && (len > 256))
    {
      buildTable();

      int shift = f_.w - 8;

      for (std::size_t i = 0; i < len; i++)
      {
        uint8_t b = refin_ ? kRev8[p[i]] : p[i];

        reg = ((reg << 8) ^ table_[((reg >> shift) ^ b) & 0xff]) & f_.mask;
      }

      return reg;
    }

    for (std::size_t i = 0; i < len; i++)
    {
      uint8_t b = refin_ ? kRev8[p[i]] : p[i];

      for (int j = 7; j >= 0; j--)
      {
        bool top = ((reg & f_.msb) != 0) ^ (((b >> j) & 1) != 0);

        reg = (reg << 1) & f_.mask;

        if (top)
        {
          reg ^= f_.poly;
        }
      }
    }

    return reg;
  }

private:
  // table_[i] = (i * x^(w-8)) * x^8 mod P: the effect of the top 8 register
  // bits (XORed with the input byte) after 8 steps
  void buildTable()
  {
    if (haveTable_)
    {
      return;
    }

    for (int i = 0; i < 256; i++)
    {
      u64 reg = u64(i) << (f_.w - 8);

      for (int j = 0; j < 8; j++)
      {
        reg = f_.timesX(reg);
      }

      table_[i] = reg;
    }

    haveTable_ = true;
  }

  const Field&         f_;
  bool                 refin_;
  bool                 haveTable_ = false;
  std::array<u64, 256> table_{};
};

// ---------------------------------------------------------------------------
// Arbitrary-degree GF(2) polynomials. Little-endian words, bit i = x^i.
// Results are kept trimmed (no zero top words); the zero poly is empty.
//
// The constraint polynomials of step 1 have degree about 8 * (message
// length) + w, i.e. hundreds of thousands of bits for large inputs, so they
// need multi-word arithmetic. Addition is XOR; there are no carries.
// ---------------------------------------------------------------------------
using BigPoly = std::vector<u64>;


int
degreeFrom(const BigPoly& a, int wi)
{
  for (; wi >= 0; wi--)
  {
    if (a[wi])
    {
      return wi * 64 + 63 - std::countl_zero(a[wi]);
    }
  }

  return -1;
}


int
degree(const BigPoly& a)
{
  return degreeFrom(a, int(a.size()) - 1);
}


void
trim(BigPoly& a)
{
  while (!a.empty() && (a.back() == 0))
  {
    a.pop_back();
  }
}


void
xorInto(BigPoly& a, const BigPoly& b)
{
  if (a.size() < b.size())
  {
    a.resize(b.size(), 0);
  }

  for (std::size_t i = 0; i < b.size(); i++)
  {
    a[i] ^= b[i];
  }

  trim(a);
}


BigPoly
shiftLeft(const BigPoly& a, std::size_t s)
{
  if (a.empty())
  {
    return {};
  }

  std::size_t ws = s / 64;
  int bs = int(s % 64);
  BigPoly r(a.size() + ws + 1, 0);

  for (std::size_t i = 0; i < a.size(); i++)
  {
    r[i + ws] ^= a[i] << bs;

    if (bs)
    {
      r[i + ws + 1] ^= a[i] >> (64 - bs);
    }
  }

  trim(r);
  return r;
}


// a := a mod b; if quot != nullptr it receives a div b. b must be nonzero.
// Schoolbook long division: while deg a >= deg b, cancel the top term of a
// with b * x^(deg a - deg b). Each step costs one pass over b's words.
void
polyReduce(BigPoly& a, const BigPoly& b, BigPoly* quot)
{
  int db = degree(b);
  int da = degree(a);

  if (quot)
  {
    quot->assign((da >= db) ? std::size_t((da - db) / 64 + 1) : 0, 0);
  }

  if (da < db)
  {
    trim(a);
    return;
  }

  int bw = db / 64 + 1;

  if (int(a.size()) < da / 64 + 2)
  {
    a.resize(da / 64 + 2, 0);
  }

  while (da >= db)
  {
    int s = da - db;
    int ws = s / 64;
    int bs = s % 64;
    u64* ap = a.data() + ws;

    if (quot)
    {
      (*quot)[ws] |= u64(1) << bs;
    }

    if (bs == 0)
    {
      for (int i = 0; i < bw; i++)
      {
        ap[i] ^= b[i];
      }
    }
    else
    {
      for (int i = 0; i < bw; i++)
      {
        ap[i] ^= b[i] << bs;
        ap[i + 1] ^= b[i] >> (64 - bs);
      }
    }

    da = degreeFrom(a, da / 64);
  }

  trim(a);

  if (quot)
  {
    trim(*quot);
  }
}


// Euclid's algorithm: gcd(a, b) = gcd(b, a mod b). Over GF(2) every nonzero
// constant is 1, so the result is already monic.
BigPoly
polyGcd(BigPoly a, BigPoly b)
{
  trim(a);
  trim(b);

  while (!b.empty())
  {
    polyReduce(a, b, nullptr);
    std::swap(a, b);
  }

  return a;
}


inline u64
spread32(u64 v)
{
  v &= 0xFFFFFFFFULL;
  v = (v | (v << 16)) & 0x0000FFFF0000FFFFULL;
  v = (v | (v << 8)) & 0x00FF00FF00FF00FFULL;
  v = (v | (v << 4)) & 0x0F0F0F0F0F0F0F0FULL;
  v = (v | (v << 2)) & 0x3333333333333333ULL;
  v = (v | (v << 1)) & 0x5555555555555555ULL;
  return v;
}


// a(x)^2 over GF(2): interleave zero bits.
// (sum a_i x^i)^2 = sum a_i x^(2i): all cross terms 2 a_i a_j x^(i+j) vanish
// in characteristic 2, so squaring is linear time. This makes the repeated
// squarings of the factoring step cheap; only the reductions cost.
BigPoly
polySquare(const BigPoly& a)
{
  BigPoly r(a.size() * 2, 0);

  for (std::size_t i = 0; i < a.size(); i++)
  {
    r[2 * i] = spread32(a[i]);
    r[2 * i + 1] = spread32(a[i] >> 32);
  }

  trim(r);
  return r;
}


// Repeated reduction modulo a fixed, possibly huge, polynomial m. For large m
// the top 8 bits of the dividend are eliminated per step using a table of
// the 256 multiples q(x)*m(x) (8x fewer passes than bit-by-bit reduction).
//
// Why a table lookup works: let q have degree < 8. The 8 coefficients of
// q*m at x^dm .. x^(dm+7) only involve q and the top 8 coefficients of m
// (coefficient dm+t is sum_i q_i m_(dm+t-i), and dm+t-i >= dm-7). Because m
// is monic this map q -> top8(q*m) is triangular with ones on the diagonal,
// hence a bijection of the 256 byte values. inv_ inverts it: given the top 8
// bits t of the dividend, q = inv_[t] is the quotient digit whose multiple
// q*m*x^s has exactly those top bits, so XORing it in clears all 8 at once.
class ModReducer
{
public:
  explicit ModReducer(BigPoly m)
    : m_(std::move(m))
  {
    trim(m_);
    dm_ = degree(m_);
    windowed_ = dm_ >= 256;

    if (!windowed_)
    {
      return;
    }

    tw_ = int(m_.size()) + 1;
    table_.assign(std::size_t(256) * tw_, 0);

    for (int q = 1; q < 256; q++)
    {
      int hb = 31 - std::countl_zero(uint32_t(q));
      const u64* src = &table_[std::size_t(q ^ (1 << hb)) * tw_];
      u64* dst = &table_[std::size_t(q) * tw_];

      std::copy(src, src + tw_, dst);

      for (std::size_t i = 0; i < m_.size(); i++)
      {
        dst[i] ^= m_[i] << hb;

        if (hb)
        {
          dst[i + 1] ^= m_[i] >> (64 - hb);
        }
      }
    }

    // the top 8 bits of q*m depend only on q (m is monic): invert that map
    for (int q = 0; q < 256; q++)
    {
      inv_[bits8(&table_[std::size_t(q) * tw_], dm_)] = uint8_t(q);
    }
  }

  const BigPoly& modulus() const
  {
    return m_;
  }

  // a := a mod m; quot (optional) receives a div m
  void reduce(BigPoly& a, BigPoly* quot = nullptr) const
  {
    if (!windowed_)
    {
      polyReduce(a, m_, quot);
      return;
    }

    int da = degree(a);

    if (quot)
    {
      quot->assign((da >= dm_) ? std::size_t((da - dm_) / 64 + 2) : 0, 0);
    }

    if (da < dm_)
    {
      trim(a);
      return;
    }

    if (int(a.size()) < da / 64 + 4)
    {
      a.resize(da / 64 + 4, 0);
    }

    // each pass clears bits da-7 .. da; s aligns q*m's top byte with them
    while (da >= dm_ + 7)
    {
      int s = da - 7 - dm_;
      int ws = s / 64;
      int bs = s % 64;
      unsigned q = inv_[bits8(a.data(), da - 7)];
      const u64* t = &table_[std::size_t(q) * tw_];
      u64* ap = a.data() + ws;

      if (quot)
      {
        (*quot)[ws] ^= u64(q) << bs;

        if (bs > 56)
        {
          (*quot)[ws + 1] ^= u64(q) >> (64 - bs);
        }
      }

      if (bs == 0)
      {
        for (int i = 0; i < tw_; i++)
        {
          ap[i] ^= t[i];
        }
      }
      else
      {
        for (int i = 0; i < tw_; i++)
        {
          ap[i] ^= t[i] << bs;
          ap[i + 1] ^= t[i] >> (64 - bs);
        }
      }

      da = degreeFrom(a, da / 64);
    }

    BigPoly q2;

    polyReduce(a, m_, quot ? &q2 : nullptr);   // at most 7 more bits

    if (quot)
    {
      xorInto(*quot, q2);
    }
  }

private:
  static unsigned bits8(const u64* a, int pos)
  {
    int w = pos / 64;
    int off = pos % 64;
    u64 v = a[w] >> off;

    if (off > 56)
    {
      v |= a[w + 1] << (64 - off);
    }

    return unsigned(v & 0xFF);
  }

  BigPoly                  m_;
  int                      dm_ = -1;
  int                      tw_ = 0;
  bool                     windowed_ = false;
  std::vector<u64>         table_;
  std::array<uint8_t, 256> inv_{};
};


// ---------------------------------------------------------------------------
// Carry-less multiplication: PCLMULQDQ when the CPU has it (runtime check),
// a portable 4-bit-window version otherwise, with Karatsuba on top.
// r[0 .. na+nb) ^= a * b
//
// Polynomial multiplication over GF(2) is integer multiplication with XOR
// instead of ADD ("carry-less"). The basecase multiplies word by word:
// each 64x64-bit product is 128 bits and lands in words i+j and i+j+1.
// The software version precomputes the 16 multiples (0..15) * a[i] and
// consumes b[j] four bits at a time.
// ---------------------------------------------------------------------------
void
mulBasecaseSw(const u64* a, int na, const u64* b, int nb, u64* r)
{
  for (int i = 0; i < na; i++)
  {
    if (!a[i])
    {
      continue;
    }

    std::array<u128, 16> tab;

    tab[0] = 0;

    for (int k = 1; k < 16; k++)
    {
      tab[k] = (k & 1) ? (tab[k - 1] ^ u128(a[i])) : (tab[k / 2] << 1);
    }

    for (int j = 0; j < nb; j++)
    {
      u64 bj = b[j];
      u128 acc = 0;

      for (int sh = 60; sh >= 0; sh -= 4)
      {
        acc = (acc << 4) ^ tab[(bj >> sh) & 15];
      }

      r[i + j] ^= u64(acc);
      r[i + j + 1] ^= u64(acc >> 64);
    }
  }
}


#if (defined(__x86_64__) || defined(_M_X64)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define CRC_REVENG_HAVE_PCLMUL_PATH 1

__attribute__((target("pclmul,sse2"))) void
mulBasecaseHw(const u64* a, int na, const u64* b, int nb, u64* r)
{
  for (int i = 0; i < na; i++)
  {
    if (!a[i])
    {
      continue;
    }

    __m128i av = _mm_set_epi64x(0, static_cast<long long>(a[i]));

    for (int j = 0; j < nb; j++)
    {
      __m128i p = _mm_clmulepi64_si128(av, _mm_set_epi64x(0, static_cast<long long>(b[j])), 0x00);

      r[i + j] ^= static_cast<u64>(_mm_cvtsi128_si64(p));
      r[i + j + 1] ^= static_cast<u64>(_mm_cvtsi128_si64(_mm_srli_si128(p, 8)));
    }
  }
}


bool
cpuHasPclmul()
{
  __builtin_cpu_init();
  return __builtin_cpu_supports("pclmul");
}
#endif


using MulBasecase = void (*)(const u64*, int, const u64*, int, u64*);


MulBasecase
pickBasecase()
{
#ifdef CRC_REVENG_HAVE_PCLMUL_PATH
  if (cpuHasPclmul())
  {
    return mulBasecaseHw;
  }
#endif
  return mulBasecaseSw;
}


const MulBasecase kMulBasecase = pickBasecase();
constexpr int kKaratsubaThreshold = 24;   // words


// r[0 .. 2n) ^= a[0..n) * b[0..n)
//
// Karatsuba: split a = a0 + a1 X, b = b0 + b1 X with X = x^(64 lo). Then
//   a*b = z0 + z1 X + z2 X^2, z0 = a0 b0, z2 = a1 b1,
//   z1 = a0 b1 + a1 b0 = (a0 + a1)(b0 + b1) + z0 + z2
// (no subtraction needed: over GF(2), minus is plus). Three half-size
// products instead of four gives O(n^1.58) instead of O(n^2).
void
karatsuba(const u64* a, const u64* b, int n, u64* r)
{
  if (n <= kKaratsubaThreshold)
  {
    kMulBasecase(a, n, b, n, r);
    return;
  }

  int lo = n / 2;
  int hi = n - lo;   // hi >= lo

  std::vector<u64> buf(std::size_t(hi) * 4 + std::size_t(lo) * 2, 0);
  u64* z0 = buf.data();                 // a0*b0, 2*lo
  u64* z2 = z0 + 2 * lo;                // a1*b1, 2*hi
  u64* z1 = z2 + 2 * hi;                // (a0+a1)(b0+b1), 2*hi
  std::vector<u64> as(hi, 0);
  std::vector<u64> bs(hi, 0);

  karatsuba(a, b, lo, z0);
  karatsuba(a + lo, b + lo, hi, z2);

  for (int i = 0; i < hi; i++)
  {
    as[i] = a[lo + i] ^ (i < lo ? a[i] : 0);
    bs[i] = b[lo + i] ^ (i < lo ? b[i] : 0);
  }

  karatsuba(as.data(), bs.data(), hi, z1);

  for (int i = 0; i < 2 * lo; i++)
  {
    z1[i] ^= z0[i];
  }

  for (int i = 0; i < 2 * hi; i++)
  {
    z1[i] ^= z2[i];
  }

  for (int i = 0; i < 2 * lo; i++)
  {
    r[i] ^= z0[i];
  }

  for (int i = 0; i < 2 * hi; i++)
  {
    r[lo + i] ^= z1[i];
    r[2 * lo + i] ^= z2[i];
  }
}


// a * b for any sizes: the longer operand is cut into chunks the size of
// the shorter one, each chunk product is a square Karatsuba multiplication.
BigPoly
polyMul(const BigPoly& a, const BigPoly& b)
{
  if (a.empty() || b.empty())
  {
    return {};
  }

  int na = int(a.size());
  int nb = int(b.size());
  BigPoly r(std::size_t(na + nb) + 1, 0);

  if (std::min(na, nb) <= kKaratsubaThreshold)
  {
    kMulBasecase(a.data(), na, b.data(), nb, r.data());
  }
  else
  {
    // multiply in square n x n blocks of the shorter length
    const BigPoly& longer = (na >= nb) ? a : b;
    const BigPoly& shorter = (na >= nb) ? b : a;
    int n = int(shorter.size());
    std::vector<u64> chunk(n, 0);
    std::vector<u64> part(std::size_t(2) * n, 0);

    for (int off = 0; off < int(longer.size()); off += n)
    {
      int len = std::min(n, int(longer.size()) - off);

      std::fill(chunk.begin(), chunk.end(), 0);
      std::copy(longer.begin() + off, longer.begin() + off + len, chunk.begin());
      std::fill(part.begin(), part.end(), 0);
      karatsuba(chunk.data(), shorter.data(), n, part.data());

      for (int i = 0; (i < 2 * n) && (off + i < int(r.size())); i++)
      {
        r[off + i] ^= part[i];
      }
    }
  }

  trim(r);
  return r;
}


BigPoly
shiftRight(const BigPoly& a, std::size_t s)
{
  std::size_t ws = s / 64;
  int bs = int(s % 64);

  if (ws >= a.size())
  {
    return {};
  }

  BigPoly r(a.size() - ws, 0);

  for (std::size_t i = 0; i < r.size(); i++)
  {
    r[i] = a[i + ws] >> bs;

    if (bs && (i + ws + 1 < a.size()))
    {
      r[i] |= a[i + ws + 1] << (64 - bs);
    }
  }

  trim(r);
  return r;
}


// Reduction modulo a fixed polynomial: Barrett reduction (two
// multiplications, exact over GF(2)) for large moduli, the windowed
// reducer otherwise or when the input is too long for Barrett.
//
// Barrett: with n = deg m precompute mu = floor(x^(2n) / m) once. For
// deg a < 2n write a = a1 x^n + a0 (deg a0 < n). Then
//   q = floor(a1 * mu / x^n)  is exactly floor(a / m),  and  a mod m = a + q m.
// Proof: x^(2n) = mu m + rho with deg rho < n, and a1 mu = Q x^n + R0 with
// deg R0 < n. Then a1 x^(2n) = Q m x^n + (R0 m + a1 rho), so
// a1 x^n = Q m + (R0 m + a1 rho) / x^n where the last term has degree
// < (2n-1) - n + 1 = n. So Q is the true quotient (a0 does not change it).
// Unlike for integers there are no carries, hence no correction step.
// With Karatsuba multiplication this beats long division for large n.
class Reducer
{
public:
  explicit Reducer(const BigPoly& m)
    : win_(m)
  {
    n_ = degree(win_.modulus());

    if (n_ >= kBarrettMinBits)
    {
      BigPoly x2n = shiftLeft(BigPoly{ 1 }, std::size_t(2) * n_);

      win_.reduce(x2n, &mu_);   // mu = floor(x^(2n) / m)
      trim(mu_);
    }
  }

  const BigPoly& modulus() const
  {
    return win_.modulus();
  }

  void reduce(BigPoly& a) const
  {
    int da = degree(a);

    if (da < n_)
    {
      trim(a);
      return;
    }

    if (mu_.empty() || (da >= 2 * n_))
    {
      win_.reduce(a);
      return;
    }

    BigPoly q = shiftRight(polyMul(shiftRight(a, n_), mu_), n_);

    xorInto(a, polyMul(q, win_.modulus()));
  }

  // (a * b) mod m for reduced a, b
  BigPoly mulMod(const BigPoly& a, const BigPoly& b) const
  {
    BigPoly r = polyMul(a, b);

    reduce(r);
    return r;
  }

  BigPoly squareMod(const BigPoly& a) const
  {
    BigPoly r = polySquare(a);

    reduce(r);
    return r;
  }

  static constexpr int kBarrettMinBits = 4096;

private:
  ModReducer win_;
  BigPoly    mu_;
  int        n_ = -1;
};


// Q = d(x) * x^w + t, with d taken as a bit stream (first bit = highest
// degree, bytes bit-reversed when refin).
//
// Byte i of an n-byte message holds message bits 8i .. 8i+7. The first
// message bit gets the highest power, so bit j (0 = LSB) of byte i is the
// coefficient of x^(8 (n-1-i) + j), and multiplying by x^w adds w. With
// refin the byte is bit-reversed first (the LSB is processed first).
// With t = R(c), this builds A = d(x) x^w + R(c) of the overview.
BigPoly
buildQ(const uint8_t* d, std::size_t n, int w, u64 t, bool refin)
{
  BigPoly q((n * 8 + w) / 64 + 2, 0);

  for (std::size_t i = 0; i < n; i++)
  {
    u64 b = refin ? kRev8[d[i]] : d[i];

    if (!b)
    {
      continue;
    }

    std::size_t pos = 8 * (n - 1 - i) + w;
    std::size_t ws = pos / 64;
    int bs = int(pos % 64);

    q[ws] ^= b << bs;

    if (bs > 56)
    {
      q[ws + 1] ^= b >> (64 - bs);
    }
  }

  q[0] ^= t;
  trim(q);
  return q;
}

// ---------------------------------------------------------------------------
// Factoring: all irreducible factors of degree <= w (except x), with their
// multiplicities, via distinct-degree then equal-degree factorization.
//
// Why only factors of degree <= w: every candidate P has degree exactly w
// and divides G, so P is a product of irreducible factors of G whose
// degrees sum to w. Larger factors can never take part, and we never need
// to factor the (huge) rest of G completely.
//
// Why not the factor x: P must have constant term 1 (odd poly), so x does
// not divide P. It is stripped from G first.
//
// Key fact used below: over GF(2), x^(2^i) - x is the product of ALL
// irreducible polynomials whose degree divides i (each exactly once).
// So gcd(G, x^(2^i) - x) collects the distinct factors of G with degree
// dividing i, and x^(2^i) mod G is cheap to get by i repeated squarings.
// ---------------------------------------------------------------------------
struct Factor
{
  u128 poly;   // including the leading term
  int  deg;
  int  mult;
};


u128
toSmall(const BigPoly& a)
{
  u128 r = 0;

  if (a.size() > 0)
  {
    r = a[0];
  }

  if (a.size() > 1)
  {
    r |= u128(a[1]) << 64;
  }

  return r;
}


// g is a product of distinct irreducibles all of degree d: split it
// (Cantor-Zassenhaus with the trace map, characteristic 2).
//
// Modulo each irreducible factor f_k of g, polynomials form the field
// GF(2^d). The trace Tr(a) = a + a^2 + a^4 + ... + a^(2^(d-1)) maps that
// field onto {0, 1}, taking each value for half of the elements. For a
// random a, Tr(a) mod g is 0 modulo some factors and 1 modulo the others,
// so gcd(g, Tr(a)) is the product of the factors where it is 0: a proper
// split with probability >= 1/2. Recurse on both parts until each has
// degree d. The RNG is seeded, so results are deterministic.
void
equalDegreeSplit(const BigPoly& g, int d, std::mt19937_64& rng, std::vector<BigPoly>& out)
{
  int dg = degree(g);

  if (dg <= d)
  {
    out.push_back(g);
    return;
  }

  int nbits = dg;   // random a with degree < dg
  std::size_t nw = std::size_t((nbits + 63) / 64);
  Reducer red(g);

  for (;;)
  {
    BigPoly a(nw);

    for (auto& x : a)
    {
      x = rng();
    }

    int top = nbits % 64;

    if (top)
    {
      a.back() &= (u64(1) << top) - 1;
    }

    trim(a);

    if (degree(a) < 1)
    {
      continue;
    }

    BigPoly t = a;   // trace: a + a^2 + a^4 + ... + a^(2^(d-1)) mod g
    BigPoly cur = a;

    for (int j = 1; j < d; j++)
    {
      cur = red.squareMod(cur);
      xorInto(t, cur);
    }

    BigPoly h = polyGcd(g, t);
    int dh = degree(h);

    if ((dh > 0) && (dh < dg))
    {
      BigPoly rest = g;
      BigPoly q;

      polyReduce(rest, h, &q);
      equalDegreeSplit(h, d, rng, out);
      equalDegreeSplit(q, d, rng, out);
      return;
    }
  }
}


// p := p with every copy of the (squarefree) factors of g divided out.
// gcd(p, g) catches one copy of each common factor; repeating until the gcd
// is 1 removes repeated factors too (p may contain f^k).
void
removeAllCopies(BigPoly& p, const BigPoly& g)
{
  for (BigPoly r = polyGcd(p, g); degree(r) > 0; r = polyGcd(p, r))
  {
    BigPoly rem = p;
    BigPoly q;

    polyReduce(rem, r, &q);
    p = q;
  }
}


BigPoly
stripFactorX(BigPoly G)
{
  trim(G);

  std::size_t tz = 0;

  while ((tz / 64 < G.size()) && (((G[tz / 64] >> (tz % 64)) & 1) == 0))
  {
    tz++;
  }

  return tz ? shiftRight(G, tz) : G;
}


// All irreducible factors of G of degree <= w (except x) with their
// multiplicities, via blocked distinct-degree factorization: the factors
// x^(2^i) + x of a block are multiplied together so that only one gcd with
// the (possibly huge) remaining polynomial is needed per block.
// Returns false if stopped.
//
// Plain distinct-degree factorization, for i = 1, 2, ..., w:
//   xp = x^(2^i) mod h          (one squaring from the previous i)
//   g  = gcd(h, xp + x)         factors of h with degree dividing i; all
//                               smaller ones were already removed from h,
//                               so these have degree exactly i
//   remove every copy of g's factors from h, split g into its factors.
// h starts as G and shrinks; the loop stops early once deg h < i.
//
// The gcd with h costs O(deg(h)^2) and is the expensive part when h is huge.
// Blocking: for a block i .. iend, multiply acc = prod (xp_j + x) mod h and
// take a single gcd(h, acc). Usually it is 1 (no small factors in this
// block); only when it is not, the per-j gcds are done, and they are cheap
// because they run against that small gcd instead of h.
//
// The multiplicity of each factor f is counted by dividing the original G
// by f repeatedly, capped at w / deg f (more copies cannot fit in P).
bool
smallFactors(BigPoly G, int w, const std::function<bool()>& stop, std::vector<Factor>& factors,
             int block = 16)
{
  std::mt19937_64 rng(0x5eed);
  const BigPoly X{ 2 };

  G = stripFactorX(G);   // P is odd, so the factor x is irrelevant

  if (degree(G) < 1)
  {
    return true;
  }

  BigPoly h = G;
  auto red = std::make_unique<Reducer>(h);
  BigPoly xp = X;

  red->reduce(xp);

  auto add_factors = [&](const BigPoly& g, int deg) {
      std::vector<BigPoly> parts;

      equalDegreeSplit(g, deg, rng, parts);

      for (const auto& f : parts)
      {
        int mult = 0;
        BigPoly tmp = G;

        while ((mult + 1) * deg <= w)
        {
          BigPoly rem = tmp;
          BigPoly q;

          polyReduce(rem, f, &q);

          if (!rem.empty())
          {
            break;
          }

          tmp = q;
          mult++;
        }

        factors.push_back({ toSmall(f), deg, std::max(mult, 1) });
      }
    };

  for (int i = 1; (i <= w) && (degree(h) >= i);)
  {
    int iend = std::min(w, i + block - 1);
    std::vector<BigPoly> xps;
    BigPoly acc{ 1 };

    for (int j = i; j <= iend; j++)
    {
      if (stop && stop())
      {
        return false;
      }

      xp = red->squareMod(xp);   // x^(2^j) mod h
      xps.push_back(xp);

      BigPoly t = xp;

      xorInto(t, X);
      acc = (block > 1) ? red->mulMod(acc, t) : t;
    }

    // every factor of h with degree dividing some j in [i, iend]
    BigPoly gb = polyGcd(h, acc);

    if (degree(gb) > 0)
    {
      BigPoly rem = gb;

      for (int j = i; (j <= iend) && (degree(rem) >= j); j++)
      {
        BigPoly t = xps[std::size_t(j - i)];

        polyReduce(t, rem, nullptr);
        xorInto(t, X);

        BigPoly g = polyGcd(rem, t);   // distinct irreducibles of degree j

        if (degree(g) <= 0)
        {
          continue;
        }

        removeAllCopies(rem, g);
        removeAllCopies(h, g);
        add_factors(g, j);
      }

      red = std::make_unique<Reducer>(h);

      if (degree(h) >= 1)
      {
        red->reduce(xp);
      }
    }

    i = iend + 1;
  }

  return true;
}


u128
mulSmall(u128 a, u128 b)
{
  u128 r = 0;

  while (b)
  {
    if (b & 1)
    {
      r ^= a;
    }

    a <<= 1;
    b >>= 1;
  }

  return r;
}


// All degree-w products of the factors that land in [lo, hi]. Returns false
// if the enumeration budget is exceeded.
//
// Depth-first search over the factors: for factor idx choose how many
// copies k (0 .. mult) to use, as long as the degree still fits. reach[idx]
// is the most degree the remaining factors can add, which prunes branches
// that can no longer reach exactly w. The product is built with a 128-bit
// carry-less multiply (degree <= w <= 64 fits). Inputs with very many
// small factors could explode, hence the node budget; the caller then
// falls back to scanning the range.
bool
enumerateDivisors(const std::vector<Factor>& f, int w, u64 lo, u64 hi, std::vector<u64>& out)
{
  std::size_t n = f.size();
  std::vector<int> reach(n + 1, 0);   // max degree reachable from index i

  for (std::size_t i = n; i-- > 0;)
  {
    reach[i] = reach[i + 1] + f[i].deg * f[i].mult;
  }

  u64 nodes = 0;
  bool ok = true;
  u64 mask = widthMask(w);

  std::function<void(std::size_t, int, u128)> dfs = [&](std::size_t idx, int rem, u128 prod) {
      if (!ok)
      {
        return;
      }

      if (++nodes > kMaxEnumNodes)
      {
        ok = false;
        return;
      }

      if (rem == 0)
      {
        u64 p = u64(prod) & mask;   // drop the x^w term

        if ((p & 1) && (p >= lo) && (p <= hi))
        {
          out.push_back(p);
        }

        return;
      }

      if ((idx == n) || (reach[idx] < rem))
      {
        return;
      }

      u128 pk = prod;

      for (int k = 0; (k <= f[idx].mult) && (k * f[idx].deg <= rem); k++)
      {
        dfs(idx + 1, rem - k * f[idx].deg, pk);
        pk = mulSmall(pk, f[idx].poly);
      }
    };

  dfs(0, w, 1);

  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return ok;
}

// ---------------------------------------------------------------------------
// The search itself.
//
// Two phases, so the expensive one can be shared between worker threads:
//   computeCandidates()  step 1 of the overview: constraint polynomials,
//                        gcd, factoring -> candidate polys per (refin, refout)
//   run()                for each candidate (or by scanning the range when
//                        no usable candidate list exists): steps 2 and 3
//
// refin changes how message bits map to polynomial coefficients and refout
// changes R, so all four combinations are separate problems; each has its
// own candidate list.
// ---------------------------------------------------------------------------

// XOR of two same-length samples: (d_a ^ d_b, c_a ^ c_b). Its homogeneous CRC
// must equal R(c_a ^ c_b), whatever init and xorout are (overview, 1a).
struct Diff
{
  std::vector<uint8_t> data;   // leading zero bytes stripped
  u64                  crc;    // c_a ^ c_b
};


class Searcher
{
public:
  Searcher(const std::vector<Sample>& samples, const SearchOptions& opt,
           const std::function<void(const Model&)>& onFound)
    : samples_(samples), opt_(opt), onFound_(onFound)
  {
    w_ = opt.width;
    mask_ = widthMask(w_);
  }

  // Returns false if the inputs cannot be searched at all.
  bool prepare()
  {
    if ((w_ < 1) || (w_ > 64) || samples_.empty())
    {
      return false;
    }

    lo_ = opt_.polyStart | 1;
    hi_ = std::min(opt_.polyEnd, mask_);

    if (lo_ > hi_)
    {
      return false;
    }

    oddCount_ = ((hi_ - lo_) >> 1) + 1;

    for (auto& s : samples_)
    {
      s.crc &= mask_;
    }

    buildDiffs();
    buildLengthRepresentatives();

    // with too few samples nothing pins init/xorout down
    restricted_ = (samples_.size() == 1) ||
                  ((samples_.size() == 2) && (samples_[0].data.size() != samples_[1].data.size()));

    hv_.resize(samples_.size());
    xv_.resize(samples_.size());
    yv_.resize(samples_.size());
    return true;
  }

  Candidates computeCandidates()
  {
    Candidates c;
    int done = 0;

    for (int refin = 0; refin <= 1; refin++)
    {
      for (int refout = 0; refout <= 1; refout++)
      {
        auto& polys = c.polys[refin][refout];

        if (restricted_)
        {
          for (u64 init : { u64(0), mask_ })
          {
            for (u64 xorout : { u64(0), mask_ })
            {
              BigPoly g = fixedInitXoroutGcd(refin != 0, refout != 0, init, xorout);

              if (!candidatesFromGcd(g, polys))
              {
                c.needScan[refin][refout] = true;
              }
            }
          }
        }
        else if (!candidatesFromGcd(constraintGcd(refin != 0, refout != 0), polys))
        {
          c.needScan[refin][refout] = true;
        }

        if (checkStop())
        {
          return c;   // incomplete
        }

        std::sort(polys.begin(), polys.end());
        polys.erase(std::unique(polys.begin(), polys.end()), polys.end());

        if (opt_.progress && !muteProgress_)
        {
          opt_.progress(double(++done) / 4.0);
        }
      }
    }

    c.complete = true;
    return c;
  }

  std::vector<Model> run(const Candidates* shared)
  {
    Candidates own;

    if (!shared)
    {
      ProgressMute mute(*this);

      own = computeCandidates();

      if (!own.complete)
      {
        return results_;
      }

      shared = &own;
    }

    for (int refin = 0; (refin <= 1) && !stopped_; refin++)
    {
      evaluateCandidates(*shared, refin != 0);
    }

    return results_;
  }

private:
  // One difference per extra sample of an already-seen length (each against
  // the first sample of that length), so the differences are independent.
  void buildDiffs()
  {
    std::map<std::size_t, std::size_t> first_of_len;

    for (std::size_t k = 0; k < samples_.size(); k++)
    {
      auto len = samples_[k].data.size();
      auto it = first_of_len.find(len);

      if (it == first_of_len.end())
      {
        first_of_len[len] = k;
        continue;
      }

      const auto& a = samples_[it->second];
      const auto& b = samples_[k];
      Diff d;

      d.crc = a.crc ^ b.crc;

      std::size_t i = 0;

      while ((i < len) && (a.data[i] == b.data[i]))
      {
        i++;   // leading zero bytes keep a zero register zero: drop them
      }

      for (; i < len; i++)
      {
        d.data.push_back(a.data[i] ^ b.data[i]);
      }

      if (d.data.empty() && (d.crc == 0))
      {
        continue;   // duplicate sample, no information
      }

      diffs_.push_back(std::move(d));
    }
  }

  // one sample per distinct length, shortest first
  void buildLengthRepresentatives()
  {
    std::map<std::size_t, std::size_t> first_of_len;

    for (std::size_t k = 0; k < samples_.size(); k++)
    {
      first_of_len.emplace(samples_[k].data.size(), k);
    }

    for (const auto& kv : first_of_len)
    {
      reps_.push_back(kv.second);
    }
  }

  // A_k = d_k(x) * x^w + R(c_k), which is congruent to I*x^(8 n_k) + R(F) mod P
  BigPoly polyA(std::size_t k, bool refin, bool refout, u64 extra = 0) const
  {
    const auto& s = samples_[k];
    u64 t = (refout ? reflectBits(s.crc, w_) : s.crc) ^ extra;

    return buildQ(s.data.data(), s.data.size(), w_, t, refin);
  }

  // gcd of polynomials that every valid P must divide; empty if no usable
  // constraint exists. See the overview, 1a and 1b, for the derivations.
  // Extra samples only add constraints, so the gcd only gets smaller and
  // the candidate list shorter.
  BigPoly constraintGcd(bool refin, bool refout) const
  {
    BigPoly g;

    // same-length pairs: init and xorout cancel
    for (const auto& d : diffs_)
    {
      u64 t = refout ? reflectBits(d.crc, w_) : d.crc;

      g = polyGcd(g, buildQ(d.data.data(), d.data.size(), w_, t, refin));
    }

    // three or more distinct lengths: with V_k = A_k + A_0 and
    // E_k = 1 + x^(8(n_k - n_0)), the init term cancels in V_j*E_k + V_k*E_j.
    // The common factor x^(8 n_0) has been divided out (P is odd, so it can
    // not matter); using the shortest length as base keeps every E_k a true
    // polynomial. One polynomial per extra length, all against base and j.
    if (reps_.size() >= 3)
    {
      std::size_t base = reps_[0];
      std::size_t j = reps_[1];
      BigPoly a0 = polyA(base, refin, refout);
      BigPoly vj = polyA(j, refin, refout);

      xorInto(vj, a0);

      std::size_t dj = 8 * (samples_[j].data.size() - samples_[base].data.size());

      for (std::size_t r = 2; r < reps_.size(); r++)
      {
        std::size_t k = reps_[r];
        std::size_t dk = 8 * (samples_[k].data.size() - samples_[base].data.size());
        BigPoly vk = polyA(k, refin, refout);

        xorInto(vk, a0);

        BigPoly wpoly = vj;

        xorInto(wpoly, shiftLeft(vj, dk));
        xorInto(wpoly, vk);
        xorInto(wpoly, shiftLeft(vk, dj));
        g = polyGcd(g, wpoly);

        if (stopped_ || (opt_.shouldStop && opt_.shouldStop()))
        {
          break;
        }
      }
    }

    return g;
  }

  // gcd for fixed init/xorout: P | d_k x^w + I x^(8 n_k) + R(c_k) + R(F)
  // (overview, 1c). Used only when the samples cannot eliminate I and F.
  BigPoly fixedInitXoroutGcd(bool refin, bool refout, u64 init, u64 xorout) const
  {
    BigPoly g;
    u64 rf = refout ? reflectBits(xorout, w_) : xorout;

    for (std::size_t k = 0; k < samples_.size(); k++)
    {
      BigPoly p = polyA(k, refin, refout, rf);

      xorInto(p, shiftLeft(BigPoly{ init }, 8 * samples_[k].data.size()));
      g = polyGcd(g, p);
    }

    return g;
  }

  // Candidate polys dividing g. Returns false when scanning the range is the
  // better (or only) option.
  bool candidatesFromGcd(const BigPoly& g, std::vector<u64>& out)
  {
    if (opt_.disableFactoring || g.empty())
    {
      return false;
    }

    int dg = degree(g);

    if (dg < w_)
    {
      return true;   // no degree-w divisor at all
    }

    // factoring costs ~ w * dg^2 / 64 word operations, scanning ~ dg per
    // poly: only scan when the user's range is so small that it is cheaper
    if (double(w_) * double(dg) / 64.0 > double(oddCount_))
    {
      return false;
    }

    std::vector<Factor> factors;

    if (!smallFactors(g, w_, [this]() { return checkStop(); }, factors))
    {
      return true;   // stopped; the caller notices via checkStop()
    }

    return enumerateDivisors(factors, w_, lo_, hi_, out);
  }

  // Run steps 2-3 for every candidate inside this searcher's [lo_, hi_]
  // (a worker thread may only own a slice of the shared candidate list).
  void evaluateCandidates(const Candidates& c, bool refin)
  {
    const bool* need = c.needScan[refin ? 1 : 0];

    for (int refout = 0; refout <= 1; refout++)
    {
      if (need[refout])
      {
        continue;   // covered by the scan below
      }

      const auto& polys = c.polys[refin ? 1 : 0][refout];
      bool ro[2] = { refout == 0, refout == 1 };
      u64 done = 0;

      // only the part of the shared candidate list inside this range
      for (auto it = std::lower_bound(polys.begin(), polys.end(), lo_);
           (it != polys.end()) && (*it <= hi_); ++it)
      {
        if ((((++done) % kStopCheckInterval) == 0) && checkStop())
        {
          return;
        }

        evaluate(*it, refin, ro);
      }
    }

    if (need[0] || need[1])
    {
      scan(refin, need);
    }
    else
    {
      reportProgress(refin, 1.0);
    }
  }

  // Exhaustive scan over the poly range, filtered by difference messages.
  // Fallback only. For each odd poly the homogeneous CRC of every difference
  // must equal R(c_a ^ c_b) (overview, 1a); computing it once serves both
  // refout values, which only differ in R. Survivors go to evaluate().
  void scan(bool refin, const bool need[2])
  {
    u64 done = 0;

    for (u64 p = lo_;; p += 2)
    {
      if (((++done) % kStopCheckInterval) == 0)
      {
        if (checkStop())
        {
          return;
        }

        reportProgress(refin, double(done) / double(oddCount_));
      }

      bool ro[2] = { need[0], need[1] };

      if (!diffs_.empty())
      {
        Field f(w_, p);
        Homog h(f, refin);

        for (const auto& d : diffs_)
        {
          u64 hv = h.run(d.data.data(), d.data.size());

          ro[0] = ro[0] && (hv == d.crc);
          ro[1] = ro[1] && (hv == reflectBits(d.crc, w_));

          if (!ro[0] && !ro[1])
          {
            break;
          }
        }
      }

      if (ro[0] || ro[1])
      {
        evaluate(p, refin, ro);
      }

      if (hi_ - p < 2)
      {
        break;
      }
    }

    reportProgress(refin, 1.0);
  }

  // Solve init/xorout for a candidate poly and report verified models.
  // Overview, steps 2 and 3: hv_[k] = H(d_k), xv_[k] = X_k = x^(8 n_k) mod P
  // (shared by samples of equal length), then per refout the linear system.
  void evaluate(u64 poly, bool refin, const bool refouts[2])
  {
    Field f(w_, poly);
    Homog h(f, refin);
    std::size_t m = samples_.size();

    for (std::size_t k = 0; k < m; k++)
    {
      const auto& s = samples_[k];
      std::size_t same = k;

      hv_[k] = h.run(s.data.data(), s.data.size());

      for (std::size_t j = 0; j < k; j++)
      {
        if (samples_[j].data.size() == s.data.size())
        {
          same = j;
          break;
        }
      }

      xv_[k] = (same < k) ? xv_[same] : f.xPow8n(s.data.size());
    }

    for (int refout = 0; refout <= 1; refout++)
    {
      if (!refouts[refout])
      {
        continue;
      }

      auto R = [&](u64 v) {
          return refout ? reflectBits(v, w_) : v;
        };

      for (std::size_t k = 0; k < m; k++)
      {
        yv_[k] = R(samples_[k].crc) ^ hv_[k];   // = I * x^(8n_k) ^ R(F)
      }

      // Cheap necessary condition before Gaussian elimination: if
      // I*Y1 = Z1 and I*Y2 = Z2 (mod P) then Z1*Y2 == Z2*Y1 (mod P),
      // because both sides equal I*Y1*Y2. Two w-bit multiplications reject
      // almost every wrong poly in the scan path.
      bool consistent = true;

      for (std::size_t k = 2; (k < m) && consistent; k++)
      {
        u64 y1 = xv_[1] ^ xv_[0];
        u64 z1 = yv_[1] ^ yv_[0];
        u64 yk = xv_[k] ^ xv_[0];
        u64 zk = yv_[k] ^ yv_[0];

        consistent = (f.mulmod(z1, yk) == f.mulmod(zk, y1));
      }

      if (!consistent)
      {
        continue;
      }

      std::vector<u64> inits;

      if (!solveInit(f, inits))
      {
        continue;
      }

      for (u64 init : inits)
      {
        u64 xorout = R(yv_[0] ^ f.mulmod(init, xv_[0]));

        if (restricted_ && !(((init == 0) || (init == mask_)) && ((xorout == 0) || (xorout == mask_))))
        {
          continue;
        }

        Model model{ w_, poly, init, xorout, refin, refout != 0 };

        if (verify(model))
        {
          addResult(model);
        }
      }
    }
  }

  // Gaussian elimination over GF(2) for I * (X_k ^ X_0) = y_k ^ y_0.
  //
  // With Y = X_k ^ X_0 and Z = y_k ^ y_0, "I -> I*Y mod P" is linear in the
  // bits of I: I = sum_b I_b x^b gives I*Y = sum_b I_b (Y x^b mod P). So the
  // matrix column b is Y * x^b mod P, and row j (bit j of the product) is
  // one equation  sum_b col_b[j] * I_b = Z[j]. Each sample k >= 1 adds w
  // equations; same-length samples have Y = 0 and must have Z = 0.
  //
  // Rows are w-bit masks. They are kept in echelon form indexed by their
  // highest set bit: a new row is reduced by existing pivots until it gets a
  // new leading bit (becomes a pivot), becomes 0 (redundant) or becomes
  // "0 = 1" (no solution: this poly is impossible). Bits without a pivot are
  // free variables; each assignment of them gives one solution.
  //
  // Found init values go to inits. Returns false if there is no solution.
  bool solveInit(const Field& f, std::vector<u64>& inits)
  {
    std::array<u64, 64> pivot_coef{};
    std::array<bool, 64> pivot_rhs{};
    std::array<bool, 64> has_pivot{};

    for (std::size_t k = 1; k < xv_.size(); k++)
    {
      u64 Y = xv_[k] ^ xv_[0];
      u64 Z = yv_[k] ^ yv_[0];

      if (Y == 0)
      {
        if (Z != 0)
        {
          return false;   // same-length samples that disagree
        }

        continue;
      }

      // column b of the "multiply by Y" matrix is Y * x^b mod P
      std::array<u64, 64> col{};
      u64 c = Y;

      for (int b = 0; b < w_; b++)
      {
        col[b] = c;
        c = f.timesX(c);
      }

      for (int j = 0; j < w_; j++)
      {
        u64 coef = 0;
        bool rhs = ((Z >> j) & 1) != 0;

        for (int b = 0; b < w_; b++)
        {
          coef |= ((col[b] >> j) & 1) << b;
        }

        // insert into echelon form, keyed by highest set bit
        while (coef)
        {
          int top = 63 - std::countl_zero(coef);

          if (!has_pivot[top])
          {
            pivot_coef[top] = coef;
            pivot_rhs[top] = rhs;
            has_pivot[top] = true;
            break;
          }

          coef ^= pivot_coef[top];
          rhs ^= pivot_rhs[top];
        }

        if (!coef && rhs)
        {
          return false;   // inconsistent
        }
      }
    }

    std::vector<int> free_bits;
    u64 free_mask = 0;

    for (int b = 0; b < w_; b++)
    {
      if (!has_pivot[b])
      {
        free_bits.push_back(b);
        free_mask |= u64(1) << b;
      }
    }

    // pivot rows only reference lower bits, so solve from bit 0 upwards:
    // x_b = rhs_b ^ (parity of the row's other bits already set in x)
    auto solve = [&](u64 free_assign) {
        u64 x = free_assign;

        for (int b = 0; b < w_; b++)
        {
          if (has_pivot[b])
          {
            u64 others = pivot_coef[b] & ~(u64(1) << b);
            bool v = pivot_rhs[b] ^ (std::popcount(others & x) & 1);

            x |= u64(v) << b;
          }
        }

        return x;
      };

    auto satisfies = [&](u64 x) {
        return solve(x & free_mask) == x;
      };

    int n_free = int(free_bits.size());

    // too little information (or too many free bits to list): only offer
    // the common values 0 and all-ones, if they solve the system
    if (restricted_ || (n_free > opt_.maxFreeInitBits))
    {
      for (u64 cand : { u64(0), mask_ })
      {
        if (satisfies(cand) && (std::find(inits.begin(), inits.end(), cand) == inits.end()))
        {
          inits.push_back(cand);
        }
      }

      if (inits.empty() && !restricted_)
      {
        inits.push_back(solve(0));
      }

      return true;
    }

    for (u64 i = 0; i < (u64(1) << n_free); i++)
    {
      u64 assign = 0;

      for (int j = 0; j < n_free; j++)
      {
        if ((i >> j) & 1)
        {
          assign |= u64(1) << free_bits[j];
        }
      }

      inits.push_back(solve(assign));
    }

    // If every null-space vector e is a fixed point of one byte step
    // (e * x^8 == e mod P, e.g. any P divisible by x+1), then (I, F) and
    // (I^e, F^R(e)) give identical CRCs for every message: they are the same
    // algorithm. Report a single canonical representative in that case.
    //
    // Reason: the register difference e is then the same after any number
    // of bytes, so it reaches the output as the constant R(e) and is absorbed
    // by xorout. This is the 0xC001 "eigenvector" case of Ewing's essay
    // (CRC-16/ARC: init 0x0000 and 0x8003 are the same algorithm).
    // Otherwise the free bits are a real ambiguity of the data and all
    // solutions are reported.
    if (n_free > 0)
    {
      u64 base = solve(0);
      u64 x8 = f.xPow8n(1);
      bool equivalent = true;

      for (int b : free_bits)
      {
        u64 e = solve(u64(1) << b) ^ base;

        if (f.mulmod(e, x8) != e)
        {
          equivalent = false;
          break;
        }
      }

      if (equivalent)
      {
        u64 canonical = *std::min_element(inits.begin(), inits.end());

        if (std::find(inits.begin(), inits.end(), mask_) != inits.end())
        {
          canonical = mask_;
        }

        if (std::find(inits.begin(), inits.end(), u64(0)) != inits.end())
        {
          canonical = 0;
        }

        inits.assign(1, canonical);
      }
    }

    return true;
  }

  bool verify(const Model& model) const
  {
    for (const auto& s : samples_)
    {
      if (computeCrc(model, s.data.data(), s.data.size()) != s.crc)
      {
        return false;
      }
    }

    return true;
  }

  void addResult(const Model& model)
  {
    if (std::find(results_.begin(), results_.end(), model) != results_.end())
    {
      return;
    }

    results_.push_back(model);

    if (onFound_)
    {
      onFound_(model);
    }
  }

  // Planning done inside search() must not report its own progress scale.
  struct ProgressMute
  {
    explicit ProgressMute(Searcher& s)
      : s_(s)
    {
      s_.muteProgress_ = true;
    }

    ~ProgressMute()
    {
      s_.muteProgress_ = false;
    }

    Searcher& s_;
  };

  bool checkStop()
  {
    if (!stopped_ && opt_.shouldStop && opt_.shouldStop())
    {
      stopped_ = true;
    }

    return stopped_;
  }

  void reportProgress(bool refin, double frac)
  {
    if (opt_.progress && !muteProgress_)
    {
      opt_.progress(((refin ? 1.0 : 0.0) + frac) / 2.0);
    }
  }

  std::vector<Sample>                      samples_;
  const SearchOptions&                     opt_;
  std::function<void(const Model&)>        onFound_;
  int                                      w_ = 0;
  u64                                      mask_ = 0;
  u64                                      lo_ = 0;
  u64                                      hi_ = 0;
  u64                                      oddCount_ = 0;
  bool                                     restricted_ = false;
  bool                                     stopped_ = false;
  bool                                     muteProgress_ = false;
  std::vector<Diff>                        diffs_;
  std::vector<std::size_t>                 reps_;
  std::vector<u64>                         hv_;
  std::vector<u64>                         xv_;
  std::vector<u64>                         yv_;
  std::vector<Model>                       results_;
};
} // namespace


uint64_t
widthMask(int width)
{
  return (width >= 64) ? ~u64(0) : ((u64(1) << width) - 1);
}


uint64_t
reflectBits(uint64_t value, int width)
{
  // Reflect the low `width` bits. Bit-reverse all 64 bits with the 8-bit
  // table, then right-shift so only the `width` reflected bits remain (the
  // bit-serial loop this replaces took `width` iterations; this is 8 lookups).
  // The low bits are masked first so the result matches for any input, not
  // just for already-masked register/CRC values. A width of zero (or less)
  // reflects nothing; keep the original bit-serial behaviour of returning 0
  // rather than shifting by 64.
  if (width <= 0) return 0;
  const u64 mask = (width >= 64) ? ~u64(0) : ((u64(1) << width) - 1);
  value &= mask;

  const u64 r = (u64(kRev8[value & 0xFF]) << 56) |
                (u64(kRev8[(value >> 8) & 0xFF]) << 48) |
                (u64(kRev8[(value >> 16) & 0xFF]) << 40) |
                (u64(kRev8[(value >> 24) & 0xFF]) << 32) |
                (u64(kRev8[(value >> 32) & 0xFF]) << 24) |
                (u64(kRev8[(value >> 40) & 0xFF]) << 16) |
                (u64(kRev8[(value >> 48) & 0xFF]) << 8) |
                u64(kRev8[(value >> 56) & 0xFF]);

  return r >> (64 - width);
}


// Reference Rocksoft CRC, the "direct" form of Ross Williams' model: start
// with init in the register, feed the (optionally bit-reversed) bytes, then
// reflect if refout and XOR with xorout. This is the definition every
// search result is checked against.
uint64_t
computeCrc(const Model& model, const uint8_t* data, std::size_t len)
{
  Field f(model.width, model.poly & widthMask(model.width));
  Homog h(f, model.refin);
  u64 reg = h.run(data, len, model.init & f.mask);

  if (model.refout)
  {
    reg = reflectBits(reg, model.width);
  }

  return (reg ^ model.xorout) & f.mask;
}


namespace detail
{
namespace
{
BigPoly
randomPoly(std::mt19937_64& rng, int bits)
{
  BigPoly a(std::size_t((bits + 63) / 64), 0);

  for (auto& x : a)
  {
    x = rng();
  }

  if (bits % 64)
  {
    a.back() &= (u64(1) << (bits % 64)) - 1;
  }

  a.back() |= u64(1) << ((bits - 1) % 64);   // exact degree bits-1
  trim(a);
  return a;
}


BigPoly
naiveMul(const BigPoly& a, const BigPoly& b)
{
  BigPoly r;

  for (int bit = 0; bit <= degree(b); bit++)
  {
    if ((b[bit / 64] >> (bit % 64)) & 1)
    {
      xorInto(r, shiftLeft(a, bit));
    }
  }

  return r;
}


bool
sameFactors(std::vector<Factor> a, std::vector<Factor> b)
{
  auto less = [](const Factor& x, const Factor& y) {
      return x.poly < y.poly;
    };

  std::sort(a.begin(), a.end(), less);
  std::sort(b.begin(), b.end(), less);

  if (a.size() != b.size())
  {
    return false;
  }

  for (std::size_t i = 0; i < a.size(); i++)
  {
    if ((a[i].poly != b[i].poly) || (a[i].deg != b[i].deg) || (a[i].mult != b[i].mult))
    {
      return false;
    }
  }

  return true;
}
} // namespace


bool
selfTest()
{
  std::mt19937_64 rng(77);

  // multiplication: basecases and Karatsuba against shift-and-xor
  for (int iter = 0; iter < 60; iter++)
  {
    BigPoly a = randomPoly(rng, 1 + int(rng() % 9000));
    BigPoly b = randomPoly(rng, 1 + int(rng() % 9000));
    BigPoly want = naiveMul(a, b);
    BigPoly sw(a.size() + b.size() + 1, 0);

    mulBasecaseSw(a.data(), int(a.size()), b.data(), int(b.size()), sw.data());
    trim(sw);

    if ((polyMul(a, b) != want) || (sw != want))
    {
      return false;
    }
  }

  // reductions: windowed (with quotient) and Barrett against bit-serial
  for (int iter = 0; iter < 30; iter++)
  {
    BigPoly m = randomPoly(rng, 2 + int(rng() % 12000));
    int dm = degree(m);
    BigPoly a = randomPoly(rng, 1 + int(rng() % (2 * dm)));
    BigPoly want = a;
    BigPoly want_q;

    polyReduce(want, m, &want_q);

    BigPoly r1 = a;
    BigPoly q1;
    ModReducer win(m);

    win.reduce(r1, &q1);

    BigPoly r2 = a;
    Reducer red(m);

    red.reduce(r2);

    if ((r1 != want) || (q1 != want_q) || (r2 != want))
    {
      return false;
    }
  }

  // blocked distinct-degree factorization against the unblocked one, on
  // polynomials large enough to use Barrett reduction
  for (int iter = 0; iter < 4; iter++)
  {
    BigPoly G = randomPoly(rng, 5000 + int(rng() % 4000));

    // plant some small factors, one of them repeated
    for (int k = 0; k < 6; k++)
    {
      BigPoly f = randomPoly(rng, 2 + int(rng() % 40));

      f[0] |= 1;
      G = polyMul(G, f);

      if (k == 0)
      {
        G = polyMul(G, f);
      }
    }

    std::vector<Factor> blocked;
    std::vector<Factor> plain;

    if (!smallFactors(G, 48, {}, blocked, 16) || !smallFactors(G, 48, {}, plain, 1) ||
        !sameFactors(blocked, plain))
    {
      return false;
    }

    // every reported factor must actually divide G with its multiplicity
    for (const auto& f : blocked)
    {
      BigPoly fp{ u64(f.poly), u64(f.poly >> 64) };
      BigPoly pw{ 1 };

      trim(fp);

      for (int k = 0; k < f.mult; k++)
      {
        pw = polyMul(pw, fp);
      }

      BigPoly rem = G;

      polyReduce(rem, pw, nullptr);

      if (!rem.empty())
      {
        return false;
      }
    }
  }

  return true;
}
} // namespace detail


// Counts independent constraints the same way the search builds them:
// every extra sample of a seen length gives one difference (1a), every
// length beyond the second gives one more polynomial (1b); in the
// restricted case each sample gives one (1c). One constraint of degree
// ~8n has many degree-w divisors by chance, two rarely share any.
InputAssessment
assessInput(const std::vector<Sample>& samples)
{
  // group distinct samples by length (exact duplicates carry no information)
  std::map<std::size_t, std::vector<const Sample*>> by_len;
  std::size_t m = 0;

  for (const auto& s : samples)
  {
    auto& group = by_len[s.data.size()];
    bool duplicate = std::any_of(group.begin(), group.end(), [&](const Sample* o) {
        return (o->data == s.data) && (o->crc == s.crc);
      });

    if (!duplicate)
    {
      group.push_back(&s);
      m++;
    }
  }

  std::size_t lengths = by_len.size();
  std::size_t pairs = m - lengths;   // independent same-length differences
  InputAssessment a;

  a.initRestricted = (m == 1) || ((m == 2) && (lengths == 2));
  a.initUndetermined = (m >= 2) && (lengths == 1);

  std::size_t constraints = a.initRestricted ? m : pairs + ((lengths >= 3) ? lengths - 2 : 0);

  a.polyWeak = constraints < 2;
  return a;
}


Candidates
findCandidates(const std::vector<Sample>& samples, const SearchOptions& options)
{
  Searcher s(samples, options, {});

  if (!s.prepare())
  {
    Candidates empty;

    empty.complete = true;
    return empty;
  }

  return s.computeCandidates();
}


std::vector<Model>
search(const std::vector<Sample>& samples, const SearchOptions& options,
       const std::function<void(const Model&)>& onFound, const Candidates* candidates)
{
  Searcher s(samples, options, onFound);

  if (!s.prepare())
  {
    return {};
  }

  return s.run(candidates);
}
} // namespace crcreveng
