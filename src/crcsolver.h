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

#ifndef CRCSOLVER_H
#define CRCSOLVER_H

#include <QString>
#include <QtCore/qglobal.h>
#include <QThread>
#include <QByteArray>
#include <QVector>
#include <QMutex>

#include <boost/multiprecision/cpp_int.hpp>
#include "model.h"
#include "crc.h"

struct Poly
{
  quint64 hi;
  quint64 lo;
};
struct CrcParams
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
  QString checkstr;
  bool operator==(const CrcParams &c2) const
  {
    return (this->width == c2.width)
           && (this->refin == c2.refin)
           && (this->refout == c2.refout)
           && (this->poly == c2.poly)
           && (this->poly_h == c2.poly_h)
           && (this->init == c2.init)
           && (this->init_h == c2.init_h)
           && (this->xorout == c2.xorout)
           && (this->xorout_h == c2.xorout_h);
  }
};
Q_DECLARE_METATYPE(CrcParams);

enum class DataType
{
  kDATATYPE_HEX_ENCODED,
  kDATATYPE_REGULAR_ENCODED,
  kDATATYPE_UNKNOWN
};
Q_DECLARE_METATYPE(DataType);

enum class PolyRep
{
  kPOLYREP_NORMAL,
  kPOLYREP_REVERSED,
  kPOLYREP_RECIPROCAL,
  kPOLYREP_KOOPMAN
};

enum class SolverState
{
  kSOLVER_STATE_NULL,
  kSOLVER_STATE_READY,
  kSOLVER_STATE_PAUSED,
  kSOLVER_STATE_WORKING
};
Q_DECLARE_METATYPE(SolverState);

enum class CrcMethod
{
  BitByBit,
  BitBitFast,
  TableDriven
};


class CrcSolver : public QObject
{
  Q_OBJECT
public:
  CrcSolver();
  ~CrcSolver();
  boost::multiprecision::uint128_t calculator(const QByteArray &inData, std::size_t &processed);
  boost::multiprecision::uint128_t calculator(const QString &filename, const DataType type, std::size_t &bytes);
  boost::multiprecision::uint128_t calculateCheck();
  quint64                          *getLookupTable() const;
  quint64                          *getReflectedLookupTable() const;
  QString                          getLookupTableStr() const;
  QString                          getSlicingBy8LookupTableStr() const;
  bool                             exportLookupTableToFile(const QString &filename);
  bool                             generateSourceCodeToFile(const QString &dirname, const QString &name);
  void                             setupCrcModel(const CrcParams &param);

  bool                             getId() const;
  void                             setId(int id);

  SolverState                      getState() const;
  void                             setState(const SolverState &state);

private:
  QString     m_modelName;
  model_t     m_model;
  int         m_myId;
  SolverState m_state;
  QVector<boost::multiprecision::uint128_t> m_table_byte128;
  QVector<boost::multiprecision::uint128_t> m_table_word128;
  QVector<boost::multiprecision::uint128_t> m_table128;
  quint64 m_table64[256];
  int     m_tblIdxWidth;
  int     m_sliceBy;
  int     m_crcShift;
  // boost::multiprecision::uint128_t m_table_word128[][256];
signals:
  void dumpQByteArrayDone(const QString &text);
  void crcCalculationDone(const boost::multiprecision::uint128_t &result, std::size_t processed, bool reason);
  void crcCodeGenerationDone();
  void openFileReadFailed(const QString &filename, const QString &error, const QString &extra);
  void openFileWriteFailed(const QString &filename, const QString &error, const QString &extra);
  void progressBarUpdated(int progress);
  void testsignale();
  void crcDataUpdate(const QByteArray &data);
  void updateProcessedBytes(quint64 processed, quint64 totalbytes);
  void memoryAllocationFailed(std::size_t requestsize);
  void crcFinderSearchCompleted(int tag);
  void crcFinderSearchParamsDone(int tag);
  void crcFinderSearchPolyNewPoly(CrcParams params);
  void crcFinderSearchParamsNewParam(CrcParams param);
  void updateStatusBarMessage(QString msg, int timeout);
  void updateWipGuiInfo(const QString     &op,
                        const QString     &extra,
                        const double      percentage,
                        const QString     &elapsed,
                        const QString     &remain,
                        const QString     &total,
                        const SolverState runningstate);

public slots:
  void on_startCrcCalculation(const QString     &filename,
                              const DataType    type,
                              const QByteArray  &bytes,
                              const std::size_t flag);
  void on_startCrcPolySearch(const QByteArray &data1,
                             const QByteArray &data2,
                             const int        width,
                             const quint64    polystart,
                             const quint64    polyend,
                             const bool       refin,
                             const bool       refout,
                             const int        tag);
  void on_startCrcParamsSearch(const QByteArray &data1,
                               const QByteArray &data2,
                               const QByteArray &data3,
                               const int        width,
                               const quint64    polystart,
                               const quint64    polyend,
                               const quint64    init,
                               const quint64    xorout,
                               const bool       refin,
                               const bool       refout,
                               const int        tag);
  void on_pauseCrcSearch(bool paused);

private:
  const quint8                     *removeBOM(const quint8 *data, qint32 &size);
  boost::multiprecision::uint128_t processAsciiFile(const QString &filename, const std::size_t flag);
  boost::multiprecision::uint128_t processAsciiFile128(const QString &filename, const std::size_t flag);
  quint64                          processAsciiFile64(const QString &filename, const std::size_t flag);

  boost::multiprecision::uint128_t processHexFile(const QString &filename);
  boost::multiprecision::uint128_t processHexFile128(const QString &filename);
  quint64                          processHexFile64(const QString &filename);

  boost::multiprecision::uint128_t processRegularFile(const QString  &filename,
                                                      const DataType datatype,
                                                      std::size_t    &processed);
  boost::multiprecision::uint128_t processRegularFile128(const QString  &filename,
                                                         const DataType datatype,
                                                         std::size_t    &processed);
  quint64 processRegularFile64(const QString  &filename,
                               const DataType datatype,
                               std::size_t    &processed);

  QString                          lookupTableStr(const quint64 *table, const qint32 length,
                                                  const quint8 crcwidth) const;
  void                             generateUint128bitLookuptable();
  boost::multiprecision::uint128_t crc_bitwise128(model_t                          *model,
                                                  boost::multiprecision::uint128_t crc,
                                                  void const                       *dat,
                                                  size_t                           len);
  boost::multiprecision::uint128_t crc_zeros128(model_t *model, boost::multiprecision::uint128_t crc, size_t count);
  void                             crc_table_bytewise128(model_t *model);
  boost::multiprecision::uint128_t crc_bytewise128(model_t                          *model,
                                                   boost::multiprecision::uint128_t crc,
                                                   void const                       *dat,
                                                   size_t                           len);
  void                             crc_table_wordwise128(model_t *model);
  boost::multiprecision::uint128_t crc_wordwise128(model_t                          *model,
                                                   boost::multiprecision::uint128_t crc,
                                                   void const                       *data,
                                                   size_t                           len);
  void    generateTestFile(FILE *tfile, char *name);
  QString generateModelSummary();
  void    calculateMyRange(const quint64 start,
                           const quint64 end,
                           const int     id,
                           const int     total,
                           quint64       &mys,
                           quint64       &mye);
  quint64 homogeneousCrc(const char    *data,
                         const int     len,
                         const quint64 poly,
                         const int     width,
                         const bool    refin,
                         const bool    refout);
  void                             generateCrcTable128();
  void                             generateCrcTable64();
  quint64                          crcTableDriven64(const QByteArray &data);
  boost::multiprecision::uint128_t crcTableDriven128(const QByteArray &data);
  quint64                          reflect64(quint64 data, const int width);
};


#endif
