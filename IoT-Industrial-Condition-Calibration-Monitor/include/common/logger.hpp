#pragma once
#include <string>
#include <mutex>
#include <fstream>

namespace iccm {

enum class LogLevel : int {
    DEBUG = 0,
    INFO,
    WARN,
    ERROR
};

// Simple thread-safe logger.
// Writes to stdout always; optionally mirrors to a log file.
class Logger {
public:
    static Logger& instance();

    void set_level(LogLevel level);
    void set_log_file(const std::string& path); // empty = disable file logging

    void log(LogLevel level, const std::string& tag, const std::string& msg);

    void debug(const std::string& tag, const std::string& msg) { log(LogLevel::DEBUG, tag, msg); }
    void info(const std::string& tag, const std::string& msg)  { log(LogLevel::INFO, tag, msg); }
    void warn(const std::string& tag, const std::string& msg)  { log(LogLevel::WARN, tag, msg); }
    void error(const std::string& tag, const std::string& msg) { log(LogLevel::ERROR, tag, msg); }

private:
    Logger() = default;
    LogLevel level_{LogLevel::INFO};
    std::mutex mutex_;
    std::ofstream file_;
};

#define LOG_DEBUG(tag, msg) iccm::Logger::instance().debug(tag, msg)
#define LOG_INFO(tag, msg)  iccm::Logger::instance().info(tag, msg)
#define LOG_WARN(tag, msg)  iccm::Logger::instance().warn(tag, msg)
#define LOG_ERROR(tag, msg) iccm::Logger::instance().error(tag, msg)

} // namespace iccm
