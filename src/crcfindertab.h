#pragma once

#include <QtGlobal>
#include <vector>
#include "wipdialog.h"
#include "common_defs.h"
#include "crcsolver.h"
#include "error_code.h"
#include "logger.h"

class CrcFinderTab
{
public:
    explicit CrcFinderTab();
    ~CrcFinderTab();
    quint8            widthVal() const;
    void              setWidthVal(const quint8& widthVal);

    quint64           polyStartVal() const;
    void              setPolyStartVal(const quint64& polyStartVal);

    quint64           polyEndVal() const;
    void              setPolyEndVal(const quint64& polyEndVal);

    quint64           initVal() const;
    void              setInitVal(const quint64& initVal);

    quint64           xorVal() const;
    void              setXorVal(const quint64& xorVal);

    QByteArray        data1Val() const;
    void              setData1Val(const QByteArray& data1Val);

    QByteArray        data2Val() const;
    void              setData2Val(const QByteArray& data2Val);

    QByteArray        data3Val() const;
    void              setData3Val(const QByteArray& data3Val);

    bool              searchPolyOnly() const;
    void              setSearchPolyOnly(bool searchPolyOnly);
    ErrorCode         validateWidthStr(const QString& widthstr);
    ErrorCode         validateStartPolyStr(const QString& str, const int width);
    ErrorCode         validateEndPolyStr(const QString& str, const int width);
    ErrorCode         validateInitStr(const QString& str, const int width);
    ErrorCode         validateXorOutStr(const QString& str, const int width);
    quint64           crcMsb() const;
    void              setCrcMsb(const quint64& crcMsb);

    quint64           crcMask() const;
    void              setCrcMask(const quint64& crcMask);

    bool              reflectOut() const;
    void              setReflectOut(bool reflectOut);

    bool              reflectIn() const;
    void              setReflectIn(bool reflectIn);

    QByteArray        data3Bytes() const;
    void              setData3Bytes(const QByteArray& data3Bytes);

    QByteArray        data2Bytes() const;
    void              setData2Bytes(const QByteArray& data2Bytes);

    QByteArray        data1Bytes() const;
    void              setData1Bytes(const QByteArray& data1Bytes);

    QList<CrcSolver*> solvers() const;
    QList<CrcSolver*>&solvers_mutable();
    void              setSolvers(const QList<CrcSolver*>& cfSolvers);
    QList<QThread*>   threads() const;
    QList<QThread*>&  threads_mutable();
    void              setThreads(const QList<QThread*>& threads);
    WipDialog*        wipDialog();
    quint32           threadsStatus() const;
    quint32&          threadStatus_mutable();
    void              setThreadsStatus(const quint32& threadsStatus);
private:
    DISALLOW_COPY_AND_ASSIGN(CrcFinderTab);
    std::vector<CrcParams> results_;
    quint8            widthVal_;
    quint64           polyStartVal_;
    quint64           polyEndVal_;
    quint64           initVal_;
    quint64           xorVal_;
    QByteArray        data1Bytes_;
    QByteArray        data2Bytes_;
    QByteArray        data3Bytes_;
    bool              reflectIn_;
    bool              reflectOut_;
    bool              searchPolyOnly_;
    quint64           crcMask_;
    quint64           crcMsb_;
    QList<CrcSolver*> solvers_;
    QList<QThread*>   threads_;
    quint32           threadsStatus_;
    WipDialog*        wipDialog_;
}; // class CrcFinderTab
