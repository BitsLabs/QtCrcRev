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
    ErrorCode                                 setParamWidthString(const QString& widthstr);
    quint8                                    getParamWidthValue() const;
    QString                                   getParamWidthString() const;
    ErrorCode                                 setParamPolyString(const QString& polystr, const CrcPolyRepr& rep);
    uint128_t                                 getParamPolyValue(const CrcPolyRepr& rep) const;
    QString                                   getParamPolyString(const CrcPolyRepr& rep) const;
    void                                      getActiveParamPolyString(QString& polystr, CrcPolyRepr& rep) const;
    void                                      getActiveParamPolyValue(uint128_t& polyval, CrcPolyRepr& rep) const;
    ErrorCode                                 setParamInitString(const QString& initstr, bool isdirect);
    uint128_t                                 getParamInitValue(const bool direct) const;
    QString                                   getParamInitString(const bool direct) const;
    void                                      setRefin(const bool refin);
    bool                                      isRefin() const;
    ErrorCode                                 setParamXorOutString(const QString& xorstr);
    uint128_t                                 getParamXorOutValue() const;
    QString                                   getParamXorOutString() const;
    void                                      setRefout(const bool refout);
    bool                                      isRefout() const;
    void                                      setParamCheckString(const QString& str);
    void                                      setInputParamCheckValue(const uint128_t& check);
    QString                                   getParamCheckString() const;
    uint128_t                                 getParamCheckValue() const;
    void                                      setInputDataType(const CrcDataType type);
    void                                      setInputDataType(const QString& dataType);
    CrcDataType                               getInputDataType() const;
    QString                                   getCurrentInputDataTypeStr() const;
    void                                      setInputDataFromFile(bool fromfile);
    bool                                      getInputDataFromFile() const;
    QString                                   getInputDataStr() const;
    void                                      setInputFileName(const QString& filename);
    void                                      setInputFileName(const char* filename);
    QString                                   getInputFileName() const;
    void                                      setInputFileDir(const QString& dir);
    void                                      setInputFileDir(const char* dir);
    QString                                   getInputFileDir() const;
    void                                      setAlgorithmName(const QString& name);
    QString                                   generateCustomAlgorithmName();
    QString                                   getAlgorithmName() const;
    void                                      setAlgorithmParameters(const CrcInputParams& params);
    CrcInputParams                                 getInputParams() const;
    void                                      clearInputData();
    std::shared_ptr<QMap<QString, CrcInputParams>> algorithmsMap() const;
    void                                      setAlgorithmsMap(const std::shared_ptr<QMap<QString,
                                                                                          CrcInputParams>>& algorithmsMap);
    const std::vector<CrcInputParams>&             algorithms() const;
    void                                      setAlgorithms(const std::vector<CrcInputParams>& algorithms);
    QString                                   hexDumpStr() const;
    void                                      setHexDumpStr(const QString& hexDumpStr);
    QString                                   rawDirectInputString() const;
    void                                      setRawDirectInputString(const QString& rawDirectInputString);
    CrcDataType                               rawDirectInputDataType() const;
    void                                      setRawDirectInputDataType(CrcDataType rawDirectInputDataType);
    QString                                   activePolyStr() const;
    void                                      setActivePolyStr(const QString& activePolyStr);
    CrcPolyRepr                               activePolyRep() const;
    void                                      setActivePolyRep(const CrcPolyRepr& activePolyRep);
    uint128_t                                 crcResultVal() const;
    void                                      setCrcResultVal(const uint128_t& crcResultVal);
    QString                                   crcResultHexStr() const;
    void                                      setCrcResultHexStr(const QString& crcResultHexStr);
    QString                                   crcResultOctStr() const;
    void                                      setCrcResultOctStr(const QString& crcResultOctStr);
    QString                                   crcResultBinStr() const;
    void                                      setCrcResultBinStr(const QString& crcResultBinStr);
    QByteArray                                inputRawData() const;
    void                                      setInputRawData(const QByteArray& inputRawData);
    void                                      clearInputRawData();
    QByteArray                                directInputPreviewData() const;
    void                                      setDirectInputPreviewData(const QByteArray& directInputPreviewData);
    QByteArray                                directInputData() const;
    void                                      setDirectInputData(const QByteArray& directInputData);
    QString                                   widthStr() const;
    void                                      setWidthStr(const QString& widthStr);
    QString                                   activeInitStr() const;
    void                                      setActiveInitStr(const QString& activeInitStr);
    QString                                   xorOutStr() const;
    void                                      setXorOutStr(const QString& xorOutStr);
    QString                                   checkStr() const;
    void                                      setCheckStr(const QString& checkStr);
    bool                                      reflectInput() const;
    void                                      setReflectInput(bool reflectInput);
    bool                                      reflectOutput() const;
    void                                      setReflectOutput(bool reflectOutput);
    bool                                      activeInitIsDirect() const;
    void                                      setActiveInitIsDirect(bool activeInitIsDirect);
    CrcInputParams                                 inputParams() const;
    void                                      setInputParams(const CrcInputParams& inputParams);
    uint128_t                                 activePolyValue() const;
    void                                      setActivePolyValue(const uint128_t& activePolyValue);
    uint128_t                                 normalPolyValue() const;
    void                                      setNormalPolyValue(const uint128_t& normalPolyValue);
    QString                                   crcResultDecStr() const;
    void                                      setCrcResultDecStr(const QString& crcResultDecStr);
    uint128_t                                 highBit() const;
    void                                      setHighBit(const uint128_t& highBit);
    uint128_t                                 crcMask() const;
    void                                      setCrcMask(const uint128_t& crcMask);
    uint128_t                                 checkValue() const;
    void                                      setCheckValue(const uint128_t& checkValue);
    uint128_t                                 xorOutValue() const;
    void                                      setXorOutValue(const uint128_t& xorOutValue);
    uint128_t                                 nondirectInitValue() const;
    void                                      setNondirectInitValue(const uint128_t& nondirectInitValue);
    uint128_t                                 directInitValue() const;
    void                                      setDirectInitValue(const uint128_t& directInitValue);
    uint128_t                                 koopmanPolyValue() const;
    void                                      setKoopmanPolyValue(const uint128_t& koopmanPolyValue);
    uint128_t                                 reciprocalPolyValue() const;
    void                                      setReciprocalPolyValue(const uint128_t& reciprocalPolyValue);
    uint128_t                                 reversedPolyValue() const;
    void                                      setReversedPolyValue(const uint128_t& reversedPolyValue);
    quint8                                    widthValue() const;
    void                                      setWidthValue(const quint8& widthValue);
    QString                                   inputFileBaseDir() const;
    void                                      setInputFileBaseDir(const QString& inputFileBaseDir);
    CrcSolver*                                solver() const;
    void                                      setSolver(CrcSolver* solver);
    QThread*                                  thread() const;
    void                                      setThread(QThread* thread);
    QString                                   genCrcDefintions(const CrcInputParams& params);
    const QString &crcDefinitions() const;
    void setCrcDefinitions(const QString &newCrcDefinitions);

private:
    DISALLOW_COPY_AND_ASSIGN(CrcCalcTab);
    void    setMaskAndHighBitValue(const quint8& width);
    void    updateAllPolynominalsValue(uint128_t& poly, const CrcPolyRepr& rep);
    void    updateAllInitialsValue(uint128_t& init, bool isdirect);
    QString normalizeHexString(const QString& hexstr, bool removeleadingzero);
private:
    std::shared_ptr<QMap<QString, CrcInputParams>> algorithmsMap_;
    std::vector<CrcInputParams> algorithms_;
    QString     widthStr_;
    QString     activePolyStr_;
    CrcPolyRepr activePolyRep_;
    QString     activeInitStr_;
    QString     xorOutStr_;
    QString     checkStr_;
    bool        isFromFile_;
    QString     inputFileBaseDir_;
    QString     inputFileName_;
    QByteArray  directInputPreviewData_;
    QByteArray  directInputData_;
    CrcDataType inputDataType_;
    bool        activeInitIsDirect_;
    bool        reflectInput_;
    bool        reflectOutput_;
    bool        inputDataFromFile_;
    QString     hexDumpStr_;
    CrcInputParams   inputParams_;
    quint8      widthValue_;
    QString     rawDirectInputString_;
    CrcDataType rawDirectInputDataType_;
    uint128_t   activePolyValue_;
    uint128_t   normalPolyValue_;
    uint128_t   reversedPolyValue_;
    uint128_t   reciprocalPolyValue_;
    uint128_t   koopmanPolyValue_;
    uint128_t   activeInitValue_;
    uint128_t   directInitValue_;
    uint128_t   nondirectInitValue_;
    uint128_t   xorOutValue_;
    uint128_t   checkValue_;
    uint128_t   crcMask_;
    uint128_t   highBit_;
    uint128_t   crcResultVal_;
    QString     crcResultHexStr_;
    QString     crcResultOctStr_;
    QString     crcResultDecStr_;
    QString     crcResultBinStr_;
    QString     crcDefinitions_;
    CrcSolver*  solver_;
    QThread*    thread_;
};                                // class CrcCalcTab
