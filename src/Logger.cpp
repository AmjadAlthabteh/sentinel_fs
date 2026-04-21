#include "Logger.h"
#include <iomanip>
#include <chrono>

#ifdef _WIN32
#include <windows.h>
#endif

namespace sentinel {

// constructor that enables windows terminal colors if needed
static void enableWindowsColors() {
#ifdef _WIN32
    // enable virtual terminal processing on windows 10+
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD dwMode = 0;
    GetConsoleMode(hOut, &dwMode);
    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
#endif
}

// helper to get current timestamp string
static std::string getCurrentTime() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%H:%M:%S");
    return ss.str();
}

void Logger::debug(const std::string& message) {
    log(LogLevel::Debug, message);
}

void Logger::info(const std::string& message) {
    log(LogLevel::Info, message);
}

void Logger::warning(const std::string& message) {
    log(LogLevel::Warning, message);
}

void Logger::error(const std::string& message) {
    log(LogLevel::Error, message);
}

void Logger::success(const std::string& message) {
    log(LogLevel::Success, message);
}

void Logger::log(LogLevel level, const std::string& message) {
    if (!shouldLog(level)) return;

    static bool colorsEnabled = false;
    if (!colorsEnabled) {
        enableWindowsColors();
        colorsEnabled = true;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    std::stringstream ss;

    // add timestamp in gray
    if (m_colorEnabled) {
        ss << color::GRAY << "[" << getCurrentTime() << "]" << color::RESET << " ";
    } else {
        ss << "[" << getCurrentTime() << "] ";
    }

    // add colored level prefix
    if (m_colorEnabled) {
        ss << getLevelColor(level) << getLevelPrefix(level) << color::RESET << " ";
    } else {
        ss << getLevelPrefix(level) << " ";
    }

    // add the actual message
    ss << message;

    std::cout << ss.str() << std::endl;
}

void Logger::progress(const std::string& task, size_t current, size_t total) {
    if (!shouldLog(LogLevel::Info)) return;

    std::lock_guard<std::mutex> lock(m_mutex);

    double percentage = (total > 0) ? (static_cast<double>(current) / total * 100.0) : 0.0;

    // create a progress bar
    int barWidth = 30;
    int filled = static_cast<int>((percentage / 100.0) * barWidth);

    std::stringstream ss;

    if (m_colorEnabled) {
        ss << color::CYAN << task << color::RESET << " [";

        // filled portion in green
        ss << color::GREEN;
        for (int i = 0; i < filled; i++) ss << "=";
        ss << color::RESET;

        // unfilled portion
        for (int i = filled; i < barWidth; i++) ss << " ";

        ss << "] " << color::BOLD << std::fixed << std::setprecision(1)
           << percentage << "%" << color::RESET;
    } else {
        ss << task << " [";
        for (int i = 0; i < filled; i++) ss << "=";
        for (int i = filled; i < barWidth; i++) ss << " ";
        ss << "] " << std::fixed << std::setprecision(1) << percentage << "%";
    }

    // carriage return to overwrite line (creates animation effect)
    std::cout << "\r" << ss.str() << std::flush;

    // newline when complete
    if (current >= total) {
        std::cout << std::endl;
    }
}

void Logger::separator() {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_colorEnabled) {
        std::cout << color::GRAY << std::string(60, '-') << color::RESET << std::endl;
    } else {
        std::cout << std::string(60, '-') << std::endl;
    }
}

void Logger::header(const std::string& text) {
    std::lock_guard<std::mutex> lock(m_mutex);

    std::string border(text.length() + 4, '=');

    if (m_colorEnabled) {
        std::cout << color::BOLD << color::CYAN << border << std::endl;
        std::cout << "  " << text << "  " << std::endl;
        std::cout << border << color::RESET << std::endl;
    } else {
        std::cout << border << std::endl;
        std::cout << "  " << text << "  " << std::endl;
        std::cout << border << std::endl;
    }
}

const char* Logger::getLevelColor(LogLevel level) const {
    switch (level) {
        case LogLevel::Debug:   return color::GRAY;
        case LogLevel::Info:    return color::BLUE;
        case LogLevel::Warning: return color::YELLOW;
        case LogLevel::Error:   return color::RED;
        case LogLevel::Success: return color::GREEN;
        default:                return color::RESET;
    }
}

std::string Logger::getLevelPrefix(LogLevel level) const {
    switch (level) {
        case LogLevel::Debug:   return "[DEBUG]";
        case LogLevel::Info:    return "[INFO] ";
        case LogLevel::Warning: return "[WARN] ";
        case LogLevel::Error:   return "[ERROR]";
        case LogLevel::Success: return "[OK]   ";
        default:                return "[LOG]  ";
    }
}

bool Logger::shouldLog(LogLevel level) const {
    return static_cast<int>(level) >= static_cast<int>(m_minLevel);
}

} // namespace sentinel
