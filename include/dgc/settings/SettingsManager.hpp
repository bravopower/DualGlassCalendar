#pragma once

#include "dgc/graphics/GlassAppearance.hpp"

#include <windows.h>
#include <cstdint>
#include <filesystem>

namespace dgc {

struct AppSettings {
    static constexpr int kCurrentConfigVersion = 1;

    int configVersion = kCurrentConfigVersion;

    bool hasSavedPosition = false;
    int windowX = 0;
    int windowY = 0;
    int widthDip = 396;
    int heightDip = 412;
    bool alwaysOnTop = false;
    bool positionLocked = false;
    bool showInTaskbar = false;

    GlassAppearance appearance{};
};

/// Manages persistent application configuration with portable/installed isolation,
/// safe default fallback, schema validation, corrupt-file recovery, and atomic saves.
class SettingsManager {
public:
    SettingsManager() = default;

    /// Initializes paths for either Portable mode (when `portable.flag` or `portable-data/`
    /// exists next to the executable) or Installed mode (`%APPDATA%\DualGlassCalendar`).
    void InitializeForApplication(HMODULE moduleHandle = nullptr);

    /// Explicit directory initialization for isolated unit tests.
    void InitializeWithPaths(
        const std::filesystem::path& settingsFilePath,
        const std::filesystem::path& defaultSettingsPath = {});

    [[nodiscard]] bool IsPortableMode() const noexcept { return portableMode_; }
    [[nodiscard]] const std::filesystem::path& GetDataDirectory() const noexcept { return dataDir_; }
    [[nodiscard]] const std::filesystem::path& GetSettingsFilePath() const noexcept { return settingsPath_; }
    [[nodiscard]] const std::filesystem::path& GetLogFilePath() const noexcept { return logPath_; }

    /// Loads settings safely; falls back to default_settings.json or built-in defaults
    /// and backs up corrupted files to `<settings>.corrupt`.
    [[nodiscard]] AppSettings Load();

    /// Atomically writes settings via a temporary file + ReplaceFile/MoveFileExW.
    bool Save(const AppSettings& settings) const;

    [[nodiscard]] static std::filesystem::path GetExecutableDirectory(HMODULE moduleHandle = nullptr);
    [[nodiscard]] static bool DetectPortableMode(const std::filesystem::path& exeDir);

private:
    static AppSettings ParseJsonSafely(const std::string& jsonText, bool* outValid);
    static std::string SerializeToJson(const AppSettings& settings);
    static void ClampAndValidate(AppSettings& settings);

    bool portableMode_ = false;
    std::filesystem::path dataDir_;
    std::filesystem::path settingsPath_;
    std::filesystem::path defaultSettingsPath_;
    std::filesystem::path logPath_;
};

}  // namespace dgc
