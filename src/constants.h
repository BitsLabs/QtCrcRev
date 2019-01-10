#ifndef CONSTANTS_H
#define CONSTANTS_H
namespace constants {
const char        kDataTypeAsciiStringStr[]        = "ASCII String";
const char        kDataTypeHexEncodedDataStr[]     = "Hex Encoded";
const char        kDataTypeRegularEncodedDataStr[] = "Regular Encoded";
const std::size_t kMaxMemorySize        = 1024 * 1024 * 10;
const std::size_t kMinMemorySize        = 1024 * 1024;
const std::size_t kFlagInputFromFile    = (1 << 0);
const std::size_t kFlagIgnoreLineBreak  = (1 << 1);
const std::size_t kOneMegaBytes         = 1024 * 1024;
const int         kMaxCrcAlgorithmWidth = 128;
}

#endif // CONSTANTS_H
