/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it
 * under the  terms  of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#pragma once

#include <QString>
#include <QtCore/qglobal.h>
#include <QThread>
#include <QByteArray>
#include <QVector>
#include <QMutex>
#include <QBitArray>
#include <QSet>
#include <boost/multiprecision/cpp_int.hpp>
#include "model.h"
#include "crc.h"
#include "common_defs.h"

struct CrcSearchParam
{
  QList<QByteArray> data;
  int               width;
  quint64           polystart;
  quint64           polyend;
};


struct CrcSearchResult
{
  QString name;
  quint64 poly;
  quint64 init;
  quint64 xorout;
  int     width;
  bool    refin;
  bool    refout;
};


struct CrcInputParams
{
  QString name;
  quint8  width;
  bool    refin;
  bool    refout;
  quint64 poly_h;
  quint64 poly;
  quint64 init_h;
  quint64 init;
  quint64 xorout_h;
  quint64 xorout;
  quint64 check_h;
  quint64 check;
  quint64 residue_h;
  quint64 residue;
  QString checkstr;

  bool
  operator==(const CrcInputParams& c2) const
  {
    if (this == &c2)
    {
      return true;
    }

    return (this->width == c2.width) && (this->refin == c2.refin) && (this->refout == c2.refout) &&
           (this->poly == c2.poly) && (this->poly_h == c2.poly_h) && (this->init == c2.init) &&
           (this->init_h == c2.init_h) &&
           (this->xorout == c2.xorout) && (this->xorout_h == c2.xorout_h);
  }
};


Q_DECLARE_METATYPE(CrcInputParams);

enum class CrcPolyRepr
{
  kCRC_POLY_REPR_NORMAL,
  kCRC_POLY_REPR_REVERSED,
  kCRC_POLY_REPR_RECIPROCAL,
  kCRC_POLY_REPR_KOOPMAN,
  kCRC_POLY_REPR_UNKNOWN
};


Q_DECLARE_METATYPE(CrcSolverState);

enum class CrcMethod
{
  BitByBit,
  BitBitFast,
  TableDriven
};


enum class DataCategory
{
  Invalid                     = 0,
  OneEntry                    = 1,
  TwoEntriesDiffSize          = 2,
  TwoEntriesSameSize          = 3,
  ThreeMoreEntriesDiffSize    = 4,
  ThreeMoreEntriesTwoSameSize = 5
};


using ReflectOptions = QList<QPair<bool, bool>>;
using XinXoutOptions = QList<QPair<quint64, quint64>>;
using CrcDataValuePair = QPair<QByteArray, quint64>;
class CrcSolver final : public QObject
{
  Q_OBJECT

public:
  CrcSolver() = default;
  ~CrcSolver() = default;
  using uint128_t = boost::multiprecision::uint128_t;
  uint128_t calcCrc128(const QByteArray& inData, std::size_t& processed_bytes);
  uint128_t calcCrc128(const QString &   file_name,
                       const CrcDataType type,
                       std::size_t       flag,
                       std::size_t &     processed_bytes);
  uint128_t             calculateCheck();
  uint128_t             calculateCheck(const QString& definition);
  quint64*              getLookupTable() const;
  quint64*              getReflectedLookupTable() const;
  QString               getLookupTableStr() const;
  QString               getSlicingBy8LookupTableStr() const;
  bool                  exportLookupTableToFile(const QString& file_name);
  bool                  generateSourceCodeToFile(const QString& dir_name, const QString& name);
  void                  setupCrcModel(const CrcInputParams& input_param);
  bool                  getId() const;
  void                  setId(int id);
  CrcSolverState        state() const;
  void                  setState(const CrcSolverState& state);
  CrcSolverType         getType() const;
  void                  setType(const CrcSolverType& type);
  QString               getModelName() const;
  void                  setModelName(const QString& model_name);
  model_t               getModel() const;
  void                  setModel(const model_t& model);
  int                   getMyId() const;
  void                  setMyId(int myId);
  QVector<uint128_t>    getTableByte128() const;
  void                  setTableByte128(const QVector<uint128_t>& table_bytes128);
  QVector<uint128_t>    getTableWord128() const;
  void                  setTableWord128(const QVector<uint128_t>& table_word128);
  QVector<uint128_t>    getTable128() const;
  void                  setTable128(const QVector<uint128_t>& table128);
  int                   getTblIdxWidth() const;
  void                  setTblIdxWidth(int tblIdxWidth);
  int                   getSliceBy() const;
  void                  setSliceBy(int sliceBy);
  int                   getCrcShift() const;
  void                  setCrcShift(int crcShift);
  QString               inputFilename() const;
  void                  setInputFilename(const QString inputFilename);
  CrcDataType           inputDatatype() const;
  void                  setInputDatatype(const CrcDataType& inputData);
  QByteArray            inputData() const;
  void                  setInputData(const QByteArray& inputData);
  std::size_t           inputFlag() const;
  void                  setInputFlag(const std::size_t& inputFlag);
  quint64               tag() const;
  void                  setTag(quint64 newTag);

  const CrcSearchParam& crcSearchParam() const;

  void                  setCrcSearchParam(const CrcSearchParam& newCrcSearchParam);

  QString getCrcDefinitions() const { return crcDefinitions_; }
  void setcrcDefinitions(const QString& defines) { crcDefinitions_ = defines; }

private:
  QString            crcDefinitions_;
  QString            modelName_;
  model_t            model_;
  int                myId_;
  CrcSolverType      type_;
  CrcSolverState     state_ = CrcSolverState::kSTATE_READY;
  int                tblIdxWidth_ = 8;
  int                sliceBy_ = 1;
  QVector<uint128_t> table128_ = QVector<uint128_t>(1 << tblIdxWidth_, 0);
  QVector<uint128_t> tableByte128_ = QVector<uint128_t>(256, 0);
  QVector<uint128_t> tableWord128_ = QVector<uint128_t>(16 * 256, 0);
  QVector<quint64>   table64_ = QVector<quint64>(256, 0);
  int                crcShift_;
  uint128_t          msbmask128_;
  uint128_t          crcmask128_;
  quint64            msbmask64_;
  quint64            crcmask64_;
  QVector<quint64>   matrixTn64_;
  QBitArray          freeVariable_ = QBitArray(64, false);
  QSet<quint64>      initVals_;
  QString            crcDefinition_;
  QString            inputFilename_;
  CrcDataType        inputDatatype_;
  QByteArray         inputData_;
  std::size_t        inputFlag_;
  CrcSearchParam     crcSearchParam_;
  quint64            tag_;

signals:
  void dumpQByteArrayDoneSig(const QString& text);
  void ccCalculateDoneSig(const uint128_t& result, std::size_t totalsize, std::size_t processed_bytes, bool reason);
  void crcCalThreadFinishedSig();
  void crcCodeGenerationDoneSig();
  void openFileReadFailedSig(const QString& file_name, const QString& error, const QString& extra);
  void openFileWriteFailedSig(const QString& file_name, const QString& error, const QString& extra);
  void progressBarUpdatedSig(int progress);
  void testsignale();
  void crcDataUpdateSig(const QByteArray& data);
  void updateProcessedBytesSig(qint64 processed_bytes, qint64 totalbytes);
  void cfSearchPolyCompletedSig();
  void cfSearchParamsDoneSig(int tag);
  void cfSearchPolyNewPolySig(CrcInputParams params);
  void cfSearchParamsNewParamSig(CrcInputParams param);
  void updateMainWindowStatusBarMsgSig(QString msg, int timeout);
  void updateWipGuiInfoSig(const QString &      op,
                           const QString &      extra,
                           const float          percentage,
                           const QString &      elapsed,
                           const QString &      remain,
                           const QString &      total,
                           const CrcSolverState runningstate);

public slots:
  void on_crcCalculateThreadStarted();
  void startCrcCalculation(const QString &    file_name,
                           const CrcDataType  type,
                           const QByteArray & bytes,
                           const std::size_t  flag);

  void on_polySearchThreadStart();

  void crcPolySearch(const CrcSearchParam& search_param);
  void on_startCrcParamsSearch(const QByteArray& data1,
                               const QByteArray& data2,
                               const QByteArray& data3,
                               const int         width,
                               const quint64     polystart,
                               const quint64     polyend,
                               const quint64     init,
                               const quint64     xorout,
                               const bool        refin,
                               const bool        refout,
                               const int         tag);
  void on_pauseCrcSearch(bool paused);

private:
  quint8*   removeBOM(quint8 *data, qint32& size);

  uint128_t calcCrcBinaryFile(const QString &   file_name,
                              const CrcDataType datatype,
                              std::size_t &     processed_bytes);
  uint128_t calcCrcBinaryFile128(const QString &   file_name,
                                 const CrcDataType datatype,
                                 std::size_t &     processed_bytes);
  quint64 calcCrcBinaryFile64(const QString &   file_name,
                              const CrcDataType datatype,
                              std::size_t &     processed_bytes);

  QString   lookupTableStr(const quint64 *table, const qint32 length, const quint8 crcwidth) const;
  void      crcProcessModel128(model_t *model);
  uint128_t calcCrcBitwise128(const model_t *model, uint128_t crc, const QByteArray bytes);
  void      genCrcTableBytewise128(model_t *model);
  uint128_t calcCrcBytewise128(model_t *model, uint128_t crc, void const *dat, size_t len);
  void      generateTestFile(FILE *testfile, char *name, model_t *model);
  QString   generateModelSummary();
  void      calculateMyRange(const quint64 start,
                             const quint64 end,
                             const int     id,
                             const int     total,
                             quint64 &     myStart,
                             quint64 &     myEnd);
  quint64 calcHomogeneousCRC(const QByteArray& bytes,
                             const quint64     poly,
                             const int         width,
                             const bool        refin,
                             const bool        refout);
  void                   generateCrcTable128();
  void                   generateCrcTable64();
  quint64                crcTableDriven64(const QByteArray& data);
  uint128_t              crcTableDriven128(const QByteArray& data);
  quint64                reflect64(quint64 data, const int width);
  quint64                calculateTnI64(qint64 len);
  void                   calculateTnMatrix64(qint64 len);
  void                   fillMatrixCol(QVector<quint64>& mat, int rows, int cols, int col, quint64 val);
  void                   xorRows(QVector<quint64>& mat, int rows, int cols, int from, int to);
  quint64                array2Hex(QVector<quint64>& array, int length);
  void                   forwardElimination(QVector<quint64>& mat, int rows, int cols);
  void                   swapRows(QVector<quint64>& mat, int rows, int cols, int i, int j);
  void                   backSubstitution(QVector<quint64>& mat, int rows, int cols);
  void                   gaussianElimination(QVector<quint64>& mat, int rows, int cols);
  quint64                crc64(const CrcInputParams& param, const QByteArray& data) const;
  quint64                crc64(const model_t& model, const QByteArray& data) const;
  QList<CrcSearchResult> crc64ForceSearch(const quint64            poly_start,
                                          const quint64            poly_end,
                                          const int                width,
                                          const QList<QByteArray>& data_list,
                                          QList<CrcSearchResult> & results) const;
  void                   updateResultFromAlgorithm(const CrcInputParams& param, CrcSearchResult& result) const;
  void                   updateResultFromModel(const model_t& model, CrcSearchResult& result) const;
  bool                   findPolyInResult(const quint64 poly, const QList<CrcSearchResult>& results);
  DataCategory           getDataCategory(const QList<QByteArray>& data_list) const;
  bool                   hasSameSizeData(const QList<QByteArray>& data_list) const;
  QList<CrcSearchResult> handleOneEntryData(const CrcSearchParam& search_param);
  QList<CrcSearchResult> handleTwoEntriesDiffSizeData(const CrcSearchParam& search_param);
  QList<CrcSearchResult> handleTwoEntriesSameSizeData(const CrcSearchParam& search_param);
  QList<CrcSearchResult> handleThreeMoreEntriesDiffSizeData(const CrcSearchParam& search_param);
  QList<CrcSearchResult> handleThreeMoreEntriesTwoSameSizeData(const CrcSearchParam& search_param);

  const ReflectOptions   genReflectOptions() const;
  const XinXoutOptions   genXinXoutOptions(const int width) const;
  const QByteArray&      findShortestData(const QList<QByteArray> data_list);

  void                   sortDatalist(QList<QByteArray>& data_list);
  CrcDataValuePair       extractDataCrc(const QByteArray& full_data, const int crc_width) const;
  void                   dumpCrcSearchResult(const CrcSearchResult& result) const;
  void                   dumpDatalist(const QList<QByteArray>& data_list) const;
  void                   searchKnownAlgms(const quint64            poly_start,
                                          const quint64            poly_end,
                                          const int                crc_width,
                                          const QList<QByteArray>& sorted_data_list,
                                          QList<CrcSearchResult> & results);
  void updateModel(const int     width,
                   const quint64 poly,
                   const bool    ref,
                   const bool    rev,
                   const quint64 init,
                   const quint64 xout,
                   model_t &     model) const;
  void              updateSearchResults(const CrcSearchResult & result,
                                        QList<CrcSearchResult>& known_results) const;
  QList<QByteArray> removeFirstTwoSameSizeData(QList<QByteArray>& sorted_data_list) const;
  QByteArray        removeFirstDiffSizeData(QList<QByteArray>& sorted_data_list) const;
}; // class CrcSolver
