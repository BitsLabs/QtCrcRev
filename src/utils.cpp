#include "utils.h"
#include <limits.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#define BITS64     (sizeof(uint64_t) * CHAR_BIT)
#define BITS128    (sizeof(uint64_t) * CHAR_BIT * 2)

void
bitShiftLeft128(uint64_t* ah, uint64_t* al, const uint8_t n)
{
    if (n == 0)
    {
        return;
    }

    if (n >= BITS128)
    {
        *ah = 0;
        *al = 0;
    }
    else if (n == BITS64)
    {
        *ah = *al;
        *al = 0;
    }
    else if (  (n > 0)
            && (n < BITS64))
    {
        *ah <<= n;
        *ah  |= (*al >> (BITS64 - n));
        *al <<= n;
    }
    else if (  (n > BITS64)
            && (n < BITS128))
    {
        *ah = (*al << (n - BITS64));
        *al = 0;
    }
} // bitShiftLeft128


void
bitShiftRight128(uint64_t* ah, uint64_t* al, const uint8_t n)
{
    if (n == 0)
    {
        return;
    }

    if (n >= BITS128)
    {
        *ah = 0;
        *al = 0;
    }
    else if (n == BITS64)
    {
        *al = *ah;
        *ah = 0;
    }
    else if (  (n > 0)
            && (n < BITS64))
    {
        *al >>= n;
        *al  |= (*ah << (BITS64 - n));
        *ah >>= n;
    }
    else if (  (n > BITS64)
            && (n < BITS128))
    {
        *al = (*ah >> (n - BITS64));
        *ah = 0;
    }
} // bitShiftRight128


void
reflectByte(uint8_t* a)
{
    uint8_t res = (*a) & 0x01;

    for (int i = 0; i < CHAR_BIT - 1; i++)
    {
        *a  >>= 1;
        res <<= 1;
        res  |= (*a & 0x01);
    }

    *a = res;
}


void
reflectBits64(uint64_t* a, const uint8_t n)
{
    if (  (n > BITS64)
       || (n == 0))
    {
        return;
    }

    uint64_t r = *a & 0x01ull;
    uint64_t u = (n == BITS64) ? 0 : ((*a) & ((~0x01ull) << n));

    for (uint8_t i = 0; i < n - 1; i++)
    {
        *a >>= 1;
        r    = (r << 1) | (*a & 0x01);
    }

    r |= u;
    *a = r;
}


void
reflectBits128(uint64_t* ah, uint64_t* al, const uint8_t n)
{
    if (  (n > BITS128)
       || (n == 0))
    {
        return;
    }

    if (  (n > 0)
       && (n <= BITS64))
    {
        reflectBits64(al, n);
        return;
    }
    else
    {
        // the (n -64 ) th bit of ah will exchange with 0th bit of al
        // the (n - 64 - i )th bit of ah will exchange with ith bit of al
        uint8_t left = n - BITS64;

        // re-compose a temp th,tl which includes the untouched part from ah/al
        // if n == 128, it means all bits will be exchanged
        uint64_t th = (n == BITS128) ? 0 : (((~0ull) << left) & (*ah));
        uint64_t tl = (n == BITS128) ? 0 : (((~0ull) << left) & (*al));
        uint64_t l1 = (0x01ull) << (left - 1);
        uint64_t r1 = 0x01ull;

        for (int i = 0; i < left; i++)
        {
            if (*ah & l1)
            {
                tl |= r1;
            }

            if (*al & r1)
            {
                th |= l1;
            }

            l1 >>= 1;
            r1 <<= 1;
        }

        // ah part is finished
        *ah = th;

        // now exchange the left part in al
        if (n == BITS128)
        {
            *al = tl;
        }
        else
        {
            // shift the untouched part in al to the most right and reflect it
            // then shift it back to right and OR it with previous reflected part
            uint64_t tl2 = tl >> left;
            reflectBits64(&tl2, BITS64 - left);
            tl2 <<= left;
            tl    = (tl & (~0x0ull) >> (BITS64 - left)) | tl2;
            *al   = tl;
        }

        // al is finished
    }
} // reflectBits128


/**
 *
 * 1 [0  0  0  1 |0  0  0  0 |0  0  1  0 |0  0  0  1]   Normal
 *   [     1     |     0     |     2     |     1    ]   Nibbles of Normal   0x1021
 *
 * [1  0  0  0 |0  1  0  0 |0  0  0  0 |1  0  0  0] 1   Reverse
 * [     8     |     4     |     0     |     8    ]     Nibbles of Reverse  0x8408
 *
 */
void
polyNormalReverse64(uint64_t* a, const uint8_t w)
{
    reflectBits64(a, w);
}


void
polyReverseNormal64(uint64_t* a, const uint8_t w)
{
    reflectBits64(a, w);
}


/**
 * 1 [0  0  0  1 |0  0  0  0 |0  0  1  0 |0  0  0  1]   Normal
 *   [     1     |     0     |     2     |     1    ]   Nibbles of Normal                 0x1021
 * [1  0  0  0 |0  1  0  0 |0  0  0  0 |1  0  0  0] 1   Reverse
 * [     8     |     4     |     0     |     8    ]     Nibbles of Reverse                0x8408
 *
 */
void
polyNormalReciprocal64(uint64_t* a, const uint8_t w)
{
    if (  (w == 0)
       || (w > 64))
    {
        return;
    }

    uint64_t m = (~0ull) >> (BITS64 - w);

    reflectBits64(a, w);
    *a = ((*a) << 1) | 0x01ull;
    *a = (*a) & m;
}


void
polyReciprocalNormal64(uint64_t* a, const uint8_t w)
{
    if (  (w == 0)
       || (w > 64))
    {
        return;
    }

    uint64_t m = (~0ull) >> (BITS64 - w);

    *a = ((*a) >> 1) | (0x01ull << (w - 1));
    reflectBits64(a, w);

    *a = (*a) & m;
}


void
polyNormalKoopman64(uint64_t* a, const uint8_t w)
{
    if (  (w == 0)
       || (w > 64))
    {
        return;
    }

    uint64_t m = (~0ull) >> (BITS64 - w);

    *a = ((*a) >> 1) | ((0x01ull) << (w - 1));
    *a = (*a) & m;
}


void
polyKoopmanNormal64(uint64_t* a, const uint8_t w)
{
    if (  (w == 0)
       || (w > 64))
    {
        return;
    }

    uint64_t m = (~0ull) >> (BITS64 - w);

    (void)w;
    *a = ((*a) << 1) | (0x01ull);
    *a = (*a) & m;
}


void
polyNormalReverse128(uint64_t* ah, uint64_t* al, const uint8_t w)
{
    reflectBits128(ah, al, w);
}


void
polyReverseNormal128(uint64_t* ah, uint64_t* al, const uint8_t w)
{
    reflectBits128(ah, al, w);
}


void
polyNormalReciprocal128(uint64_t* ah, uint64_t* al, const uint8_t w)
{
    if (  (w == 0)
       || (w > 128))
    {
        return;
    }

    if (w <= 64)
    {
        polyNormalReciprocal64(al, w);
    }
    else
    {
        uint64_t m = (~0ull) >> (BITS128 - w);
        reflectBits128(ah, al, w);
        bitShiftLeft128(ah, al, 1);
        *ah = *ah & m;
        *al = *al | 0x01ull;
    }
}


void
polyReciprocalNormal128(uint64_t* ah, uint64_t* al, const uint8_t w)
{
    if (  (w == 0)
       || (w > 128))
    {
        return;
    }

    if (w <= 64)
    {
        polyReciprocalNormal64(al, w);
    }
    else
    {
        uint64_t m = (~0ull) >> (BITS128 - w);
        bitShiftRight128(ah, al, 1);
        *ah = *ah | (0x01ull << (w - BITS64 - 1));
        reflectBits128(ah, al, w);
        *ah = *ah & m;
    }
}


void
polyNormalKoopman128(uint64_t* ah, uint64_t* al, const uint8_t w)
{
    if (  (w == 0)
       || (w > 128))
    {
        return;
    }

    if (w <= 64)
    {
        polyNormalKoopman64(al, w);
    }
    else
    {
        uint64_t m = (~0ull) >> (BITS128 - w);
        bitShiftRight128(ah, al, 1);
        *ah = *ah | ((0x01ull) << (w - BITS64 - 1));
        *ah = *ah & m;
    }
}


void
polyKoopmanNormal128(uint64_t* ah, uint64_t* al, const uint8_t w)
{
    if (  (w == 0)
       || (w > 128))
    {
        *ah = *al = 0;
        return;
    }

    if (w <= 64)
    {
        polyKoopmanNormal64(al, w);
    }
    else
    {
        uint64_t m = (~0ull) >> (BITS128 - w);
        bitShiftLeft128(ah, al, 1);
        *al = *al | 0x01ull;
        *ah = *ah & m;
    }
}


/*INDENT-OFF*/
static const char* bit_rep[16] =
{ "0000",   "0001", "0010", "0011", "0100", "0101", "0110", "0111", "1000", "1001", "1010", "1011", "1100", "1101",
  "1110", "1111" };
/*INDENT-ON*/


void
printBinary(uint64_t a)
{
    if (a <= 15)
    {
        printf("b%s\n", bit_rep[a]);
        return;
    }

    int start = 0;

    for (int i = sizeof(uint64_t) - 1; i >= 0; i--)
    {
        uint8_t byte = static_cast<uint8_t>(((a) & ((0xFFull) << (CHAR_BIT * i))) >> (CHAR_BIT * i));

        if (byte)
        {
            if (!start)
            {
                start = 1;
            }
        }

        if (start)
        {
            printf("%s %s ", bit_rep[byte >> 4], bit_rep[byte & 0x0F]);
        }
    }

    printf("\n");
} // printBinary
