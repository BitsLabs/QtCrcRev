#pragma once


#include <QString>
#include <QObject>
#include "constants.h"

enum class ErrorCode
{
    kERROR_NO_ERROR                                                = 0,
    kERROR_CRC_POLYNOMINAL_VALUE_IS_OUT_OF_RANGE                   = 1,
    kERROR_CRC_POLYNOMINAL_NORMAL_LAST_BIT_IS_NOT_SET              = 2,
    kERROR_CRC_POLYNOMINAL_HAS_EMPTY_VALUE                         = 3,
    kERROR_CRC_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE = 4,
    kERROR_CRC_CALCULATOR_WIDTH_VALUE_IS_OUT_OF_RANGE              = 5,
    kERROR_CRC_WIDTH_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE       = 6,
    kERROR_CRC_INIT_VALUE_IS_OUT_OF_RANGE                          = 7,
    kERROR_CRC_INIT_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE        = 8,
    kERROR_CRC_XOROUT_VALUE_IS_OUT_OF_RANGE                        = 9,
    kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE         = 10,
    kERROR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE                 = 11,
    kERROR_STRING_CANNOT_BE_CONVERTED_TO_DECIMAL_VALUE             = 12,
    kERROR_STRING_IS_EMPTY                                         = 13,
    kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE                  = 14,
    kERROR_CRC_FINDER_POLY_START_IS_OUT_OF_RANGE                   = 15,
    kERROR_CRC_FINDER_POLY_END_IS_OUT_OF_RANGE                     = 16,
    kERROR_CRC_FINDER_INIT_IS_OUT_OF_RANGE                         = 17,
    kERROR_CRC_FINDER_XOROUT_IS_OUT_OF_RANGE                       = 18,
    kERROR_VALUE_IS_OUT_OF_RANGE                                   = 19,
    KERROR_UNKNOW_ERROR                                            = 20,
    KERROR_LAST_ERROR                                              = 21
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
          errorstr = QString(QObject::tr("Width value is out of range. It should be between 2 and %1.")).arg(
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
          errorstr = QString(QObject::tr("XorOut value is out of range. It should match CRC width"));
          break;

      case ErrorCode::kERROR_CRC_XOR_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
          errorstr = QString(QObject::tr("XorOut value string cannot be converted to hexadecimal"));
          break;

      case ErrorCode::kERROR_CRC_FINDER_WIDTH_VALUE_IS_OUT_OF_RANGE:
          errorstr = QString(QObject::tr("Width value is out of range. It should be between 2 and 64."));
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
          errorstr = QString(QObject::tr("XorOut value is out of range. It should match CRC width"));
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
    } // switch

    return errorstr;
} // ErrorCodeString
