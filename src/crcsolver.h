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

#include <boost/multiprecision/cpp_int.hpp>
#include "model.h"
#include "crc.h"
#include "common_defs.h"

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
    bool operator==(const CrcParams& c2) const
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


class CrcSolver : public QObject
{
    Q_OBJECT
public:
    CrcSolver();
    ~CrcSolver();
    using uint128_t = boost::multiprecision::uint128_t;
    uint128_t          calcCRC(const QByteArray& inData, std::size_t& processed);
    uint128_t          calcCRC(const QString& filename, const CrcDataType type, std::size_t flag,
                               std::size_t& processed);
    uint128_t          calculateCheck();
    quint64*           getLookupTable() const;
    quint64*           getReflectedLookupTable() const;
    QString            getLookupTableStr() const;
    QString            getSlicingBy8LookupTableStr() const;
    bool               exportLookupTableToFile(const QString& filename);
    bool               generateSourceCodeToFile(const QString& dirname, const QString& name);
    void               setupCrcModel(const CrcParams& param);

    bool               getId() const;
    void               setId(int id);

    CrcSolverState     state() const;
    void               setState(const CrcSolverState& state);

    CrcSolverType      getType() const;
    void               setType(const CrcSolverType& type);
    QString            getModelName() const;
    void               setModelName(const QString& modelName);

    model_t            getModel() const;
    void               setModel(const model_t& model);

    int                getMyId() const;
    void               setMyId(int myId);

    QVector<uint128_t> getTableByte128() const;
    void               setTableByte128(const QVector<uint128_t>& tableByte128);

    QVector<uint128_t> getTableWord128() const;
    void               setTableWord128(const QVector<uint128_t>& tableWord128);

    QVector<uint128_t> getTable128() const;
    void               setTable128(const QVector<uint128_t>& table128);

    int                getTblIdxWidth() const;
    void               setTblIdxWidth(int tblIdxWidth);

    int                getSliceBy() const;
    void               setSliceBy(int sliceBy);

    int                getCrcShift() const;
    void               setCrcShift(int crcShift);
private:
    QString            modelName_;
    model_t            model_;
    int                myId_;
    CrcSolverType      type_;
    CrcSolverState     state_;
    QVector<uint128_t> tableByte128_;
    QVector<uint128_t> tableWord128_;
    QVector<uint128_t> table128_;
    quint64            table64_[256];
    int                tblIdxWidth_;
    int                sliceBy_;
    int                crcShift_;
signals:
    void dumpQByteArrayDoneSig(const QString& text);
    void ccCalculateDoneSig(const uint128_t& result, std::size_t totalsize, std::size_t processed, bool reason);
    void crcCodeGenerationDoneSig();
    void openFileReadFailedSig(const QString& filename, const QString& error, const QString& extra);
    void openFileWriteFailedSig(const QString& filename, const QString& error, const QString& extra);
    void progressBarUpdatedSig(int progress);
    void testsignale();
    void crcDataUpdateSig(const QByteArray& data);
    void updateProcessedBytesSig(qint64 processed, qint64 totalbytes);
    void cfSearchCompletedSig(int tag);
    void cfSearchParamsDoneSig(int tag);
    void cfSearchPolyNewPolySig(CrcParams params);
    void cfSearchParamsNewParamSig(CrcParams param);
    void updateStatusBarMsgSig(QString msg, int timeout);
    void updateWipGuiInfoSig(const QString&       op,
                             const QString&       extra,
                             const float          percentage,
                             const QString&       elapsed,
                             const QString&       remain,
                             const QString&       total,
                             const CrcSolverState runningstate);
public slots:
    void on_startCrcCalculation(const QString&    filename,
                                const CrcDataType type,
                                const QByteArray& bytes,
                                const std::size_t flag);
    void on_startCrcPolySearch(const QByteArray& data1,
                               const QByteArray& data2,
                               const int         width,
                               const quint64     polystart,
                               const quint64     polyend,
                               const bool        refin,
                               const bool        refout,
                               const int         tag);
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
    void      on_pauseCrcSearch(bool paused);
private:
    quint8*   removeBOM(quint8* data, qint32& size);
    uint128_t calcCRC4AsciiFile(const QString& filename, const std::size_t flag, std::size_t& processed);
    uint128_t calcCRC4AsciiFile128(const QString& filename, const std::size_t flag, std::size_t& processed);
    quint64   calcCRC4AsciiFile64(const QString& filename, const std::size_t flag, std::size_t& processed);

    uint128_t calcCRC4HexFile(const QString& filename, std::size_t& processed);
    uint128_t calcCRC4HexFile128(const QString& filename, std::size_t& processed);
    quint64   calcCRC4HexFile64(const QString& filename, std::size_t& processed);

    uint128_t calcCRC4BinaryFile(const QString& filename, const CrcDataType datatype, std::size_t& processedBytes);
    uint128_t calcCRC4BinaryFile128(const QString& filename, const CrcDataType datatype, std::size_t& processedBytes);
    quint64   calcCRC4BinaryFile64(const QString& filename, const CrcDataType datatype, std::size_t& processed);

    QString   lookupTableStr(const quint64* table, const qint32 length, const quint8 crcwidth) const;
    void      process_model128(model_t* model);
    uint128_t crc_bitwise128(model_t* model, uint128_t crc, void const* dat, size_t len);
    void      crc_table_bytewise128(model_t* model);
    uint128_t crc_bytewise128(model_t* model, uint128_t crc, void const* dat, size_t len);
    void      generateTestFile(FILE* tfile, char* name);
    QString   generateModelSummary();
    void      calculateMyRange(const quint64 start,
                               const quint64 end,
                               const int     id,
                               const int     total,
                               quint64&      myStart,
                               quint64&      myEnd);
    quint64 calcHomogeneousCRC(const char*   data,
                               const int     len,
                               const quint64 poly,
                               const int     width,
                               const bool    refin,
                               const bool    refout);
    void      generateCrcTable128();
    void      generateCrcTable64();
    quint64   crcTableDriven64(const QByteArray& data);
    uint128_t crcTableDriven128(const QByteArray& data);
    quint64   reflect64(quint64 data, const int width);
}; // class CrcSolver
