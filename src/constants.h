#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <QRegExp>
#include <QRegExpValidator>
#include "crcsolver.h"
namespace constants {
const char             kDataTypeAsciiStringStr[]        = "ASCII String";
const char             kDataTypeHexEncodedDataStr[]     = "Hex Encoded";
const char             kDataTypeRegularEncodedDataStr[] = "Regular Encoded";
const std::size_t      kFlagInputFromFile    = (1 << 0);
const std::size_t      kFlagIgnoreLineBreak  = (1 << 1);
const std::size_t      kOneKiloBytes         = 1024;
const std::size_t      kOneMegaBytes         = kOneKiloBytes * kOneKiloBytes;
const std::size_t      kMaxMemorySize        = kOneMegaBytes * 10;
const std::size_t      kMinMemorySize        = kOneMegaBytes;
const int              kMaxCrcAlgorithmWidth = 128;
const QRegExp          kReHex128("[0-9a-fA-F]{1,32}");
const QRegExpValidator kHex128Validator(kReHex128);
const QRegExp          kReHex64("[0-9a-fA-F]{1,16}");
const QRegExpValidator kHex64Validator(kReHex64);
}

#endif // CONSTANTS_H
