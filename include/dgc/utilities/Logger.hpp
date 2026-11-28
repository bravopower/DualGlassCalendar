#pragma once

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

namespace dgc {

enum class LogLevel {
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warn = 3,
    Error = 4
};

/// Lightweight thread-safe application logger supporting OutputDebugStringW and file output.
class Logger {
public:
    static Logger& Instance();

    void Initialize(const std::filesystem::path& logFilePath, LogLevel minLevel = LogLevel::Info);
    void Shutdown();

    void SetMinLevel(LogLevel level) noexcept;
    [[nodiscard]] LogLevel GetMinLevel() const noexcept;

    void SetDebugOutputEnabled(bool enabled) noexcept;
    void Log(LogLevel level, std::wstring_view category, std::wstring_view message);

    void Trace(std::wstring_view category, std::wstring_view message) { Log(LogLevel::Trace, category, message); }
    void Debug(std::wstring_view category, std::wstring_view message) { Log(LogLevel::Debug, category, message); }
    void Info(std::wstring_view category, std::wstring_view message) { Log(LogLevel::Info, category, message); }
    void Warn(std::wstring_view category, std::wstring_view message) { Log(LogLevel::Warn, category, message); }
    void Error(std::wstring_view category, std::wstring_view message) { Log(LogLevel::Error, category, message); }

    [[nodiscard]] static std::filesystem::path GetDefaultLogPath();

private:
    Logger() = default;
    ~Logger();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static const wchar_t* LevelToString(LogLevel level) noexcept;

    mutable std::mutex mutex_;
    std::ofstream fileStream_;
    LogLevel minLevel_ = LogLevel::Info;
    bool debugOutputEnabled_ = true;
    bool initialized_ = false;
};

}  // namespace dgc
