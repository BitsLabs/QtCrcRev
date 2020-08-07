#include "logger.h"
#include <QString>
#include <QStandardPaths>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <QCoreApplication>
#include <QDir>
#include <QDateTime>


#ifdef NDEBUG
bool           Logger::m_enabled = false;
#else
bool           Logger::m_enabled = true;
#endif
Logger*        Logger::m_instance;
std::once_flag Logger::m_initFlag;
Logger*
Logger::getInstance()
{
    if (m_enabled)
    {
        std::call_once(m_initFlag,
                       [] ()
        {
            m_instance = new Logger();
        });
    }
    else
    {
        m_instance = nullptr;
    }

    return m_instance;
}


Logger::Logger()
{
#ifdef NDEBUG
    // get the AppData directory
    QString logFileDirStr = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir    logDir(logFileDirStr);

    if (!logDir.exists())
    {
        if (!logDir.mkpath(logFileDirStr))
        {
            m_fileLogger = nullptr;
            return;
        }
    }

    QString logTimeStamp    = QDateTime::currentDateTime().toString("yyyyMMddhhmmss");
    QString logFileName     = QCoreApplication::applicationName() + QString("_") + logTimeStamp + QString(".log");
    QString fullLogFileName = QDir::cleanPath(logFileDirStr + QString(QDir::separator()) + logFileName);
    m_fileLogger = spdlog::rotating_logger_mt("logger", fullLogFileName.toStdString().c_str(), 1024 * 1024 * 5, 10);
#else
    m_fileLogger = spdlog::stderr_color_mt("logger");
#endif
    m_fileLogger->set_level(DEBUG_LEVEL);
    m_fileLogger->flush_on(DEBUG_LEVEL);
    m_fileLogger->set_pattern("[%H:%M:%S:%f][%L]%v");
}
