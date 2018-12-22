#ifndef CRC_UTILS_H
#define CRC_UTILS_H

#include <stdint.h>
#include <inttypes.h>
#include <limits.h>

#define BITS64     (sizeof(uint64_t) * CHAR_BIT)
#define BITS128    (sizeof(uint64_t) * CHAR_BIT * 2)

#ifdef __cplusplus
extern "C" {
#endif

#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
  TypeName(const TypeName&) = delete;      \
  TypeName&operator=(const TypeName&) = delete

void bitShiftLeft128(uint64_t *ah, uint64_t *al, const uint8_t n);
void bitShiftRight128(uint64_t *ah, uint64_t *al, const uint8_t n);
void reflectByte(uint8_t *a);
void reflectBits64(uint64_t *a, const uint8_t n);
void reflectBits128(uint64_t *ah, uint64_t *al, const uint8_t n);

/**
 * https://en.wikipedia.org/wiki/Mathematics_of_cyclic_redundancy_checks
 */
void polyNormalReverse64(uint64_t *a, const uint8_t w);
void polyReverseNormal64(uint64_t *a, const uint8_t w);

void polyNormalReciprocal64(uint64_t *a, const uint8_t w);
void polyReciprocalNormal64(uint64_t *a, const uint8_t w);

void polyNormalKoopman64(uint64_t *a, const uint8_t w);
void polyKoopmanNormal64(uint64_t *a, const uint8_t w);

void polyNormalReverse128(uint64_t *ah, uint64_t *al, const uint8_t w);
void polyReverseNormal128(uint64_t *ah, uint64_t *al, const uint8_t w);

void polyNormalReciprocal128(uint64_t *ah, uint64_t *al, const uint8_t w);
void polyReciprocalNormal128(uint64_t *ah, uint64_t *al, const uint8_t w);

void polyNormalKoopman128(uint64_t *ah, uint64_t *al, const uint8_t w);
void polyKoopmanNormal128(uint64_t *ah, uint64_t *al, const uint8_t w);

void printBinary(uint64_t a);

#ifdef __cplusplus
}
#endif

#endif // ifndef CRC_UTILS_H
