#include "crc_utils.h"
#include <limits.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <QRegularExpression>
#include <algorithm>
#include <QTextStream>
#include <QByteArray>
#include <QDataStream>
#include <QBuffer>
#include <QString>
#include <QMap>
#include "logger.h"


namespace {
// Fast lookup tables for binary/hex conversions (O(1) array access instead of QMap)
static constexpr const char BIN2HEX[16][5] = {
  "0000", "0001", "0010", "0011", "0100", "0101", "0110", "0111",
  "1000", "1001", "1010", "1011", "1100", "1101", "1110", "1111"
};

// Helper: Convert 4-char binary string to hex char
inline char binStringToHexChar(const char* bin)
{
  int val = (bin[0] - '0') << 3 | (bin[1] - '0') << 2 | (bin[2] - '0') << 1 | (bin[3] - '0');
  return "0123456789ABCDEF"[val];
}

// Helper: Convert hex digit to binary string
inline const char* hexToBinString(char hex)
{
  if (hex >= '0' && hex <= '9') {
    return BIN2HEX[hex - '0'];
  }
  if (hex >= 'A' && hex <= 'F') {
    return BIN2HEX[hex - 'A' + 10];
  }
  if (hex >= 'a' && hex <= 'f') {
    return BIN2HEX[hex - 'a' + 10];
  }
  return BIN2HEX[0]; // fallback
}
}


namespace utils {
using uint128_t = boost::multiprecision::uint128_t;


void
reflectByte(quint8& a)
{
  quint8 res = a & 0x01;

  for (int i = 0; i < CHAR_BIT - 1; i++)
  {
    a >>= 1;
    res <<= 1;
    res |= (a & 0x01);
  }

  a = res;
}


void
reflect64_internal(quint64& a, const quint8 n)
{
  quint8 bits = n;

  if (bits > BITS64)
  {
    bits = BITS64;
  }

  quint64 r = a & 0x01ULL;
  quint64 u = (bits == BITS64) ? 0 : ((a) & ((~0x01ULL) << bits));

  for (quint8 i = 0; i < bits - 1; i++)
  {
    a >>= 1;
    r = (r << 1) | (a & 0x01);
  }

  r |= u;
  a = r;
}


/**
 *
 * 1 [0  0  0  1 |0  0  0  0 |0  0  1  0 |0  0  0  1]   Normal
 *   [     1     |     0     |     2     |     1    ]   Nibbles of Normal                 0x1021
 *
 * [1  0  0  0 |0  1  0  0 |0  0  0  0 |1  0  0  0] 1   Reverse
 * [     8     |     4     |     0     |     8    ]     Nibbles of Reverse                0x8408
 *
 */
void
polyNormal2Reversed64(quint64& a, const quint8 w)
{
  a = reflect64(a, w);
}


void
polyReversed2Normal64(quint64& a, const quint8 w)
{
  a = reflect64(a, w);
}


/**
 * 1 [0  0  0  1 |0  0  0  0 |0  0  1  0 |0  0  0  1]     Normal
 *   [     1     |     0     |     2     |     1    ]     Nibbles of Normal                 0x1021
 * [1  0  0  0 |0  1  0  0 |0  0  0  0 |1  0  0  0] 1     Reverse
 * [     8     |     4     |     0     |     8    ]       Nibbles of Reverse                0x8408
 *
 */
void
polyNormal2Reciprocal64(quint64& a, const quint8 w)
{
  if ((w == 0) || (w > BITS64))
  {
    a = 0;
  }

  quint64 m = (~0ULL) >> (BITS64 - w);

  a = reflect64(a, w);
  a = (a << 1) | 0x01ULL;
  a = (a) & m;
}


void
polyReciprocal2Normal64(quint64& a, const quint8 w)
{
  if ((w == 0) || (w > BITS64))
  {
    a = 0;
  }

  quint64 m = (~0ULL) >> (BITS64 - w);

  a = (a >> 1) | (0x01ULL << (w - 1));
  a = reflect64(a, w);
  a &= m;
}


void
polyNormal2Koopman64(quint64& a, const quint8 w)
{
  if ((w == 0) || (w > BITS64))
  {
    a = 0;
  }

  quint64 m = (~0ULL) >> (BITS64 - w);

  a = (a >> 1) | ((0x01ULL) << (w - 1));
  a &= m;
}


void
polyKoopman2Normal64(quint64& a, const quint8 w)
{
  if ((w == 0) || (w > BITS64))
  {
    a = 0;
  }

  quint64 m = (~0ULL) >> (BITS64 - w);

  (void)w;
  a = (a << 1) | (0x01ULL);
  a &= m;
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
} // printBinary


bool
hexString2Poly(const QString& polyStr, quint64& ph, quint64& pl)
{
  static const QRegularExpression HEX_PREFIX_RE("^(0x)?[0]*", QRegularExpression::CaseInsensitiveOption);

  QString polycp = polyStr;

  // remove the leading (0x|0X)00.... before we count for the bits
  polycp.remove(HEX_PREFIX_RE);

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
  else if ((polyBits > 64) && (polyBits <= 128))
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
} // hexString2Poly


uint128_t
hexStringtoUint128(bool& ok, const QString& str)
{
  quint64 ph = 0;
  quint64 pl = 0;
  uint128_t out;

  if (hexString2Poly(str, ph, pl))
  {
    out = (static_cast<uint128_t>(ph) << 64) | (static_cast<uint128_t>(pl));
    ok = true;
  }
  else
  {
    ok = false;
    out = 0;
  }

  return out;
}


QString
poly2HexString(const quint64& ph, const quint64& pl)
{
  if (ph)
  {
    QString pltxt;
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


uint128_t
reflect128(uint128_t data, quint8 width)
{
  // reflects the lower 'bitnum' bits of 'crc'
  uint128_t res = data & static_cast<uint128_t>(1);

  for (int i = 0; i < width - 1; i++)
  {
    data = (data >> 1);
    res = (res << 1) | (data & static_cast<uint128_t>(1));
  }

  return res;
} // reflect128


uint128_t
polyNormal2Reversed128(const uint128_t& p, const quint8 w)
{
  uint128_t rpoly = 0;
  uint128_t right = 1;
  uint128_t left = static_cast<uint128_t>(1) << (w - 1);

  for (int i = 0; i < w; i++)
  {
    if ((p & right) != 0)
    {
      rpoly |= left;
    }

    right <<= 1;
    left >>= 1;
  }

  return rpoly;
}


uint128_t
polyReversed2Normal128(const uint128_t& p, const quint8 w)
{
  Q_UNUSED(w);
  uint128_t npoly = 0;

  quint8 order = 128;
  uint128_t highbit = static_cast<uint128_t>(1) << (order - 1);

  while ((p & highbit) == 0)
  {
    order--;
    highbit >>= 1;
  }

  uint128_t right = 1;

  while (order != 0)
  {
    if ((p & highbit) != 0)
    {
      npoly |= right;
    }

    right <<= 1;
    highbit >>= 1;
    order--;
  }

  return npoly;
} // polyReversed2Normal128


uint128_t
polyNormal2Reciprocal128(const uint128_t& p, const quint8 w)
{
  if ((w <= 0) || (w > BITS128))
  {
    return 0;
  }

  uint128_t mask = (((static_cast<uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  uint128_t out = p;

  out = (out >> 1) | (static_cast<uint128_t>(1) << (w - 1));
  out = reflect128(out, w);
  out = out & mask;
  return out;
}


uint128_t
polyReciprocal2Normal128(const uint128_t& p, const quint8 w)
{
  if ((w <= 0) || (w > BITS128))
  {
    return 0;
  }

  uint128_t m = (((static_cast<uint128_t>(1) << (w - 1)) - 1) << 1) | 1;
  uint128_t o = p;

  o = (o >> 1) | (static_cast<uint128_t>(1) << (w - 1));
  o = reflect128(o, w);
  o &= m;
  return o;
}


uint128_t
polyNormal2Koopman128(const uint128_t& p, const quint8 w)
{
  if ((w <= 0) || (w > BITS128))
  {
    return 0;
  }

  uint128_t msb = (static_cast<uint128_t>(1)) << (w - 1);
  uint128_t o = (p >> 1) | msb;

  return o;
}


uint128_t
polyKoopman2Normal128(const uint128_t& p, const quint8 w)
{
  if ((w <= 0) || (w > BITS128))
  {
    return 0;
  }

  uint128_t m = (((static_cast<uint128_t>(1) << (w - 1)) - 1) << 1) | 1;

  return ((p << 1) | 1) & m;
}


uint128_t
NondirectInit2DirectInit128(const uint128_t& poly, const uint128_t& init, const quint8& w)
{
  if ((w <= 0) || (w > BITS128))
  {
    return 0;
  }

  uint128_t m = (((uint128_t(1) << (w - 1)) - 1) << 1) | 1;
  uint128_t h = (uint128_t(1)) << (w - 1);
  uint128_t o = init;

  for (auto i = 0; i < w; i++)
  {
    uint128_t bit = o & h;

    o <<= 1;

    if (bit != 0)
    {
      o ^= poly;
    }
  }

  o &= m;
  return o;
} // NondirectInit2DirectInit128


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
uint128_t
DirectInit2NondirectInit128(const uint128_t& p, const uint128_t& i, const quint8& w)
{
  if ((w <= 0) || (w > BITS128))
  {
    return 0;
  }

  uint128_t h = uint128_t(1) << (w - 1);
  uint128_t m = ((h - 1) << 1) | 1;
  uint128_t o = i;


  for (auto j = 0; j < w; j++)
  {
    uint128_t bit = o & 1;

    if (bit != 0)
    {
      o ^= p;
      o >>= 1;
      o |= h;
    }
    else
    {
      o >>= 1;
    }
  }

  o &= m;
  return o;
} // DirectInit2NondirectInit128


QString
uint128ToHexString(const uint128_t& data, const quint8 bits)
{
  quint64 ph, pl;

  utils::decompose128(data, ph, pl);

  int nibbles = (bits + 3) / 4;

  if (ph)
  {
    /*INDENT_DISABLE*/
    return QString("%1").arg(ph, nibbles - 16, 16, QChar('0')).toUpper() +
           QString("%1").arg(pl, 16,    16, QChar('0')).toUpper();
    /*INDENT_ENABLE*/
  }
  else
  {
    // lsb 64bits characters
    return QString("%1").arg(pl, nibbles, 16, QChar('0')).toUpper();
  }
} // uint128ToHexString


uint128_t
swap128(uint128_t x)
{
  uint128_t y;
  unsigned n = 15;

  y = x & 0xff;

  while (x >>= 8)
  {
    y <<= 8;
    y |= x & 0xff;
    n--;
  }

  return y << (n << 3);
}


uint128_t
compose128(quint64 msb, quint64 lsb)
{
  return (uint128_t(msb) << 64) | (static_cast<uint128_t>(lsb));
}


uint128_t
reverse128(const uint128_t x, unsigned n)
{
  return reflect128(x, quint8(n));
}


void
decompose128(const uint128_t& x, quint64& msb, quint64& lsb)
{
  msb = quint64((x >> 64) & Q_UINT64_C(~0));
  lsb = quint64(x & Q_UINT64_C(~0));
}


void
hexdump2(const QByteArray& iba, QByteArray& oba)
{
  constexpr int CPL = 16;   // characters per line
  const int totallines = (iba.size() + CPL - 1) / CPL;
  char addrBuf[16];
  char padBuf[48]; // Max padding: (16 - 1) * 3 = 45 bytes

  oba.clear();
  oba.reserve(totallines * 80); // Estimate 80 bytes per line

  QBuffer buffer(&oba);
  buffer.open(QIODevice::WriteOnly);

  for (int curline = 0; curline < totallines; ++curline)
  {
    // print out the address using snprintf (faster than QString)
    snprintf(addrBuf, sizeof(addrBuf), "  0x%04X   ", curline * CPL);
    buffer.write(addrBuf);

    // print out the hex
    QByteArray temp = iba.mid(curline * CPL, CPL);
    buffer.write(temp.toHex(' ').toUpper());

    // append extra spaces if needed
    if (temp.size() < CPL)
    {
      int padCount = (CPL - temp.size()) * 3;
      memset(padBuf, ' ', padCount);
      buffer.write(padBuf, padCount);
    }

    buffer.write("    ");

    // print out printable characters (direct char writes, no QString)
    for (int i = 0; i < temp.size(); i++)
    {
      unsigned char c = static_cast<unsigned char>(temp.at(i));
      if (c < 0x20 || c > 0x7e)
      {
        buffer.write(".", 1);
      }
      else
      {
        buffer.write(reinterpret_cast<const char*>(&c), 1);
      }
    }

    buffer.write("\n");
  }

  buffer.close();
} // hexdump2


void
hexdump(const char* src, const int size, const int linechars, char* buffer)
{
  int currline;
  int lasLine;
  int i;
  char buff[256];
  char buff2[256];

  lasLine = size / linechars;

  if (size % linechars != 0)
  {
    ++lasLine;
  }

  for (currline = 0; currline < lasLine; ++currline)
  {
    memset(buff, 0, sizeof(buff));
    memset(buff2, 0, sizeof(buff2));

    char* pbuff = buff;
    char* pbuff2 = buff2;

    sprintf(pbuff, "  0x%06X ", currline * linechars);
    pbuff += 11;
    sprintf(pbuff2, "%s", "  ");
    pbuff2 += 2;

    for (i = 0; i < linechars; ++i)
    {
      int charno = currline * linechars + i;

      if (charno < size)
      {
        sprintf(pbuff, " %02X", src[charno]);
        pbuff += 3;

        if ((src[charno] < 0x20) || (src[charno] > 0x7e))
        {
          sprintf(pbuff2, "%s", ".");
          pbuff2 += 1;
        }
        else
        {
          sprintf(pbuff2, "%c", src[charno]);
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
} // hexdump


quint64
extractCrcValue(const QByteArray& ba, const int bits)
{
  int crcbytes = (bits + CHAR_BIT - 1) / CHAR_BIT;
  quint64 res = 0;

  if ((crcbytes >= 1) && (ba.size() > crcbytes))
  {
    bool ok = 0;

    res = ba.right(crcbytes).toHex().toULongLong(&ok, 16);
  }

  return res;
}


quint64
extractCrcValue(char* data, const int len, const int width)
{
  if (data && (len > 1) && (width > 1))
  {
    int crcbytes = (width + CHAR_BIT - 1) / CHAR_BIT;

    if (crcbytes > len)
    {
      return 0;
    }

    quint64 crcval = 0;

    memcpy(static_cast<void*>(&crcval), static_cast<void*>(data + len - crcbytes), crcbytes);
    return crcval;
  }
  else
  {
    return 0;
  }
} // extractCrcValue


QString
secondsToDhms(quint64 duration)
{
  QString res;
  quint64 seconds = duration % 60;

  duration /= 60;

  quint64 minutes = duration % 60;

  duration /= 60;

  quint64 hours = duration % 24;
  quint64 days = duration / 24;

  if (days == 0)
  {
    return res.asprintf("%02llu:%02llu:%02llu", hours, minutes, seconds);
  }

  return res.asprintf("%llud%02llu:%02llu:%02llu", days, hours, minutes, seconds);
}


quint64
reflect64(const quint64 a, const quint8 n)
{
  quint64 res = a;

  reflect64_internal(res, n);
  return res;
}


std::optional<QString>
uint128ToDecString(const uint128_t& data)
{
  Q_UNUSED(data);
  return {};
}


std::optional<QString>
uint128ToOctString(const uint128_t& data)
{
  Q_UNUSED(data);
  return {};
}


std::optional<QString>
uint128ToBinString(const uint128_t& data)
{
  Q_UNUSED(data);
  return {};
}


QByteArray
QByteArrayXor(const QByteArray& op1, const QByteArray& op2)
{
  Q_UNUSED(op1);
  return op2;
}


//
// convert a ascii string into binary string, which only contains '1' and '0'
// it will pre-append '0' to make sure the whole string can be divided into 4-chars segment
//

QByteArray
AsciiString2BinaryStr(const QByteArray& ba)
{
  QByteArray res;

  res.clear();

  for (const auto& val : ba)
  {
    if ((val == '0') || (val == '1'))
    {
      res.append(val);
    }
  }

  if (res.size() % 4)
  {
    res.prepend(4 - res.size() % 4, '0');
  }

  return res;
} // AsciiString2BinaryStr


QByteArray
AsciiBinaryStr2HexStr(const QByteArray& ba)
{
  QByteArray binStr = AsciiString2BinaryStr(ba);
  QByteArray res;
  int len = binStr.size();

  res.reserve(len / 4);

  for (int i = 0; i < len; i += 4)
  {
    res.append(binStringToHexChar(binStr.constData() + i));
  }

  return res;
}


QString
Bytes2BinaryStr(const QByteArray& ba)
{
  if (ba.isEmpty())
  {
    return "";
  }

  QString res;
  res.reserve(ba.size() * 9); // Each byte: 4 chars + space + 4 chars + space

  for (int i = 0; i < ba.size(); i++)
  {
    res += BIN2HEX[(ba[i] & 0xF0) >> 4];
    res += " ";
    res += BIN2HEX[ba[i] & 0x0F];
    res += " ";
  }

  return res.simplified();
}


QString
HexString2BinaryStr(const QString hexstr)
{
  QString res;
  int len = hexstr.size();

  res.reserve(len * 5); // Each hex: 4 binary chars + space

  for (int i = 0; i < len; i++)
  {
    QChar c = hexstr.at(i);
    res += hexToBinString(c.toLatin1());
    res += " ";
  }

  return res.trimmed();
}
} // namespace utils
