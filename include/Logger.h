#pragma once
#include <string>
#include <mutex>
#include <fstream>
#include <iostream>

namespace GameSimulator {

enum class LogLevel {
    DEBUG_LEVEL,
    INFO_LEVEL,
    WARNING_LEVEL,
    ERROR_LEVEL
};

class Logger {
public:
    static Logger& getInstance();

    // Delete copy construction and assignment for singleton
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void init(const std::string& logFilePath, LogLevel minLevel = LogLevel::INFO_LEVEL);
    void log(LogLevel level, const std::string& message);
    void setMinLevel(LogLevel level);

    void debug(const std::string& message);
    void info(const std::string& message);
    void warn(const std::string& message);
    void error(const std::string& message);

private:
    Logger() = default;
    ~Logger();

    std::string levelToString(LogLevel level) const;
    std::string levelToColorCode(LogLevel level) const;
    std::string getTimestamp() const;

    std::mutex m_mutex;
    std::ofstream m_fileStream;
    LogLevel m_minLevel = LogLevel::INFO_LEVEL;
    bool m_initialized = false;
};

} // namespace GameSimulator
