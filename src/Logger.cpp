#include "Logger.h"
#include <chrono>
#include <iomanip>
#include <ctime>

namespace GameSimulator {

Logger& Logger::getInstance() {
    static Logger instance;
    return instance;
}

Logger::~Logger() {
    if (m_fileStream.is_open()) {
        m_fileStream.close();
    }
}

void Logger::init(const std::string& logFilePath, LogLevel minLevel) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_minLevel = minLevel;
    if (!logFilePath.empty()) {
        m_fileStream.open(logFilePath, std::ios::out | std::ios::app);
    }
    m_initialized = true;
}

void Logger::setMinLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_minLevel = level;
}

std::string Logger::levelToString(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG_LEVEL:   return "DEBUG";
        case LogLevel::INFO_LEVEL:    return "INFO";
        case LogLevel::WARNING_LEVEL: return "WARNING";
        case LogLevel::ERROR_LEVEL:   return "ERROR";
    }
    return "UNKNOWN";
}

std::string Logger::levelToColorCode(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG_LEVEL:   return "\033[36m"; // Cyan
        case LogLevel::INFO_LEVEL:    return "\033[32m"; // Green
        case LogLevel::WARNING_LEVEL: return "\033[33m"; // Yellow
        case LogLevel::ERROR_LEVEL:   return "\033[31m"; // Red
    }
    return "\033[0m";
}

std::string Logger::getTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    
    std::tm time_info;
#ifdef _WIN32
    // Windows safe version of localtime
    localtime_s(&time_info, &time_t_now);
#else
    // POSIX safe version of localtime
    localtime_r(&time_t_now, &time_info);
#endif

    char buffer[24];
    std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &time_info);
    return std::string(buffer);
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (level < m_minLevel) {
        return;
    }

    std::string timestamp = getTimestamp();
    std::string levelStr = levelToString(level);
    std::string colorCode = levelToColorCode(level);

    // Format console output with ANSI color codes
    std::cout << "[" << timestamp << "] " 
              << colorCode << std::left << std::setw(7) << levelStr << "\033[0m " 
              << message << std::endl;

    // Format file output without ANSI color codes
    if (m_fileStream.is_open()) {
        m_fileStream << "[" << timestamp << "] " 
                     << std::left << std::setw(7) << levelStr << " " 
                     << message << std::endl;
    }
}

void Logger::debug(const std::string& message) { log(LogLevel::DEBUG_LEVEL, message); }
void Logger::info(const std::string& message)  { log(LogLevel::INFO_LEVEL, message); }
void Logger::warn(const std::string& message)  { log(LogLevel::WARNING_LEVEL, message); }
void Logger::error(const std::string& message) { log(LogLevel::ERROR_LEVEL, message); }

} // namespace GameSimulator
