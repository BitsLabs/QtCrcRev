#pragma once

#include "crcsolver.h"
#include <QString>
#include <memory>
#include <boost/multiprecision/cpp_int.hpp>
#include "error_code.h"
#include "common_defs.h"
///
/// \brief The CrcCalculator class
///

using uint128_t = boost::multiprecision::uint128_t;
class CrcCalcTab
{
public:
  explicit CrcCalcTab();
  virtual ~CrcCalcTab();
  ErrorCode                                 setParamWidthString(const QString &widthstr);
  quint8                                    getParamWidthValue() const;
  QString                                   getParamWidthString() const;
  ErrorCode                                 setParamPolyString(const QString &polystr, const CrcPolyRepr &rep);
  uint128_t                                 getParamPolyValue(const CrcPolyRepr &rep) const;
  QString                                   getParamPolyString(const CrcPolyRepr &rep) const;
  void                                      getActiveParamPolyString(QString &polystr, CrcPolyRepr &rep) const;
  void                                      getActiveParamPolyValue(uint128_t &polyval, CrcPolyRepr &rep) const;
  ErrorCode                                 setParamInitString(const QString &initstr, bool isdirect);
  uint128_t                                 getParamInitValue(const bool direct) const;
  QString                                   getParamInitString(const bool direct) const;
  bool                                      isActiveParamInitDirect() const;
  void                                      setRefin(const bool refin);
  bool                                      isRefin() const;
  ErrorCode                                 setParamXorOutString(const QString &xorstr);
  uint128_t                                 getParamXorOutValue() const;
  QString                                   getParamXorOutString() const;
  void                                      setRefout(const bool refout);
  bool                                      isRefout() const;
  void                                      setParamCheckString(const QString &str);
  void                                      setParamCheckValue(const uint128_t &check);
  QString                                   getParamCheckString() const;
  uint128_t                                 getParamCheckValue() const;
  void                                      setInputDataType(const CrcDataType type);
  void                                      setInputDataType(const QString &dataType);
  CrcDataType                               getInputDataType() const;
  QString                                   getCurrentInputDataTypeStr() const;
  void                                      setInputDataFromFile(bool fromfile);
  bool                                      getInputDataFromFile() const;
  QString                                   getInputDataStr() const;
  QByteArray                                getInputDataByteArray() const;
  void                                      setInputFileName(const QString &filename);
  void                                      setInputFileName(const char *filename);
  QString                                   getInputFileName() const;
  void                                      setInputFileDir(const QString &dir);
  void                                      setInputFileDir(const char *dir);
  QString                                   getInputFileDir() const;
  void                                      setAlgorithmName(const QString &name);
  QString                                   generateCustomAlgorithmName();
  QString                                   getAlgorithmName() const;
  void                                      setAlgorithmParameters(const CrcParams &params);
  CrcParams                                 getAlgorithmParameters() const;
  void                                      clearInputData();
  std::shared_ptr<QMap<QString, CrcParams>> getAlgorithmsMap() const;
  void                                      setAlgorithmsMap(const std::shared_ptr<QMap<QString,
                                                                                        CrcParams>> &algorithmsMap);
  const std::vector<CrcParams>              &getAlgorithms() const;
  void                                      setAlgorithms(const std::vector<CrcParams> &algorithms);

  QString                                   getHexDumpStr() const;
  void                                      setHexDumpStr(const QString &hexDumpStr);

  QString                                   getRawDirectInputString() const;
  void                                      setRawDirectInputString(const QString &rawDirectInputString);

  CrcDataType                               getRawDirectInputDataType() const;
  void                                      setRawDirectInputDataType(CrcDataType rawDirectInputDataType);

  QString                                   getActivePolyStr() const;
  void                                      setActivePolyStr(const QString &activePolyStr);

  CrcPolyRepr                               getActivePolyRep() const;
  void                                      setActivePolyRep(const CrcPolyRepr &activePolyRep);

  uint128_t                                 getCrcResultVal() const;
  void                                      setCrcResultVal(const uint128_t &crcResultVal);

  QString                                   getCrcResultHexStr() const;
  void                                      setCrcResultHexStr(const QString &crcResultHexStr);

  QString                                   getCrcResultOctStr() const;
  void                                      setCrcResultOctStr(const QString &crcResultOctStr);

  QString                                   getCrcResultBinStr() const;
  void                                      setCrcResultBinStr(const QString &crcResultBinStr);

  QByteArray                                getInputRawData() const;
  void                                      setInputRawData(const QByteArray &inputRawData);
  void                                      clearInputRawData();
  QByteArray                                getDirectInputPreviewData() const;
  void                                      setDirectInputPreviewData(const QByteArray &directInputPreviewData);
  QByteArray                                getDirectInputData() const;
  void                                      setDirectInputData(const QByteArray &directInputData);
private:
  DISALLOW_COPY_AND_ASSIGN(CrcCalcTab);
  void    setMaskAndHighBitValue(const quint8 &width);
  void    updateAllPolynominalsValue(uint128_t &poly, const CrcPolyRepr &rep);
  void    updateAllInitialsValue(uint128_t &init, bool isdirect);
  QString normalizeHexString(const QString &hexstr, bool removeleadingzero);
private:
  std::shared_ptr<QMap<QString, CrcParams>> algorithmsMap_;
  std::vector<CrcParams> algorithms_;
  QString     widthStr_;
  QString     activePolyStr_;
  CrcPolyRepr activePolyRep_;
  QString     m_activeInitStr;
  QString     m_xoroutStr;
  QString     m_checkStr;
  QString     m_inputFileBaseDir;
  QString     inputFileName_;
  QByteArray  directInputPreviewData_;
  QByteArray  directInputData_;
  CrcDataType inputDataType_;
  bool        m_activeInitIsDirect;
  bool        m_refin;
  bool        m_refout;
  bool        inputDataFromFile_;
  QString     m_hexDumpStr;
  CrcParams   m_inputParams;
  quint8      m_widthValue;
  QString     m_rawDirectInputString;
  CrcDataType m_rawDirectInputDataType;
  uint128_t   m_activePolyValue;
  uint128_t   m_normalPolyValue;
  uint128_t   m_reversedPolyValue;
  uint128_t   m_reciprocalPolyValue;
  uint128_t   m_koopmanPolyValue;
  uint128_t   m_activeInitValue;
  uint128_t   m_directInitValue;
  uint128_t   m_nondirectInitValue;
  uint128_t   m_xoroutValue;
  uint128_t   m_checkValue;
  uint128_t   m_crcMask;
  uint128_t   m_highBit;
  uint128_t   m_crcResultVal;
  QString     m_crcResultHexStr;
  QString     m_crcResultOctStr;
  QString     m_crcResultDecStr;
  QString     m_crcResultBinStr;
}; // class CrcCalcTab
