#ifndef ERROR_CODE_H
#define ERROR_CODE_H

#include <QString>

enum class ErrorCode
{
  kERROR_NO_ERROR = 0,
  kERROR_POLYNOMINAL_STRING_HAS_INVALID_LENGTH,
  kERROR_NORMAL_POLYNOMINAL_LAST_BIT_IS_NOT_SET,
  kERROR_POLYNOMINAL_HAS_EMPTY_VALUE,
  kERROR_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE,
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
      errorstr = "No Error";
      break;

    case ErrorCode::kERROR_POLYNOMINAL_STRING_HAS_INVALID_LENGTH:
      errorstr = "Polynominal String Has Invalid Length";
      break;

    case ErrorCode::kERROR_NORMAL_POLYNOMINAL_LAST_BIT_IS_NOT_SET:
      errorstr = "Normal Polynominal's Last Bit Is Not Set";
      break;

    case ErrorCode::kERROR_POLYNOMINAL_HAS_EMPTY_VALUE:
      errorstr = "Polynominal Has Empty Value";
      break;

    case ErrorCode::kERROR_POLYNOMINAL_STRING_CANNOT_BE_CONVERTED_TO_HEX_VALUE:
      errorstr = "Polynominal String Cannot Be Converted To Hex Value";
      break;

    case ErrorCode::KERROR_UNKNOW_ERROR:
      errorstr = "Unknown Error";
      break;

    default:
      errorstr = QString("Unknow Error: %1").arg(static_cast<int>(code));
      break;
  }

  return errorstr;
}


#endif // ERROR_CODE_H
