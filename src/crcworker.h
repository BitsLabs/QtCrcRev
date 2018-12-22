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
  explicit CRCWorker(QObject *parent = 0);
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
