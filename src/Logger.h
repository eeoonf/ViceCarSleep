#pragma once

#include <mutex>
#include <string>

namespace carsleep {

class Logger {
public:
    static Logger& Instance();

    void Initialize(const std::wstring& logFilePath);
    void Shutdown();

    void Info(const char* fmt, ...);
    void Warn(const char* fmt, ...);
    void Error(const char* fmt, ...);

private:
    Logger() = default;
    void WriteFormatted(const char* level, const char* message);

    std::mutex m_mutex;
    std::wstring m_logPath;
    bool m_initialized = false;
};

}  // namespace carsleep
