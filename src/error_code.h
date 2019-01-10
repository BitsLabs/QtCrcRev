#ifndef ERROR_CODE_H
#define ERROR_CODE_H

#include <QString>
#include <QObject>
#include "constants.h"

enum class ErrorCode
{
  kERROR_NO_ERROR = 0,
  kERROR_CRC_POLYNOMINAL_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_POLYNOMINAL_NORMAL_LAST_BIT_IS_NOT_SET,
  kERROR_CRC_POLYNOMINAL_HAS_EMPTY_VALUE,
  kERROR_CRC_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_CRC_WIDTH_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_WIDTH_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_CRC_XOR_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  KERROR_UNKNOW_ERROR,
  KERROR_LAST_ERROR
};


inline QString
ErrorCodeString(ErrorCode code)
{
  QString errorstr;

  switch (code)
  {
    case ErrorCode::kERROR_NO_ERROR:
      errorstr = QString(QObject::tr("No Error"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("CRC polynominal value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_NORMAL_LAST_BIT_IS_NOT_SET:
      errorstr = QString(QObject::tr("CRC normal polynominal's last bit is not set"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_HAS_EMPTY_VALUE:
      errorstr = QString(QObject::tr("CRC polynominal has empty value"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("CRC polynominal string cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_CRC_WIDTH_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("CRC width value is out of range. It should be %1 or less.")).arg(
        constants::kMaxCrcAlgorithmWidth);
      break;

    case ErrorCode::kERROR_CRC_WIDTH_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("CRC width string cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("CRC init value string has invalid length. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("CRC init value string cannot be converted to hexadecimal"));

    case ErrorCode::kERROR_CRC_XOR_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("CRC xor value string has invalid length. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("CRC xor value string cannot be converted to hexadecimal"));

    case ErrorCode::KERROR_UNKNOW_ERROR:
      errorstr = QString(QObject::tr("Unknown Error"));
      break;

    default:
      errorstr = QString(QObject::tr("Unknown Error: %1")).arg(static_cast<int>(code));
      break;
  }

  return errorstr;
}


#endif // ERROR_CODE_H
