#include "Logger.h"

#include <windows.h>
#include "main.h"

#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace carsleep {

Logger& Logger::Instance() {
    static Logger instance;
    return instance;
}

void Logger::Initialize(const std::wstring& logFilePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized) {
        return;
    }

    m_logPath = logFilePath;
    std::error_code ec;
    const std::filesystem::path p(m_logPath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    // Truncate on fresh load so each session has a clean log.
    std::ofstream out(p, std::ios::out | std::ios::trunc | std::ios::binary);
    if (out.is_open()) {
        // UTF-8 BOM not needed; plain UTF-8 text.
        out.flush();
    }

    m_initialized = true;
}

void Logger::Shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_initialized = false;
}

void Logger::Info(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    WriteFormatted("INFO", buf);
}

void Logger::Warn(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    WriteFormatted("WARN", buf);
}

void Logger::Error(const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    WriteFormatted("ERROR", buf);
}

void Logger::WriteFormatted(const char* level, const char* message) {
    SYSTEMTIME st{};
    GetLocalTime(&st);

    char line[1280];
    std::snprintf(
        line,
        sizeof(line),
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] [CarSleep] %s",
        static_cast<unsigned>(st.wYear),
        static_cast<unsigned>(st.wMonth),
        static_cast<unsigned>(st.wDay),
        static_cast<unsigned>(st.wHour),
        static_cast<unsigned>(st.wMinute),
        static_cast<unsigned>(st.wSecond),
        static_cast<unsigned>(st.wMilliseconds),
        level,
        message ? message : "");

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_initialized && !m_logPath.empty()) {
            std::ofstream out(std::filesystem::path(m_logPath), std::ios::out | std::ios::app | std::ios::binary);
            if (out.is_open()) {
                out << line << "\r\n";
                out.flush();
            }
        }
    }

    // Mirror to ViceHook.log for unified diagnostics.
    char vhLine[1280];
    std::snprintf(vhLine, sizeof(vhLine), "[CarSleep][%s] %s", level, message ? message : "");
    logLine(vhLine);
}

}  // namespace carsleep
