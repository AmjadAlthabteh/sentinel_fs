#pragma once

#include <string>
#include <iostream>
#include <sstream>
#include <mutex>

namespace sentinel {

// ansi color codes for pretty terminal output
namespace color {
    constexpr const char* RESET   = "\033[0m";
    constexpr const char* RED     = "\033[31m";
    constexpr const char* GREEN   = "\033[32m";
    constexpr const char* YELLOW  = "\033[33m";
    constexpr const char* BLUE    = "\033[34m";
    constexpr const char* MAGENTA = "\033[35m";
    constexpr const char* CYAN    = "\033[36m";
    constexpr const char* GRAY    = "\033[90m";
    constexpr const char* BOLD    = "\033[1m";
}

// log levels for different types of messages
enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error,
    Success
};

// singleton logger class with thread-safe operations
class Logger {
public:
    // get the global logger instance
    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    // delete copy/move constructors (singleton pattern)
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;

    // set whether to use colored output
    void setColorEnabled(bool enabled) { m_colorEnabled = enabled; }

    // set minimum log level to display
    void setLogLevel(LogLevel level) { m_minLevel = level; }

    // logging methods
    void debug(const std::string& message);
    void info(const std::string& message);
    void warning(const std::string& message);
    void error(const std::string& message);
    void success(const std::string& message);

    // log with custom color
    void log(LogLevel level, const std::string& message);

    // progress indicator (e.g., "Processing... 50%")
    void progress(const std::string& task, size_t current, size_t total);

    // print a horizontal separator
    void separator();

    // print a header with surrounding decoration
    void header(const std::string& text);

private:
    Logger() : m_colorEnabled(true), m_minLevel(LogLevel::Info) {}
    ~Logger() = default;

    bool m_colorEnabled;
    LogLevel m_minLevel;
    std::mutex m_mutex;  // thread safety

    // get color code for a log level
    const char* getLevelColor(LogLevel level) const;

    // get prefix string for a log level
    std::string getLevelPrefix(LogLevel level) const;

    // check if we should print this log level
    bool shouldLog(LogLevel level) const;
};

// convenience macros for easy logging
#define LOG_DEBUG(msg) sentinel::Logger::getInstance().debug(msg)
#define LOG_INFO(msg) sentinel::Logger::getInstance().info(msg)
#define LOG_WARN(msg) sentinel::Logger::getInstance().warning(msg)
#define LOG_ERROR(msg) sentinel::Logger::getInstance().error(msg)
#define LOG_SUCCESS(msg) sentinel::Logger::getInstance().success(msg)

} // namespace sentinel
