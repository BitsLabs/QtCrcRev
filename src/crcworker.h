/*
 * =============================================================================
 * NOTICE: THIS SOFTWARE IS CONFIDENTIAL AND PROPRIETARY PROPERTY OF
 * Larixsoft, INC.
 * (c) Copyright 2019 Larixsoft, Inc. All rights reserved.
 *
 * name: crcworker.h
 * date: 2019-10-11
 * =============================================================================
 */

#ifndef CRCWORKER_H
#define CRCWORKER_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QThread>
#include "crcsolver.h"

class CRCWorker : public QObject
{
  Q_OBJECT
public:
  explicit CRCWorker(QObject *parent = nullptr);
  QString    hexDump(const QByteArray &bytes);
  QByteArray formatInputData(const QString &data, const DataType type);

signals:
  void dumpQByteArrayDone(const QString &result);
  void formatInputDataDone(const QByteArray &result);

public slots:
  void on_startHexDumpQByteArray(const QByteArray &bytes);
  void on_startFormatInputData(const QString &data, const DataType type);
};


#endif
