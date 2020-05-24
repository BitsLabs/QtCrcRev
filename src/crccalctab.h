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
  QString                                   getWidthStr() const;
  void                                      setWidthStr(const QString &widthStr);

  QString                                   getActiveInitStr() const;
  void                                      setActiveInitStr(const QString &activeInitStr);

  QString                                   getXorOutStr() const;
  void                                      setXorOutStr(const QString &xorOutStr);

  QString                                   getCheckStr() const;
  void                                      setCheckStr(const QString &checkStr);
  bool                                      getReflectInput() const;
  void                                      setReflectInput(bool reflectInput);

  bool                                      getReflectOutput() const;
  void                                      setReflectOutput(bool reflectOutput);

  bool                                      getActiveInitIsDirect() const;
  void                                      setActiveInitIsDirect(bool activeInitIsDirect);
  CrcParams                                 getInputParams() const;
  void                                      setInputParams(const CrcParams &inputParams);
  uint128_t                                 getActivePolyValue() const;
  void                                      setActivePolyValue(const uint128_t &activePolyValue);
  uint128_t                                 getNormalPolyValue() const;
  void                                      setNormalPolyValue(const uint128_t &normalPolyValue);
  CrcSolverState                            getState() const;
  void                                      setState(const CrcSolverState &state);

  QString                                   getCrcResultDecStr() const;
  void                                      setCrcResultDecStr(const QString &crcResultDecStr);

  uint128_t                                 getHighBit() const;
  void                                      setHighBit(const uint128_t &highBit);

  uint128_t                                 getCrcMask() const;
  void                                      setCrcMask(const uint128_t &crcMask);

  uint128_t                                 getCheckValue() const;
  void                                      setCheckValue(const uint128_t &checkValue);

  uint128_t                                 getXorOutValue() const;
  void                                      setXorOutValue(const uint128_t &xorOutValue);

  uint128_t                                 getNondirectInitValue() const;
  void                                      setNondirectInitValue(const uint128_t &nondirectInitValue);

  uint128_t                                 getDirectInitValue() const;
  void                                      setDirectInitValue(const uint128_t &directInitValue);

  uint128_t                                 getKoopmanPolyValue() const;
  void                                      setKoopmanPolyValue(const uint128_t &koopmanPolyValue);

  uint128_t                                 getReciprocalPolyValue() const;
  void                                      setReciprocalPolyValue(const uint128_t &reciprocalPolyValue);

  uint128_t                                 getReversedPolyValue() const;
  void                                      setReversedPolyValue(const uint128_t &reversedPolyValue);

  quint8                                    getWidthValue() const;
  void                                      setWidthValue(const quint8 &widthValue);

  QString                                   getInputFileBaseDir() const;
  void                                      setInputFileBaseDir(const QString &inputFileBaseDir);
private:
  DISALLOW_COPY_AND_ASSIGN(CrcCalcTab);
  void    setMaskAndHighBitValue(const quint8 &width);
  void    updateAllPolynominalsValue(uint128_t &poly, const CrcPolyRepr &rep);
  void    updateAllInitialsValue(uint128_t &init, bool isdirect);
  QString normalizeHexString(const QString &hexstr, bool removeleadingzero);
private:
  std::shared_ptr<QMap<QString, CrcParams>> algorithmsMap_;
  std::vector<CrcParams> algorithms_;
  QString        widthStr_;
  QString        activePolyStr_;
  CrcPolyRepr    activePolyRep_;
  QString        activeInitStr_;
  QString        xorOutStr_;
  QString        checkStr_;
  bool           isFromFile_;
  QString        inputFileBaseDir_;
  QString        inputFileName_;
  QByteArray     directInputPreviewData_;
  QByteArray     directInputData_;
  CrcDataType    inputDataType_;
  bool           activeInitIsDirect_;
  bool           reflectInput_;
  bool           reflectOutput_;
  bool           inputDataFromFile_;
  QString        hexDumpStr_;
  CrcParams      inputParams_;
  quint8         widthValue_;
  QString        rawDirectInputString_;
  CrcDataType    rawDirectInputDataType_;
  uint128_t      activePolyValue_;
  uint128_t      normalPolyValue_;
  uint128_t      reversedPolyValue_;
  uint128_t      reciprocalPolyValue_;
  uint128_t      koopmanPolyValue_;
  uint128_t      activeInitValue_;
  uint128_t      directInitValue_;
  uint128_t      nondirectInitValue_;
  uint128_t      xorOutValue_;
  uint128_t      checkValue_;
  uint128_t      crcMask_;
  uint128_t      highBit_;
  uint128_t      crcResultVal_;
  QString        crcResultHexStr_;
  QString        crcResultOctStr_;
  QString        crcResultDecStr_;
  QString        crcResultBinStr_;
  CrcSolverState state_;
}; // class CrcCalcTab
