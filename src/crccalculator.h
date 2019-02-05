#ifndef CRCCALCULATOR_H
#define CRCCALCULATOR_H

#include "crcsolver.h"
#include <QString>
#include <memory>
#include <boost/multiprecision/cpp_int.hpp>
#include "error_code.h"
///
/// \brief The CrcCalculator class
///


class CrcCalculator
{
public:
  explicit CrcCalculator();
  virtual ~CrcCalculator();
  ErrorCode                                 setParamWidthString(const QString &widthstr);
  quint8                                    getParamWidthValue();
  QString                                   getParamWidthString() const;
  ErrorCode                                 setParamPolyString(const QString &polystr, const PolyRep &rep);
  boost::multiprecision::uint128_t          getParamPolyValue(const PolyRep &rep) const;
  QString                                   getParamPolyString(const PolyRep &rep) const;
  void                                      getActiveParamPolyString(QString &polystr, PolyRep &rep) const;
  void                                      getActiveParamPolyValue(boost::multiprecision::uint128_t &polyval,
                                                                    PolyRep                          &rep) const;
  ErrorCode                                 setParamInitString(const QString &initstr, bool isdirect);
  boost::multiprecision::uint128_t          getParamInitValue(const bool direct) const;
  QString                                   getParamInitString(const bool direct) const;
  bool                                      isActiveParamInitDirect() const;
  void                                      setRefin(const bool refin);
  bool                                      isRefin() const;
  ErrorCode                                 setParamXorOutString(const QString &xorstr);
  boost::multiprecision::uint128_t          getParamXorOutValue() const;
  QString                                   getParamXorOutString() const;
  void                                      setRefout(const bool refout);
  bool                                      isRefout() const;
  void                                      setParamCheckString(const QString &str);
  void                                      setParamCheckValue(const boost::multiprecision::uint128_t &check);
  QString                                   getParamCheckString() const;
  boost::multiprecision::uint128_t          getParamCheckValue() const;
  void                                      setInputDataTypeByIndex(const int index);
  void                                      setInputDataTypeByType(const DataType type);
  void                                      setInputDataTypeStr(const QString &dataType);
  DataType                                  getCurrentInputDataType() const;
  QString                                   getInputDataTypeStr(const int index) const;
  QString                                   getCurrentInputDataTypeStr() const;
  void                                      setInputDataFromFile(bool fromfile);
  bool                                      getInputDataFromFile() const;
  void                                      setInputData(const QString &data, const DataType datatype);
  void                                      setInputDataBytes(QByteArray &bytes);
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

  DataType                                  getRawDirectInputDataType() const;
  void                                      setRawDirectInputDataType(DataType rawDirectInputDataType);

  QString                                   getActivePolyStr() const;
  void                                      setActivePolyStr(const QString &activePolyStr);

  PolyRep                                   getActivePolyRep() const;
  void                                      setActivePolyRep(const PolyRep &activePolyRep);

private:
  void    setMaskAndHighBitValue(const quint8 &width);
  void    updateAllPolynominalsValue(boost::multiprecision::uint128_t &poly, const PolyRep &rep);
  void    updateAllInitialsValue(boost::multiprecision::uint128_t &init, bool isdirect);
  QString normalizeHexString(const QString &hexstr, bool removeleadingzero);

private:
  std::shared_ptr<QMap<QString, CrcParams>> m_algorithmsMap;
  std::vector<CrcParams> m_algorithms;
  QString    m_widthStr;
  QString    m_activePolyStr;
  PolyRep    m_activePolyRep;
  QString    m_activeInitStr;
  QString    m_xoroutStr;
  QString    m_checkStr;
  QString    m_inputFileBaseDir;
  QString    m_inputFileName;
  QByteArray m_inputData;
  DataType   m_inputDataType;
  bool       m_activeInitIsDirect;
  bool       m_refin;
  bool       m_refout;
  bool       m_inputFromFile;
  QString    m_hexDumpStr;
  CrcParams  m_inputParams;
  quint8     m_widthValue;
  QString    m_rawDirectInputString;
  DataType   m_rawDirectInputDataType;
  boost::multiprecision::uint128_t m_activePolyValue;
  boost::multiprecision::uint128_t m_normalPolyValue;
  boost::multiprecision::uint128_t m_reversedPolyValue;
  boost::multiprecision::uint128_t m_reciprocalPolyValue;
  boost::multiprecision::uint128_t m_koopmanPolyValue;
  boost::multiprecision::uint128_t m_activeInitValue;
  boost::multiprecision::uint128_t m_directInitValue;
  boost::multiprecision::uint128_t m_nondirectInitValue;
  boost::multiprecision::uint128_t m_xoroutValue;
  boost::multiprecision::uint128_t m_checkValue;
  boost::multiprecision::uint128_t m_crcMask;
  boost::multiprecision::uint128_t m_highBit;
};


#endif // ifndef CRCCALCULATOR_H
