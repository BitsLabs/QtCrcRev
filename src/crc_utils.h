// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <QtGlobal>
#include <QString>
#include <boost/multiprecision/cpp_int.hpp>

#define BITS64     (sizeof(quint64) * CHAR_BIT)
#define BITS128    (sizeof(quint64) * CHAR_BIT * 2)

#define GEN_MASK64(val)    ((((Q_UINT64_C(1) << (val - 1)) - 1) << 1) | 1)

namespace utils {
using uint128_t = boost::multiprecision::uint128_t;

uint128_t              reflect128(uint128_t data, quint8 width);

uint128_t              polyNormal2Reversed128(const uint128_t& p, const quint8 w);
uint128_t              polyReversed2Normal128(const uint128_t& p, const quint8 w);

uint128_t              polyNormal2Reciprocal128(const uint128_t& p, const quint8 w);
uint128_t              polyReciprocal2Normal128(const uint128_t& p, const quint8 w);

uint128_t              polyNormal2Koopman128(const uint128_t& p, const quint8 w);
uint128_t              polyKoopman2Normal128(const uint128_t& p, const quint8 w);

uint128_t              NondirectInit2DirectInit128(const uint128_t& p, const uint128_t& i, const quint8& w);
uint128_t              DirectInit2NondirectInit128(const uint128_t& p, const uint128_t& i, const quint8& w);

void                   printBinary(quint64 a);
bool                   hexString2Poly(const QString& ps, quint64& ph, quint64& pl);
uint128_t              hexStringtoUint128(bool& ok, const QString& str);
QString                uint128ToHexString(const uint128_t& data, const quint8 bits);
uint128_t              compose128(quint64 msb, quint64 lsb);
uint128_t              reverse128(const uint128_t x, unsigned n);
void                   decompose128(const uint128_t& x, quint64& msb, quint64& lsb);
void                   hexdump2(const QByteArray& iba, QByteArray& oba);
quint64                extractCrcValue(const QByteArray& ba, const int width);
QString                secondsToDhms(quint64 duration);

QByteArray             AsciiString2BinaryStr(const QByteArray& ba);
QByteArray             AsciiBinaryStr2HexStr(const QByteArray& ba);
QString                Bytes2BinaryStr(const QByteArray& ba);
QString                HexString2BinaryStr(const QString hexstr);
} // namespace utils
