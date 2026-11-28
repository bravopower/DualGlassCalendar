#include "dgc/utilities/Logger.hpp"
#include "dgc/utilities/StringUtils.hpp"

#include <windows.h>
#include <shlobj.h>
#include <cstdio>

namespace dgc {

Logger& Logger::Instance() {
    static Logger instance;
    return instance;
}

Logger::~Logger() {
    Shutdown();
}

void Logger::Initialize(const std::filesystem::path& logFilePath, LogLevel minLevel) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fileStream_.is_open()) {
        fileStream_.close();
    }

    minLevel_ = minLevel;

    if (!logFilePath.empty()) {
        std::error_code ec;
        if (logFilePath.has_parent_path()) {
            std::filesystem::create_directories(logFilePath.parent_path(), ec);
        }
        fileStream_.open(logFilePath, std::ios::out | std::ios::app | std::ios::binary);
    }
    initialized_ = true;
}

void Logger::Shutdown() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fileStream_.is_open()) {
        fileStream_.flush();
        fileStream_.close();
    }
    initialized_ = false;
}

void Logger::SetMinLevel(LogLevel level) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    minLevel_ = level;
}

LogLevel Logger::GetMinLevel() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return minLevel_;
}

void Logger::SetDebugOutputEnabled(bool enabled) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    debugOutputEnabled_ = enabled;
}

const wchar_t* Logger::LevelToString(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Trace: return L"TRACE";
        case LogLevel::Debug: return L"DEBUG";
        case LogLevel::Info:  return L"INFO ";
        case LogLevel::Warn:  return L"WARN ";
        case LogLevel::Error: return L"ERROR";
    }
    return L"INFO ";
}

void Logger::Log(LogLevel level, std::wstring_view category, std::wstring_view message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (static_cast<int>(level) < static_cast<int>(minLevel_)) {
        return;
    }

    SYSTEMTIME st{};
    ::GetLocalTime(&st);

    wchar_t prefix[96]{};
    _snwprintf_s(
        prefix,
        _TRUNCATE,
        L"[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] ",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        LevelToString(level));

    std::wstring line;
    line.reserve(128 + category.size() + message.size());
    line.append(prefix);
    line.push_back(L'[');
    line.append(category);
    line.append(L"] ");
    line.append(message);
    line.append(L"\r\n");

    if (debugOutputEnabled_) {
        ::OutputDebugStringW(line.c_str());
    }

    if (fileStream_.is_open()) {
        const std::string utf8 = WideToUtf8(line);
        fileStream_.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
        if (level >= LogLevel::Warn) {
            fileStream_.flush();
        }
    }
}

std::filesystem::path Logger::GetDefaultLogPath() {
    wchar_t localAppData[MAX_PATH]{};
    const DWORD len = ::GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::filesystem::path(localAppData) / L"DualGlassCalendar" / L"logs" / L"app.log";
    }
    return std::filesystem::current_path() / L"logs" / L"app.log";
}

}  // namespace dgc
