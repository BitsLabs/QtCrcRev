// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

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
  ErrorCode                         setParamWidthString(const QString& widthstr);
  quint8                            getParamWidthValue() const;
  ErrorCode                         setParamPolyString(const QString& polystr, const CrcPolyRepr& rep);
  uint128_t                         getParamPolyValue(const CrcPolyRepr& rep) const;
  QString                           getParamPolyString(const CrcPolyRepr& rep) const;
  void                              getActiveParamPolyString(QString& polystr, CrcPolyRepr& rep) const;
  ErrorCode                         setParamInitString(const QString& initstr, bool isdirect);
  QString                           getParamInitString(const bool direct) const;
  void                              setRefin(const bool refin);
  ErrorCode                         setParamXorOutString(const QString& xorstr);
  QString                           getParamXorOutString() const;
  void                              setRefout(const bool refout);
  void                              setParamCheckString(const QString& str);
  void                              setInputParamCheckValue(const uint128_t& check);
  void                              setInputDataType(const CrcDataType type);
  void                              setInputDataType(const QString& dataType);
  CrcDataType                       getInputDataType() const;
  void                              setInputDataFromFile(bool fromfile);
  bool                              getInputDataFromFile() const;
  void                              setInputFileName(const QString& file_name);
  void                              setInputFileName(const char *file_name);
  QString                           getInputFileName() const;
  void                              setInputFileDir(const QString& dir);
  void                              setInputFileDir(const char *dir);
  QString                           getInputFileDir() const;
  void                              setAlgorithmName(const QString& name);
  QString                           generateCustomAlgorithmName() const;
  QString                           getAlgorithmName() const;
  void                              setAlgorithmParameters(const CrcInputParams& params);
  CrcInputParams                    getInputParams() const;
  void                              clearInputData();
  QString                            activePolyStr() const;
  void                               setActivePolyStr(const QString& activePolyStr);
  CrcPolyRepr                        activePolyRep() const;
  void                               setActivePolyRep(const CrcPolyRepr& activePolyRep);
  QString                            crcResultHexStr() const;
  void                               setCrcResultHexStr(const QString& crcResultHexStr);
  QString                            crcResultBinStr() const;
  void                               setCrcResultBinStr(const QString& crcResultBinStr);
  QByteArray                         directInputPreviewData() const;
  void                               setDirectInputPreviewData(const QByteArray& directInputPreviewData);
  QByteArray                         directInputData() const;
  void                               setDirectInputData(const QByteArray& directInputData);
  QString                            widthStr() const;
  QString                            activeInitStr() const;
  QString                            xorOutStr() const;
  QString                            checkStr() const;
  bool                               reflectInput() const;
  bool                               reflectOutput() const;
  bool                               activeInitIsDirect() const;
  CrcInputParams                     inputParams() const;
  uint128_t                          activePolyValue() const;
  uint128_t                          normalPolyValue() const;
  uint128_t                          highBit() const;
  uint128_t                          crcMask() const;
  uint128_t                          checkValue() const;
  void                               setCheckValue(const uint128_t& checkValue);
  uint128_t                          xorOutValue() const;
  uint128_t                          nondirectInitValue() const;
  uint128_t                          directInitValue() const;
  uint128_t                          koopmanPolyValue() const;
  uint128_t                          reciprocalPolyValue() const;
  uint128_t                          reversedPolyValue() const;
  quint8                             widthValue() const;
  QString                            inputFileBaseDir() const;
  void                               setInputFileBaseDir(const QString& inputFileBaseDir);
  CrcSolver*                         solver() const;
  QThread*                           thread() const;


private:
  DISALLOW_COPY_AND_ASSIGN(CrcCalcTab);
  void    setMaskAndHighBitValue(const quint8& width);
  void    updateAllPolynomials(uint128_t& poly, const CrcPolyRepr& rep);
  void    updateAllInitialsValue(uint128_t& init, bool isdirect);
  QString normalizeHexString(const QString& hexstr, bool removeleadingzero) const;

private:
  QString                           widthStr_;
  QString                           activePolyStr_;
  CrcPolyRepr                       activePolyRep_{};
  QString                           activeInitStr_;
  QString                           xorOutStr_;
  QString                           checkStr_;
  QString                           inputFileBaseDir_;
  QString                           inputFileName_;
  QByteArray                        directInputPreviewData_;
  QByteArray                        directInputData_;
  CrcDataType                       inputDataType_{};
  bool                              activeInitIsDirect_{};
  bool                              reflectInput_{};
  bool                              reflectOutput_{};
  bool                              inputDataFromFile_{};
  CrcInputParams                    inputParams_{};
  quint8                            widthValue_{};
  uint128_t                         activePolyValue_;
  uint128_t                         normalPolyValue_;
  uint128_t                         reversedPolyValue_;
  uint128_t                         reciprocalPolyValue_;
  uint128_t                         koopmanPolyValue_;
  uint128_t                         activeInitValue_;
  uint128_t                         directInitValue_;
  uint128_t                         nondirectInitValue_;
  uint128_t                         xorOutValue_;
  uint128_t                         checkValue_;
  uint128_t                         crcMask_;
  uint128_t                         highBit_;
  QString                           crcResultHexStr_;
  QString                           crcResultBinStr_;

  CrcSolver *                       solver_;
  QThread *                         thread_;
};                                // class CrcCalcTab
