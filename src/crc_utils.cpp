#include "crc_utils.h"
#include <limits.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <QRegExp>
#include <algorithm>
#include <QTextStream>

namespace utils {
void
bitShiftLeft128(quint64 &ph, quint64 &pl, const quint8 n)
{
  if (n == 0)
  {
    return;
  }

  if (n >= BITS128)
  {
    ph = 0;
    pl = 0;
  }
  else if (n == BITS64)
  {
    ph = pl;
    pl = 0;
  }
  else if (  (n > 0)
          && (n < BITS64))
  {
    ph <<= n;
    ph  |= (pl >> (BITS64 - n));
    pl <<= n;
  }
  else if (  (n > BITS64)
          && (n < BITS128))
  {
    ph = (pl << (n - BITS64));
    pl = 0;
  }
}


void
bitShiftRight128(quint64 &ph, quint64 &pl, const quint8 n)
{
  if (n == 0)
  {
    return;
  }

  if (n >= BITS128)
  {
    ph = 0;
    pl = 0;
  }
  else if (n == BITS64)
  {
    pl = ph;
    ph = 0;
  }
  else if (  (n > 0)
          && (n < BITS64))
  {
    pl >>= n;
    pl  |= (ph << (BITS64 - n));
    ph >>= n;
  }
  else if (  (n > BITS64)
          && (n < BITS128))
  {
    pl = (ph >> (n - BITS64));
    ph = 0;
  }
}


void
reflectByte(quint8 &a)
{
  quint8 res = a & 0x01;

  for (int i = 0; i < CHAR_BIT - 1; i++)
  {
    a >>= 1;
    res = (res <<= 1) | (a & 0x01);
  }

  a = res;
}


#if 1
void
reflect64_internal(quint64 &a, const quint8 n)
{
  if (  (n > BITS64)
     || (n == 0))
  {
    return;
  }

  quint64 r = a & 0x01ull;
  quint64 u = (n == BITS64) ? 0 : ((a) & ((~0x01ull) << n));

  for (quint8 i = 0; i < n - 1; i++)
  {
    a >>= 1;
    r   = (r << 1) | (a & 0x01);
  }

  r |= u;
  a  = r;
}
#endif

void
reflect128(quint64 &ph, quint64 &pl, const quint8 n)
{
  if (  (n > BITS128)
     || (n == 0))
  {
    return;
  }

  if (  (n > 0)
     && (n <= BITS64))
  {
    pl = reflect64(pl, n);
    return;
  }
  else
  {
    // the (n -BITS64 ) th bit of ph will exchange with 0th bit of pl
    // the (n - BITS64 - i )th bit of ph will exchange with ith bit of pl
    quint8 left = n - BITS64;

    // re-compose a temp th,tl which includes the untouched part from ph/pl
    // if n == BITS128, it means all bits will be exchanged
    quint64 th = (n == BITS128) ? 0 : (((~0ull) << left) & (ph));
    quint64 tl = (n == BITS128) ? 0 : (((~0ull) << left) & (pl));
    quint64 l1 = (0x01ull) << (left - 1);
    quint64 r1 = 0x01ull;

    for (int i = 0; i < left; i++)
    {
      if (ph & l1)
      {
        tl |= r1;
      }

      if (pl & r1)
      {
        th |= l1;
      }

      l1 >>= 1;
      r1 <<= 1;
    }

    // ph part is finished
    ph = th;

    // now exchange the left part in pl
    if (n == BITS128)
    {
      pl = tl;
    }
    else
    {
      // shift the untouched part in pl to the most right and reflect it
      // then shift it back to right and OR it with previous reflected part
      quint64 tl2 = tl >> left;
      tl2   = reflect64(tl2, BITS64 - left);
      tl2 <<= left;
      tl    = (tl & (~0x0ull) >> (BITS64 - left)) | tl2;
      pl    = tl;
    }

    // pl is finished
  }
} // reflectBits128


/**
 *
 * 1 [0  0  0  1 |0  0  0  0 |0  0  1  0 |0  0  0  1]   Normal
 * [     1     |     0     |     2     |     1    ]     Nibbles of Normal                 0x1021
 *
 * [1  0  0  0 |0  1  0  0 |0  0  0  0 |1  0  0  0] 1   Reverse
 * [     8     |     4     |     0     |     8    ]     Nibbles of Reverse                0x8408
 *
 */
void
polyNormal2Reversed64(quint64 &a, const quint8 w)
{
  a = reflect64(a, w);
}


void
polyReversed2Normal64(quint64 &a, const quint8 w)
{
  a = reflect64(a, w);
}


/**
 * 1 [0  0  0  1 |0  0  0  0 |0  0  1  0 |0  0  0  1]   Normal
 * [     1     |     0     |     2     |     1    ]     Nibbles of Normal                 0x1021
 * [1  0  0  0 |0  1  0  0 |0  0  0  0 |1  0  0  0] 1   Reverse
 * [     8     |     4     |     0     |     8    ]     Nibbles of Reverse                0x8408
 *
 */
void
polyNormal2Reciprocal64(quint64 &a, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS64))
  {
    a = 0;
    return;
  }

  quint64 m = (~0ull) >> (BITS64 - w);

  a = reflect64(a, w);
  a = (a << 1) | 0x01ull;
  a = (a) & m;
}


void
polyReciprocal2Normal64(quint64 &a, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS64))
  {
    a = 0;
    return;
  }

  quint64 m = (~0ull) >> (BITS64 - w);

  a  = (a >> 1) | (0x01ull << (w - 1));
  a  = reflect64(a, w);
  a &= m;
}


void
polyNormal2Koopman64(quint64 &a, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS64))
  {
    a = 0;
    return;
  }

  quint64 m = (~0ull) >> (BITS64 - w);

  a  = (a >> 1) | ((0x01ull) << (w - 1));
  a &= m;
}


void
polyKoopman2Normal64(quint64 &a, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS64))
  {
    a = 0;
    return;
  }

  quint64 m = (~0ull) >> (BITS64 - w);

  (void)w;
  a  = (a << 1) | (0x01ull);
  a &= m;
}


void
polyReversed2Normal128(quint64 &ph, quint64 &pl, const quint8 w)
{
  reflect128(ph, pl, w);
}


void
polyNormal2Reciprocal128(quint64 &ph, quint64 &pl, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS128))
  {
    ph = pl = 0;
    return;
  }

  if (w <= BITS64)
  {
    polyNormal2Reciprocal64(pl, w);
    ph = 0;
  }
  else
  {
    quint64 m = (~0ull) >> (BITS128 - w);
    reflect128(ph, pl, w);
    bitShiftLeft128(ph, pl, 1);
    ph  = ph & m;
    pl |= Q_UINT64_C(0x01);
  }
}


void
polyReciprocal2Normal128(quint64 &ph, quint64 &pl, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS128))
  {
    ph = pl = 0;
    return;
  }

  if (w <= BITS64)
  {
    polyReciprocal2Normal64(pl, w);
    ph = 0;
  }
  else
  {
    quint64 m = (~0ull) >> (BITS128 - w);
    bitShiftRight128(ph, pl, 1);
    ph = ph | (0x01ull << (w - BITS64 - 1));
    reflect128(ph, pl, w);
    ph &= m;
  }
}


void
polyNormal2Koopman128(quint64 &ph, quint64 &pl, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS128))
  {
    ph = pl = 0;
    return;
  }

  if (w <= BITS64)
  {
    polyNormal2Koopman64(pl, w);
    ph = 0;
  }
  else
  {
    quint64 m = (~0ull) >> (BITS128 - w);
    bitShiftRight128(ph, pl, 1);
    ph  = ph | ((0x01ull) << (w - BITS64 - 1));
    ph &= m;
  }
}


void
polyKoopman2Normal128(quint64 &ph, quint64 &pl, const quint8 w)
{
  if (  (w == 0)
     || (w > BITS128))
  {
    ph = pl = 0;
    return;
  }

  if (w <= BITS64)
  {
    polyKoopman2Normal64(pl, w);
    ph = 0;
  }
  else
  {
    quint64 m = (~0ull) >> (BITS128 - w);
    bitShiftLeft128(ph, pl, 1);
    pl |= Q_UINT64_C(0x01);
    ph &= m;
  }
}


/*INDENT_DISABLE*/
static const char *bit_rep[16] =
{
  "0000", "0001", "0010", "0011",
  "0100", "0101", "0110", "0111",
  "1000", "1001", "1010", "1011",
  "1100", "1101", "1110", "1111"
};
/*INDENT_ENABLE*/


void
printBinary(quint64 a)
{
  if (a <= 15)
  {
    printf("b%s\n", bit_rep[a]);
    return;
  }

  int start = 0;

  for (int i = sizeof(quint64) - 1; i >= 0; i--)
  {
    quint8 byte = static_cast<quint8>(((a) & ((0xFFull) << (CHAR_BIT * i))) >> (CHAR_BIT * i));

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
}


bool
hexString2Poly(const QString &polyStr, quint64 &ph, quint64 &pl)
{
  QString polycp = polyStr;

  // remove the leading (0x|0X)00.... before we count for the bits
  polycp.remove(QRegExp("^(0x)?[0]*", Qt::CaseInsensitive));

  // all the leading '0's will be removed.
  if (polycp.size() == 0)
  {
    polycp = QString("0");
  }

  int polyBits = polycp.size() * 4;

  if (polyBits <= static_cast<int>(BITS64))
  {
    bool ok = false;
    ph = Q_UINT64_C(0);
    pl = polycp.toULongLong(&ok, 16);

    if (!ok)
    {
      ph = 0;
      pl = 0;
      return false;
    }
  }
  else if (  (polyBits > 64)
          && (polyBits <= 128))
  {
    bool ok = false;
    pl = polycp.right(16).toULongLong(&ok, 16);

    if (!ok)
    {
      ph = 0;
      pl = 0;
      return false;
    }

    ok = false;
    ph = polycp.left(polycp.size() - 16).toULongLong(&ok, 16);

    if (!ok)
    {
      pl = 0;
      ph = 0;
      return false;
    }
  }
  else
  {
    ph = pl = 0;
    return false;
  }

  return true;
}


boost::multiprecision::uint128_t
hexStringtoUint128(bool &ok, const QString &str)
{
  quint64 ph = 0;
  quint64 pl = 0;
  boost::multiprecision::uint128_t out;

  if (hexString2Poly(str, ph, pl))
  {
    out = (static_cast<boost::multiprecision::uint128_t>(ph) << 64) |
          (static_cast<boost::multiprecision::uint128_t>(pl));
    ok = true;
  }
  else
  {
    ok  = false;
    out = 0;
  }

  return out;
}


QString
poly2HexString(const quint64 &ph, const quint64 &pl)
{
  if (ph)
  {
    QString     pltxt;
    QTextStream plts(&pltxt);
    plts.setIntegerBase(16);
    plts.setFieldWidth(16);
    plts.setPadChar('0');
    plts << pl;
    return QString::number(ph, 16).toUpper() + pltxt.toUpper();
  }
  else
  {
    return QString::number(pl, 16).toUpper();
  }
}


boost::multiprecision::uint128_t
reflect128(const boost::multiprecision::uint128_t &crc, const quint8 bitnum)
{
  // reflects the lower 'bitnum' bits of 'crc'

  boost::multiprecision::uint128_t i      = 0;
  boost::multiprecision::uint128_t j      = 1;
  boost::multiprecision::uint128_t crcout = 0;

  for (i = static_cast<boost::multiprecision::uint128_t>(1) << (bitnum - 1); i > 0; i >>= 1)
  {
    if (crc & i)
    {
      crcout |= j;
    }

    j <<= 1;
  }

  return crcout;
}


boost::multiprecision::uint128_t
polyNormal2Reversed128(const boost::multiprecision::uint128_t &p, const quint8 w)
{
  boost::multiprecision::uint128_t rpoly = 0;
  boost::multiprecision::uint128_t right = 1;
  boost::multiprecision::uint128_t left  = static_cast<boost::multiprecision::uint128_t>(1) << (w - 1);

  for (int i = 0; i < w; i++)
  {
    if ((p & right) != 0)
    {
      rpoly |= left;
    }

    right <<= 1;
    left  >>= 1;
  }

  return rpoly;
}


boost::multiprecision::uint128_t
polyReversed2Normal128(const boost::multiprecision::uint128_t &p, const quint8 w)
{
  Q_UNUSED(w);
  boost::multiprecision::uint128_t npoly = 0;
  quint8 order = 128;
  boost::multiprecision::uint128_t highbit = static_cast<boost::multiprecision::uint128_t>(1) << (order - 1);

  while ((p & highbit) == 0)
  {
    order--;
    highbit >>= 1;
  }

  boost::multiprecision::uint128_t right = 1;

  while (order != 0)
  {
    if ((p & highbit) != 0)
    {
      npoly |= right;
    }

    right   <<= 1;
    highbit >>= 1;
    order--;
  }

  return npoly;
}


boost::multiprecision::uint128_t
polyNormal2Reciprocal128(const boost::multiprecision::uint128_t &p, const quint8 w)
{
  if (  (w <= 0)
     || (w > BITS128))
  {
    return 0;
  }

  boost::multiprecision::uint128_t m = (((static_cast<boost::multiprecision::uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  boost::multiprecision::uint128_t o = p;
  o = (o >> 1) | (static_cast<boost::multiprecision::uint128_t>(1) << (w - 1));
  o = reflect128(o, w);
  o = o & m;
  return o;
}


boost::multiprecision::uint128_t
polyReciprocal2Normal128(const boost::multiprecision::uint128_t &p, const quint8 w)
{
  if (  (w <= 0)
     || (w > BITS128))
  {
    return 0;
  }

  boost::multiprecision::uint128_t m = (((static_cast<boost::multiprecision::uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  boost::multiprecision::uint128_t o = p;
  o  = (o >> 1) | (static_cast<boost::multiprecision::uint128_t>(1) << (w - 1));
  o  = reflect128(o, w);
  o &= m;
  return o;
}


boost::multiprecision::uint128_t
polyNormal2Koopman128(const boost::multiprecision::uint128_t &p, const quint8 w)
{
  if (  (w <= 0)
     || (w > BITS128))
  {
    return 0;
  }

  boost::multiprecision::uint128_t msb = (static_cast<boost::multiprecision::uint128_t>(1)) << (w - 1);
  boost::multiprecision::uint128_t o   = (p >> 1) | msb;

  return o;
}


boost::multiprecision::uint128_t
polyKoopman2Normal128(const boost::multiprecision::uint128_t &p, const quint8 w)
{
  if (  (w <= 0)
     || (w > BITS128))
  {
    return 0;
  }

  boost::multiprecision::uint128_t m = (((static_cast<boost::multiprecision::uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  return ((p << 1) | 1) & m;
}


boost::multiprecision::uint128_t
NondirectInit2DirectInit128(const boost::multiprecision::uint128_t &poly,
                            const boost::multiprecision::uint128_t &init,
                            const quint8                           &w)
{
  if (  (w <= 0)
     || (w > BITS128))
  {
    return 0;
  }

  boost::multiprecision::uint128_t m = (((static_cast<boost::multiprecision::uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  boost::multiprecision::uint128_t h = (static_cast<boost::multiprecision::uint128_t>(1)) << (w - 1);
  boost::multiprecision::uint128_t o = init;

  for (auto i = 0; i < w; i++)
  {
    boost::multiprecision::uint128_t bit = o & h;
    o <<= 1;

    if (bit != 0)
    {
      o ^= poly;
    }
  }

  o &= m;
  return o;
}


/* convert crc init value to indirect value: */
/* 1. check if the LSB is set or not */
/* 2. if LSB is set, xor init value with current polynom */
/* 3. right shift one bit of init value */
/* 4  if LSB is set, set the MSB as 1 */
/* 5  loop all bits in range of crc order */

/*
 * poly = 0x04c11db7
 * register = 0xffffffff
 * for i in range(32):
 #Look at the LSbit.
 *  if register & 1:
 # The LSBit is a one, the entire poly must be XOR'd with the
 # register in order to XOR away the LSBit one, such that zero will
 # be shifted out.
 #      register = register ^ poly
 #      register >>= 1
 #      register |= 0x80000000
 #  else:
 # The LSBit is a zero, we can safely shift it out without any
 # action. The MSbit will be a zero.
 #      register >>= 1
 # print hex(register)
 #
 # And the result is the CRC-32 indirect value: 0x46af6449
 */
boost::multiprecision::uint128_t
DirectInit2NondirectInit128(const boost::multiprecision::uint128_t &p,
                            const boost::multiprecision::uint128_t &i,
                            const quint8                           &w)
{
  if (  (w <= 0)
     || (w > BITS128))
  {
    return 0;
  }

  boost::multiprecision::uint128_t m = (((static_cast<boost::multiprecision::uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  boost::multiprecision::uint128_t o = i;
  boost::multiprecision::uint128_t h = static_cast<boost::multiprecision::uint128_t>(1) << (w - 1);

  for (auto j = 0; j < w; j++)
  {
    boost::multiprecision::uint128_t bit = o & 1;

    if (bit != 0)
    {
      o  ^= p;
      o >>= 1;
      o  |= h;
    }
    else
    {
      o >>= 1;
    }
  }

  o &= m;
  return o;
}


QString
uint128ToHexString(const boost::multiprecision::uint128_t &data, const quint8 bits)
{
  quint64 ph, pl;

  utils::decompose128(data, ph, pl);
  int nibbles = ((bits + 7) / 8) * 2;
  //fprintf(stderr, "uint128ToHexString ph: %llx, pl: %llx, bits: %d, nibbles: %d\n", ph, pl, bits, nibbles);

  if (ph)
  {
    // lsb 64bits characters
    QString     pltxt;
    pltxt.clear();
    QTextStream plts(&pltxt);
    plts.setIntegerBase(16);
    plts.setFieldWidth(16);
    plts.setPadChar('0');
    plts << pl;

    // msb 64bits characters
    QString     phtxt;
    QTextStream phts(&phtxt);
    phts.setIntegerBase(16);
    phts.setPadChar('0');

    if (nibbles - 16 > 0)
    {
      phts.setFieldWidth(nibbles - 16);
    }

    phts << ph;
    return phtxt.toUpper() + pltxt.toUpper();
  }
  else
  {
    // lsb 64bits characters
#if 0
    QString     pltxt;
    QTextStream plts(&pltxt);
    plts.reset();
    plts.setIntegerBase(16);
    plts.setFieldWidth(nibbles);
    plts.setPadChar(QChar('0'));

    pltxt.clear();
#endif
    QString pltxt = QString("%1").arg(pl, nibbles, 16, QChar('0'));
    // plts << pl;
    //fprintf(stderr, "pltxt = %s\n", pltxt.toStdString().c_str());
    return pltxt.toUpper();
  }
}


boost::multiprecision::uint128_t
swap128(boost::multiprecision::uint128_t x)
{
  boost::multiprecision::uint128_t y;
  unsigned n = 15;

  y = x & 0xff;

  while (x >>= 8)
  {
    y <<= 8;
    y  |= x & 0xff;
    n--;
  }

  return y << (n << 3);
}


boost::multiprecision::uint128_t
compose128(quint64 msb, quint64 lsb)
{
  return (static_cast<boost::multiprecision::uint128_t>(msb) << 64) |
         (static_cast<boost::multiprecision::uint128_t>(lsb));
}


boost::multiprecision::uint128_t
reverse128(const boost::multiprecision::uint128_t x, unsigned n)
{
  return reflect128(x, n);
}


void
decompose128(const boost::multiprecision::uint128_t &x, quint64 &msb, quint64 &lsb)
{
  msb = static_cast<quint64>(x >> 64);
  lsb = static_cast<quint64>(x & Q_UINT64_C(~0));
}


void
hexdump(void *addr, int size, int linechars, char *buffer)
{
  int  currline;
  int  lasLine;
  int  i;
  unsigned char *pc;
  char buff[256];
  char buff2[256];

  lasLine = size / linechars;

  if (size % linechars != 0)
  {
    ++lasLine;
  }

  pc = (unsigned char *)addr;

  for (currline = 0; currline < lasLine; ++currline)
  {
    memset(buff, 0, sizeof(buff));
    memset(buff2, 0, sizeof(buff2));
    char *pbuff  = buff;
    char *pbuff2 = buff2;

    sprintf(pbuff, "  0x%06X ", currline * linechars);
    pbuff += 11;
    sprintf(pbuff2, "%s", "  ");
    pbuff2 += 2;

    for (i = 0; i < linechars; ++i)
    {
      int charno = currline * linechars + i;

      if (charno < size)
      {
        sprintf(pbuff, " %02X", pc[charno]);
        pbuff += 3;

        if (  (pc[charno] < 0x20)
           || (pc[charno] > 0x7e))
        {
          sprintf(pbuff2, "%s", ".");
          pbuff2 += 1;
        }
        else
        {
          sprintf(pbuff2, "%c", pc[charno]);
          pbuff2 += 1;
        }
      }
      else
      {
        sprintf(pbuff, "%s", " __");
        pbuff += 3;
        sprintf(pbuff2, "%s", " ");
        pbuff2 += 1;
      }
    }

    sprintf(buffer, "%s%s\n", buff, buff2);

    buffer += strlen(buff);
    buffer += strlen(buff2);
    buffer += 1;
  }
}


void *
requestMemory(std::size_t maxsize, std::size_t minsize, std::size_t &actualsize)
{
  void *pointer = nullptr;

  while (true)
  {
    pointer = ::operator new(maxsize, std::nothrow);

    if (pointer != nullptr)
    {
      actualsize = maxsize;
      break;
    }

    if (maxsize > minsize)
    {
      maxsize = maxsize - (maxsize - minsize) / 2;
    }
    else
    {
      actualsize = 0;
      pointer    = nullptr;
      break;
    }
  }

  return pointer;
}


quint64
extractCrcValue(char *data, const int len, const int width)
{
  if (  data
     && (len > 1)
     && (width > 1))
  {
    int crcbytes = (width + CHAR_BIT - 1) / CHAR_BIT;

    if (crcbytes > len)
    {
      return 0;
    }

    quint64 crcval = 0;
    memcpy(static_cast<void *>(&crcval), static_cast<void *>(data + len - crcbytes), crcbytes);
    return crcval;
  }
  else
  {
    return 0;
  }
}


QString
secondsToDhms(quint64 duration)
{
  QString res;
  int     seconds = (int)(duration % 60);

  duration /= 60;
  int minutes = (int)(duration % 60);
  duration /= 60;
  int hours = (int)(duration % 24);
  int days  = (int)(duration / 24);

  if (days == 0)
  {
    return res.sprintf("%02d:%02d:%02d", hours, minutes, seconds);
  }

  return res.sprintf("%dd%02d:%02d:%02d", days, hours, minutes, seconds);
}


quint64
reflect64(const quint64 a, const quint8 n)
{
  quint64 res = a;

  reflect64_internal(res, n);
  return res;
}
}
