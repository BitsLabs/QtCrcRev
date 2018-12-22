#include "crcworker.h"
#include <QRegularExpression>
#include "logger.h"
#include "crc_utils.h"

CRCWorker::CRCWorker(QObject *parent)
  : QObject(parent)
{
}


QString
CRCWorker::hexDump(const QByteArray &bytes)
{
  int32_t i = 0, j = 0;
  QString outstr;
  QString leftstrs;
  QString rightstrs;

  LOG_TRACE("Entering %s, bytes size = %d", __FUNCTION__, bytes.size());

  while (i < bytes.size())
  {
    if (i % 16 == 0)
    {
      leftstrs.clear();
      rightstrs.clear();

      QString counter = QString("%1").arg(i, 8, 16, QChar('0'));

      leftstrs.append(counter);
      leftstrs.append(':');
      leftstrs = leftstrs + QString(2, ' ');
    }

    if (isprint(bytes.data()[i]))
    {
      rightstrs.append(bytes.data()[i]);
    }
    else
    {
      rightstrs.append('.');
    }

    leftstrs.append(bytes.mid(i, 1).toHex().toUpper());
    leftstrs.append(' ');

    i++;
    j++;

    if (  (j == 16)
       || (i == bytes.size()))
    {
      outstr.append(leftstrs);

      if (j < 16)
      {
        QString padding = QString((16 - j) * 3, ' ');
        outstr = outstr + padding;
      }

      outstr = outstr + QString(4, ' ');
      outstr.append(rightstrs);
      outstr.append('\n');
      j = 0;
    }
  }

  // qDebug("%s() done with %s", __func__,outstr.toStdString().c_str());
  LOG_TRACE("Existing %s", __FUNCTION__);
  return outstr;
} /* CRCWorker::dumpQByteArray */


void
CRCWorker::on_startHexDumpQByteArray(const QByteArray &bytes)
{
  LOG_TRACE("start hexdump array for %d bytes", bytes.size());
  int lines   = (bytes.size() + 15) / 16;
  int memsize = lines * (2              // first two spaces
                         + 8            // 0xdddddd for address
                         + 1            // one space
                         + 3 * 16       // 16 3-digits hex number per line
                         + 2            // two spaces
                         + 16           // 16 printable chars
                         + 1            // newline
                         );
  char *buffer = static_cast<char *>(::operator new(memsize, std::nothrow));

  if (buffer == nullptr)
  {
    return;
  }

  utils::hexdump(static_cast<void *>(const_cast<char *>(bytes.data())), bytes.size(), 16, buffer);
  QString ret(buffer);
  emit    dumpQByteArrayDone(ret);
  delete buffer;
  LOG_TRACE("dump QByteArray Done");
}


QByteArray
CRCWorker::formatInputData(const QString &data, const DataType type)
{
  QString    resStr = data;
  QByteArray resArr;

  if (type == DataType::kDATATYPE_HEXSTRING)
  {
    QRegularExpression re("0x|0X|\\s");
    resStr = resStr.replace(re, "");
    resArr = QByteArray::fromHex(data.toStdString().c_str());
  }
  else if (type == DataType::kDATATYPE_ASCIISTRING)
  {
    resArr = QByteArray::fromStdString(data.toStdString());
  }

  return resArr;
}


void
CRCWorker::on_startFormatInputData(const QString &data, const DataType type)
{
  QByteArray ret = formatInputData(data, type);
  emit       formatInputDataDone(ret);
}
