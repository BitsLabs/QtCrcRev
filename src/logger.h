#pragma once


#include <mutex>
#include <spdlog/spdlog.h>
#include "spdlog/sinks/stdout_color_sinks.h"

///
/// \brief The Logger class
///

class Logger
{
private:
    static Logger*        m_instance;
    static std::once_flag m_initFlag;
    static bool m_enabled;
    std::shared_ptr<spdlog::logger> m_fileLogger;
public:
    static Logger*getInstance();

    static void enableLogger(const bool enable)
    {
        m_enabled = enable;
    }


    static bool isEnabled()
    {
        return m_enabled;
    }
public:
    Logger();

    void set_level(spdlog::level::level_enum level)
    {
        if (m_fileLogger)
        {
            m_fileLogger->set_level(level);
        }
    }


    template<typename... Args>
    void trace(const char* message, const Args& ... args)
    {
        if (m_fileLogger)
        {
            m_fileLogger->trace(message, args...);
        }
    }


    template<typename... Args>
    void debug(const char* message, const Args& ... args)
    {
        if (m_fileLogger)
        {
            m_fileLogger->debug(message, args...);
        }
    }


    template<typename... Args>
    void info(const char* message, const Args& ... args)
    {
        if (m_fileLogger)
        {
            m_fileLogger->info(message, args...);
        }
    }


    template<typename... Args>
    void warn(const char* message, const Args& ... args)
    {
        if (m_fileLogger)
        {
            m_fileLogger->warn(message, args...);
        }
    }


    template<typename... Args>
    void error(const char* message, const Args& ... args)
    {
        if (m_fileLogger)
        {
            m_fileLogger->error(message, args...);
        }
    }
}; // class Logger


// macro
template<typename... Args>
void
Info(const char* message, const Args& ... args)
{
    if (Logger::getInstance())
    {
        Logger::getInstance()->info(message, args...);
    }
}


#define LOG_SETUP(func, fmt, ...)                                                               \
    do {                                                                                        \
        char buf__[4096];                                                                       \
        snprintf(buf__, sizeof(buf__), "[%s:%d] " fmt, __FILENAME__, __LINE__, ## __VA_ARGS__); \
        func(buf__);                                                                            \
    } while (0)


#define LOG_TRACE(fmt, ...)                                \
    do {                                                   \
        Logger* logger = Logger::getInstance();            \
        if (logger)                                        \
        {                                                  \
            LOG_SETUP(logger->trace, fmt, ## __VA_ARGS__); \
        }                                                  \
    } while (0)

#define LOG_DEBUG(fmt, ...)                                \
    do {                                                   \
        Logger* logger = Logger::getInstance();            \
        if (logger)                                        \
        {                                                  \
            LOG_SETUP(logger->debug, fmt, ## __VA_ARGS__); \
        }                                                  \
    } while (0)

#define LOG_INFO(fmt, ...)                                \
    do {                                                  \
        Logger* logger = Logger::getInstance();           \
        if (logger)                                       \
        {                                                 \
            LOG_SETUP(logger->info, fmt, ## __VA_ARGS__); \
        }                                                 \
    } while (0)


#define LOG_WARN(fmt, ...)                                \
    do {                                                  \
        Logger* logger = Logger::getInstance();           \
        if (logger)                                       \
        {                                                 \
            LOG_SETUP(logger->warn, fmt, ## __VA_ARGS__); \
        }                                                 \
    } while (0)

#define LOG_ERROR(fmt, ...)                                \
    do {                                                   \
        Logger* logger = Logger::getInstance();            \
        if (logger)                                        \
        {                                                  \
            LOG_SETUP(logger->error, fmt, ## __VA_ARGS__); \
        }                                                  \
    } while (0)

#define LOG_ENTER()                                   \
    do{                                               \
        LOG_INFO("Entering %s", __PRETTY_FUNCTION__); \
    }while(0)                                         \

#define LOG_LEAVE()                                  \
    do{                                              \
        LOG_INFO("LEAVING %s", __PRETTY_FUNCTION__); \
    }while(0)                                        \

