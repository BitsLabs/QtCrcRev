#ifndef CRC_UTILS_H
#define CRC_UTILS_H

#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <QtGlobal>
#include <QString>
#include <boost/multiprecision/cpp_int.hpp>

#define BITS64     (sizeof(quint64) * CHAR_BIT)
#define BITS128    (sizeof(quint64) * CHAR_BIT * 2)

namespace utils {
void    bitShiftLeft128(quint64 &ph, quint64 &pl, const quint8 n);
void    bitShiftRight128(quint64 &ph, quint64 &pl, const quint8 n);
void    reflectByte(quint8 &a);
#if 1
void    reflect64_internal(quint64 &a, const quint8 n);
#endif
quint64 reflect64(const quint64 a, const quint8 n);
void    reflect128(quint64 &ph, quint64 &pl, const quint8 n);

/**
 * https://en.wikipedia.org/wiki/Mathematics_of_cyclic_redundancy_checks
 */
void                             polyNormal2Reversed64(quint64 &a, const quint8 w);
void                             polyReversed2Normal64(quint64 &a, const quint8 w);
void                             polyNormal2Reciprocal64(quint64 &a, const quint8 w);
void                             polyReciprocal2Normal64(quint64 &a, const quint8 w);
void                             polyNormal2Koopman64(quint64 &a, const quint8 w);
void                             polyKoopman2Normal64(quint64 &a, const quint8 w);
void                             polyReversed2Normal128(quint64 &ph, quint64 &pl, const quint8 w);
void                             polyNormal2Reciprocal128(quint64 &ph, quint64 &pl, const quint8 w);
void                             polyReciprocal2Normal128(quint64 &ph, quint64 &pl, const quint8 w);
void                             polyNormal2Koopman128(quint64 &ph, quint64 &pl, const quint8 w);
void                             polyKoopman2Normal128(quint64 &ph, quint64 &pl, const quint8 w);
void                             polyDirect2Indirect64(quint64 &a, const quint8 w);
void                             polyIndirect2Direct64(quint64 &a, const quint8 w);
boost::multiprecision::uint128_t reflect128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t polyNormal2Reversed128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t polyReversed2Normal128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t polyNormal2Reciprocal128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t polyReciprocal2Normal128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t polyNormal2Koopman128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t polyKoopman2Normal128(const boost::multiprecision::uint128_t &p, const quint8 w);
boost::multiprecision::uint128_t NondirectInit2DirectInit128(const boost::multiprecision::uint128_t &p,
                                                             const boost::multiprecision::uint128_t &i,
                                                             const quint8                           &w);
boost::multiprecision::uint128_t DirectInit2NondirectInit128(const boost::multiprecision::uint128_t &p,
                                                             const boost::multiprecision::uint128_t &i,
                                                             const quint8                           &w);
void                             printBinary(quint64 a);
QString                          poly2HexString(const quint64 &ph, const quint64 &pl);
bool                             hexString2Poly(const QString &ps, quint64 &ph, quint64 &pl);
boost::multiprecision::uint128_t hexStringtoUint128(bool &ok, const QString &str);
QString                          uint128ToHexString(const boost::multiprecision::uint128_t &data, const quint8 bits);
boost::multiprecision::uint128_t swap128(boost::multiprecision::uint128_t x);
boost::multiprecision::uint128_t compose128(quint64 msb, quint64 lsb);
boost::multiprecision::uint128_t reverse128(const boost::multiprecision::uint128_t x, unsigned n);
void                             decompose128(const boost::multiprecision::uint128_t &x, quint64 &msb, quint64 &lsb);
void                             hexdump(void *addr, int size, int linechars, char *buffer);
void                             *requestMemory(std::size_t maxsize, std::size_t minsize, std::size_t &actualsize);
quint64                          extractCrcValue(char *data, const int len, const int width);
QString                          secondsToDhms(quint64 duration);
}
#endif
