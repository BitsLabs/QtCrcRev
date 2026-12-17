// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <QString>
#include <QtCore/qglobal.h>
#include <QThread>
#include <QByteArray>
#include <QVector>
#include <QMutex>
#include <QBitArray>
#include <QSet>
#include <QWaitCondition>
#include <memory>
#include <atomic>
#include <optional>
#include <boost/multiprecision/cpp_int.hpp>
#include "model.h"
#include "crc.h"
#include "common_defs.h"
#include "crc_reveng.h"

// How the CRC value is stored in the last bytes of each data set
enum class CrcByteOrder
{
  BigEndian    = 0,   // most significant byte first
  LittleEndian = 1,   // least significant byte first
  Both         = 2    // search both interpretations
};


// Factoring results shared by all search threads of one search: solver 0
// computes them once, the other solvers wait for them.
struct CrcSearchShared
{
  QMutex                mutex;
  QWaitCondition        ready;
  bool                  done = false;      // candidates are valid
  bool                  aborted = false;   // stopped before completion
  crcreveng::Candidates candidates[2];     // [0] big-endian, [1] little-endian CRC
};


struct CrcSearchParam
{
  QList<QByteArray>                data;
  int                              width = 0;
  quint64                          polystart = 0;
  quint64                          polyend = 0;
  CrcByteOrder                     byteOrder = CrcByteOrder::BigEndian;
  std::shared_ptr<CrcSearchShared> shared;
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

  bool operator==(const CrcInputParams& c2) const
  {
    if (this == &c2)
    {
      return true;
    }

    return (this->width == c2.width) &&
           (this->refin == c2.refin) &&
           (this->refout == c2.refout) &&
           (this->poly == c2.poly) &&
           (this->poly_h == c2.poly_h) &&
           (this->init == c2.init) &&
           (this->init_h == c2.init_h) &&
           (this->xorout == c2.xorout) &&
           (this->xorout_h == c2.xorout_h);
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

class CrcSolver final : public QObject
{
  Q_OBJECT

public:
  CrcSolver() = default;
  ~CrcSolver() = default;
  using uint128_t = boost::multiprecision::uint128_t;
  uint128_t calcCrc128(const QByteArray& inData, std::size_t& processed_bytes);
  uint128_t             calculateCheck();
  bool                  generateSourceCodeToFile(const QString& dir_name, const QString& name);
  void                  setupCrcModel(const CrcInputParams& input_param);
  void                  setId(int id);
  CrcSolverState        state() const;
  void                  setState(const CrcSolverState& state);
  void                  setInputFilename(const QString inputFilename);
  void                  setInputDatatype(const CrcDataType& inputData);
  void                  setInputData(const QByteArray& inputData);
  void                  setInputFlag(const std::size_t& inputFlag);
  void                  setTag(quint64 newTag);

  void                  setCrcSearchParam(const CrcSearchParam& newCrcSearchParam);

private:
  QString          modelName_;
  model_t          model_{};
  int              myId_;
  std::atomic<CrcSolverState> state_ = CrcSolverState::kSTATE_READY;
  QString          inputFilename_;
  CrcDataType      inputDatatype_;
  QByteArray       inputData_;
  std::size_t      inputFlag_;
  CrcSearchParam   crcSearchParam_;
  quint64          tag_;

signals:
  void ccCalculateDoneSig(const uint128_t& result, std::size_t totalsize, std::size_t processed_bytes, bool reason);
  void crcCalThreadFinishedSig();
  void openFileReadFailedSig(const QString& file_name, const QString& error, const QString& extra);
  void openFileWriteFailedSig(const QString& file_name, const QString& error, const QString& extra);
  void updateProcessedBytesSig(qint64 processed_bytes, qint64 totalbytes);
  void cfSearchPolyCompletedSig();
  void cfSearchPolyNewPolySig(CrcInputParams params, bool littleEndianCrc);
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
  void on_pauseCrcSearch(bool paused);

private:
  std::optional<uint128_t> calculateFile(const QString& path, CrcDataType type, std::size_t& processed);
  void      crc_table_bytewise128(model_t *model, uint128_t* byte_table);
  uint128_t crc_bytewise128(model_t *   model,
                            uint128_t   crc,
                            void const *dat,
                            size_t      len,
                            uint128_t*  byte_table);
  void    generateTestFile(FILE *testfile, char *name, model_t *model);
  QString generateModelSummary();
  void    calculateMyRange(const quint64 start,
                           const quint64 end,
                           const int     id,
                           const int     total,
                           quint64 &     myStart,
                           quint64 &     myEnd);
}; // class CrcSolver
