// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

/*
 * crc_reveng.h -- recover CRC parameters (poly, init, xorout, refin, refout)
 *                 from sample messages with known CRC values.
 *
 * Theory (see G. Ewing, “CRC Reverse Engineering”, linked in README.md):
 *
 *   Every Rocksoft-model CRC is affine over GF(2). Working in the canonical
 *   (non-reflected, "direct") register domain, for a message d of n bytes:
 *
 *       R(crc) = H(d) ^ I*x^(8n) mod P ^ R(F)
 *
 *   where H(d) = d(x)*x^w mod P is the homogeneous CRC (init = xorout = 0),
 *   I = init, F = xorout and R = reflect-if-refout (an involution).
 *
 *   1. Polynomial: every valid P divides a set of polynomials computable
 *      from the samples alone (init and xorout cancel out of them):
 *        - same-length pair a,b:  (d_a^d_b)(x)*x^w + R(c_a^c_b)
 *        - three distinct lengths 0,j,k: with A_k = d_k(x)*x^w + R(c_k),
 *          V_k = A_k + A_0 and E_k = 1 + x^(8(n_k - n_0)):
 *              V_j*E_k + V_k*E_j
 *        - 1-2 samples (init/xorout restricted to 0 / all-ones):
 *              d_k(x)*x^w + I*x^(8 n_k) + R(c_k) + R(F)
 *      P divides their gcd G. G is factored (distinct-degree + equal-degree
 *      factorization, factors of degree <= w only) and the degree-w divisors
 *      are enumerated, so no brute force over the poly range is needed even
 *      for 64-bit CRCs. A range scan remains as a fallback when the range is
 *      tiny or G has too many small factors.
 *   2. Init: subtracting sample 0 from sample k leaves the linear system
 *      I*(x^(8 n_k) ^ x^(8 n_0)) = R(c_k)^R(c_0)^H(d_k)^H(d_0)  (mod P),
 *      solved by Gaussian elimination over GF(2).
 *   3. Xorout follows from sample 0. Every model is verified on all samples.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace crcreveng
{
struct Sample
{
  std::vector<uint8_t> data;   // message bytes (CRC excluded)
  uint64_t             crc;    // CRC value of the message
};


struct Model
{
  int      width  = 0;
  uint64_t poly   = 0;        // normal (MSB-first) representation, without x^width
  uint64_t init   = 0;        // Rocksoft initial register value
  uint64_t xorout = 0;
  bool     refin  = false;
  bool     refout = false;

  bool operator==(const Model&) const = default;
};


struct SearchOptions
{
  int      width     = 0;
  uint64_t polyStart = 0;     // inclusive
  uint64_t polyEnd   = 0;     // inclusive

  // Called periodically; return true to abort the search.
  std::function<bool()>       shouldStop;

  // Called periodically with the fraction [0, 1] of the work done.
  std::function<void(double)> progress;

  // When the init value is only partially determined by the samples, all
  // solutions are enumerated if there are at most this many free bits.
  // Otherwise only init = 0 and init = all-ones are reported.
  int maxFreeInitBits = 8;

  // Testing/diagnostics: always scan the poly range instead of factoring.
  bool disableFactoring = false;
};


uint64_t widthMask(int width);
uint64_t reflectBits(uint64_t value, int width);

// Reference Rocksoft-model CRC.
uint64_t computeCrc(const Model& model, const uint8_t* data, std::size_t len);

// Poly candidates for each (refin, refout) combination, produced by
// factoring. This is the expensive part of a search and depends only on the
// samples and the overall poly range, so it can be computed once and shared
// by several searches over sub-ranges (e.g. one per worker thread).
struct Candidates
{
  std::vector<uint64_t> polys[2][2];           // [refin][refout], sorted
  bool                  needScan[2][2] = {};   // scan the range instead
  bool                  complete = false;      // false if stopped early
};

// options.progress reports the fraction of the factoring work done.
Candidates findCandidates(const std::vector<Sample>& samples, const SearchOptions& options);

// Returns every model in the poly range that reproduces the CRC of every
// sample. onFound (optional) is invoked as soon as each model is found.
// candidates (optional) must come from findCandidates() over a range that
// contains options' range; otherwise they are computed here.
//
// Ambiguity rules, since some inputs cannot determine every parameter:
//  - 1 sample, or 2 samples of different lengths: init and xorout are
//    restricted to 0 or all-ones (otherwise every poly would match).
//  - All samples of the same length: init cannot be separated from xorout,
//    so models with init = 0 and init = all-ones are reported.
std::vector<Model> search(const std::vector<Sample>&             samples,
                          const SearchOptions&                   options,
                          const std::function<void(const Model&)>& onFound = {},
                          const Candidates*                        candidates = nullptr);

// How well a set of samples can pin down a CRC model. Some inputs are
// mathematically ambiguous; callers can use this to tell the user what
// extra data would help.
struct InputAssessment
{
  // 1 sample, or 2 of different lengths: only init/xorout values of 0 or
  // all-ones are considered.
  bool initRestricted = false;

  // all samples have the same length: init cannot be separated from xorout,
  // so models with init 0 and all-ones are reported.
  bool initUndetermined = false;

  // fewer than two independent constraints on the polynomial: some of the
  // results may be coincidental matches.
  bool polyWeak = false;
};

InputAssessment assessInput(const std::vector<Sample>& samples);

namespace detail
{
// Internal arithmetic checks (multiplication, reductions, factoring) against
// simple reference implementations. Used by the unit tests.
bool selfTest();
} // namespace detail
} // namespace crcreveng
