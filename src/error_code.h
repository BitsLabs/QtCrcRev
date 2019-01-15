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
  kERROR_CRC_CALCULATOR_WIDTH_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_WIDTH_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_CRC_XOROUT_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
  kERROR_STRING_CANNOT_BE_CONVERTED_TO_DECIMAL_VALUE,
  kERROR_STRING_IS_EMPTY,
  kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE,
  kERROR_CRC_FINDER_POLY_START_IS_OUT_OF_RANGE,
  kERROR_CRC_FINDER_POLY_END_IS_OUT_OF_RANGE,
  kERROR_CRC_FINDER_INIT_IS_OUT_OF_RANGE,
  kERROR_CRC_FINDER_XOROUT_IS_OUT_OF_RANGE,
  kERROR_VALUE_IS_OUT_OF_RANGE,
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
      errorstr = QString(QObject::tr("Polynominal value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_NORMAL_LAST_BIT_IS_NOT_SET:
      errorstr = QString(QObject::tr("Normal polynominal's last bit is not set"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_HAS_EMPTY_VALUE:
      errorstr = QString(QObject::tr("Polynominal has empty value"));
      break;

    case ErrorCode::kERROR_CRC_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("Polynominal string cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_CRC_CALCULATOR_WIDTH_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Width value is out of range. It should be %1 or smaller.")).arg(
        constants::kMaxCrcAlgorithmWidth);
      break;

    case ErrorCode::kERROR_CRC_WIDTH_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("Width string cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Init value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("Init value string cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_CRC_XOROUT_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Xorout value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("Xorout value string cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Width value is out of range. It should be 64 or smaller."));
      break;

    case ErrorCode::kERROR_CRC_FINDER_POLY_START_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Polynominal value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_FINDER_POLY_END_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Polynominal value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_FINDER_INIT_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Init value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_CRC_FINDER_XOROUT_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Xorout value is out of range. It should match CRC width"));
      break;

    case ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = QString(QObject::tr("String cannot be converted to hexadecimal"));
      break;

    case ErrorCode::kERROR_STRING_CANNOT_BE_CONVERTED_TO_DECIMAL_VALUE:
      errorstr = QString(QObject::tr("String cannot be converted to decimal"));
      break;

    case ErrorCode::kERROR_VALUE_IS_OUT_OF_RANGE:
      errorstr = QString(QObject::tr("Value is out of range. It should match the width setting"));
      break;

    case ErrorCode::kERROR_STRING_IS_EMPTY:
      errorstr = QString(QObject::tr("String is empty or invalid"));
      break;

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
