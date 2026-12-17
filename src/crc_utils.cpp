// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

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
polyNormal2Reversed128(const uint128_t& p, quint8 width)
{
  return reflect128(p, width);
}


uint128_t
polyReversed2Normal128(const uint128_t& p, quint8 width)
{
  return reflect128(p, width);
}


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


// Undo one shift per bit of the CRC register.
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
