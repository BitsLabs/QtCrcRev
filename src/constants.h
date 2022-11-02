#ifndef CONSTANTS_H_
#define CONSTANTS_H_


#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QtGlobal>
#include <QMap>


#include "crcsolver.h"
#include "common_defs.h"
#include "pre_defined_algorithems.h"
namespace constants {
constexpr std::size_t             kFlagInputFromFile     = (1 << 0);
constexpr std::size_t             kFlagRemoveLineEndings = (1 << 1);
constexpr std::size_t             kFlagDirectInput       = (1 << 2);
constexpr std::size_t             kOneKiloBytes         = 1024;
constexpr std::size_t             kOneMegaBytes         = kOneKiloBytes * kOneKiloBytes;
constexpr std::size_t             kMaxMemorySize        = kOneMegaBytes * 10;
constexpr std::size_t             kMinMemorySize        = kOneMegaBytes;
constexpr int                     kMaxCrcAlgorithmWidth = 128;
const QRegularExpression          kReNumberOnly("[0-9]{1,3}");
const QRegularExpressionValidator kNumberOnlyValidator(kReNumberOnly);
const QRegularExpression          kReHex128("[0-9a-fA-F]{1,32}");
const QRegularExpressionValidator kHex128Validator(kReHex128);
const QRegularExpression          kReHex64("[0-9a-fA-F]{1,16}");
const QRegularExpressionValidator kHex64Validator(kReHex64);
const QString                     kPlainHexString    = "Plain Hex String";
const QString                     kPlainBinaryString = "Plain Binary String";
const QString                     kPlainASCIIString  = "Plain ASCII String";
const QString                     kBinaryData        = "Binary Data";

const QString                     kCRCCalculatorIsReadyStr    = "CRC calculator is ready.";
const QString                     kCRCSearchEngineIsReadyStr  = "CRC search engine is ready.";
const QString                     kCRCSearchEngineIsPausedStr = "CRC search engine is paused.";
const QString                     kCRCSearchEngineIsSearchingMatchingAlgorithmStr =
  "CRC search engine is searching for matching algorithm.";
const QMap<CrcDataType, QString>  kInputDataTypeMap = {
  { CrcDataType::kDATATYPE_HEX_STRING,    kPlainHexString          },
  { CrcDataType::kDATATYPE_BINARY_STRING, kPlainBinaryString       },
  { CrcDataType::kDATATYPE_ASCII_STRING,  kPlainASCIIString        },
  { CrcDataType::kDATATYPE_BINARY_DATA,   kBinaryData              } };
} // namespace constants

#endif