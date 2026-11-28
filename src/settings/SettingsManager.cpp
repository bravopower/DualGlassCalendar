#include "dgc/settings/SettingsManager.hpp"
#include "dgc/utilities/Logger.hpp"
#include "dgc/utilities/StringUtils.hpp"

#include <nlohmann/json.hpp>
#include <shlobj.h>
#include <algorithm>
#include <fstream>
#include <string>

namespace dgc {

namespace {

std::string BackdropModeToString(BackdropMode mode) {
    switch (mode) {
        case BackdropMode::Acrylic:          return "Acrylic";
        case BackdropMode::Mica:             return "Mica";
        case BackdropMode::MicaAlt:          return "MicaAlt";
        case BackdropMode::Direct2DFallback: return "Direct2DFallback";
        case BackdropMode::LiquidGlass:      return "LiquidGlass";
    }
    return "Acrylic";
}

BackdropMode BackdropModeFromString(const std::string& s) {
    if (s == "Mica") return BackdropMode::Mica;
    if (s == "MicaAlt" || s == "Mica Alt") return BackdropMode::MicaAlt;
    if (s == "Direct2DFallback" || s == "Direct2D Glass") return BackdropMode::Direct2DFallback;
    if (s == "LiquidGlass" || s == "Liquid Glass") return BackdropMode::LiquidGlass;
    return BackdropMode::Acrylic;
}

std::string CalendarSystemToString(calendar::CalendarSystem sys) {
    return (sys == calendar::CalendarSystem::Jalali) ? "Jalali" : "Gregorian";
}

calendar::CalendarSystem CalendarSystemFromString(const std::string& s) {
    return (s == "Jalali") ? calendar::CalendarSystem::Jalali : calendar::CalendarSystem::Gregorian;
}

std::string WeekdayToString(calendar::Weekday day) {
    switch (day) {
        case calendar::Weekday::Sunday:    return "Sunday";
        case calendar::Weekday::Monday:    return "Monday";
        case calendar::Weekday::Tuesday:   return "Tuesday";
        case calendar::Weekday::Wednesday: return "Wednesday";
        case calendar::Weekday::Thursday:  return "Thursday";
        case calendar::Weekday::Friday:    return "Friday";
        case calendar::Weekday::Saturday:  return "Saturday";
    }
    return "Sunday";
}

calendar::Weekday WeekdayFromString(const std::string& s) {
    if (s == "Monday") return calendar::Weekday::Monday;
    if (s == "Tuesday") return calendar::Weekday::Tuesday;
    if (s == "Wednesday") return calendar::Weekday::Wednesday;
    if (s == "Thursday") return calendar::Weekday::Thursday;
    if (s == "Friday") return calendar::Weekday::Friday;
    if (s == "Saturday") return calendar::Weekday::Saturday;
    return calendar::Weekday::Sunday;
}

std::filesystem::path QueryKnownFolder(REFKNOWNFOLDERID folderId, const wchar_t* envFallback) {
    PWSTR rawPath = nullptr;
    if (SUCCEEDED(::SHGetKnownFolderPath(folderId, KF_FLAG_CREATE, nullptr, &rawPath)) && rawPath != nullptr) {
        std::filesystem::path p(rawPath);
        ::CoTaskMemFree(rawPath);
        return p;
    }
    if (rawPath != nullptr) {
        ::CoTaskMemFree(rawPath);
    }
    wchar_t buf[MAX_PATH]{};
    const DWORD len = ::GetEnvironmentVariableW(envFallback, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::filesystem::path(buf);
    }
    return std::filesystem::current_path();
}

bool ReadFileToString(const std::filesystem::path& path, std::string* out) {
    std::ifstream in(path, std::ios::in | std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    out->assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return true;
}

}  // namespace

std::filesystem::path SettingsManager::GetExecutableDirectory(HMODULE moduleHandle) {
    wchar_t exePath[MAX_PATH]{};
    const DWORD len = ::GetModuleFileNameW(moduleHandle, exePath, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return std::filesystem::current_path();
    }
    return std::filesystem::path(exePath).parent_path();
}

bool SettingsManager::DetectPortableMode(const std::filesystem::path& exeDir) {
    std::error_code ec;
    return std::filesystem::exists(exeDir / L"portable.flag", ec) ||
           std::filesystem::is_directory(exeDir / L"portable-data", ec);
}

void SettingsManager::InitializeForApplication(HMODULE moduleHandle) {
    const std::filesystem::path exeDir = GetExecutableDirectory(moduleHandle);
    portableMode_ = DetectPortableMode(exeDir);
    defaultSettingsPath_ = exeDir / L"resources" / L"defaults" / L"default_settings.json";

    if (portableMode_) {
        dataDir_ = exeDir / L"portable-data";
        settingsPath_ = dataDir_ / L"settings.json";
        logPath_ = dataDir_ / L"logs" / L"app.log";
    } else {
        const std::filesystem::path roaming = QueryKnownFolder(FOLDERID_RoamingAppData, L"APPDATA");
        const std::filesystem::path local = QueryKnownFolder(FOLDERID_LocalAppData, L"LOCALAPPDATA");
        dataDir_ = roaming / L"DualGlassCalendar";
        settingsPath_ = dataDir_ / L"settings.json";
        logPath_ = local / L"DualGlassCalendar" / L"logs" / L"app.log";
    }
}

void SettingsManager::InitializeWithPaths(
    const std::filesystem::path& settingsFilePath,
    const std::filesystem::path& defaultSettingsPath) {
    portableMode_ = false;
    settingsPath_ = settingsFilePath;
    dataDir_ = settingsFilePath.parent_path();
    defaultSettingsPath_ = defaultSettingsPath;
    logPath_ = dataDir_ / L"logs" / L"app.log";
}

void SettingsManager::ClampAndValidate(AppSettings& s) {
    s.configVersion = AppSettings::kCurrentConfigVersion;
    s.widthDip = std::clamp(s.widthDip, 320, 1400);
    s.heightDip = std::clamp(s.heightDip, 336, 1400);

    s.appearance.tintPresetIndex %= static_cast<uint32_t>(kTintPresets.size());
    s.appearance.tintColor = kTintPresets[s.appearance.tintPresetIndex].baseColor;
    s.appearance.sizePresetIndex %= static_cast<uint32_t>(kSizePresets.size());

    s.appearance.opacity = std::clamp(s.appearance.opacity, 0.0f, 1.0f);
    s.appearance.tintIntensity = std::clamp(s.appearance.tintIntensity, 0.0f, 1.0f);
    s.appearance.noiseIntensity = std::clamp(s.appearance.noiseIntensity, 0.0f, 0.25f);
    s.appearance.borderOpacity = std::clamp(s.appearance.borderOpacity, 0.0f, 1.0f);
    s.appearance.cornerRadiusDip = std::clamp(s.appearance.cornerRadiusDip, 8.0f, 28.0f);
    s.appearance.shadowIntensity = std::clamp(s.appearance.shadowIntensity, 0.0f, 1.0f);
}

AppSettings SettingsManager::ParseJsonSafely(const std::string& jsonText, bool* outValid) {
    AppSettings s{};
    if (outValid) *outValid = false;

    const auto doc = nlohmann::json::parse(jsonText, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return s;
    }

    if (doc.contains("configVersion") && doc["configVersion"].is_number_integer()) {
        s.configVersion = doc["configVersion"].get<int>();
    }

    if (doc.contains("window") && doc["window"].is_object()) {
        const auto& w = doc["window"];
        if (w.contains("hasSavedPosition") && w["hasSavedPosition"].is_boolean()) s.hasSavedPosition = w["hasSavedPosition"].get<bool>();
        if (w.contains("x") && w["x"].is_number_integer()) s.windowX = w["x"].get<int>();
        if (w.contains("y") && w["y"].is_number_integer()) s.windowY = w["y"].get<int>();
        if (w.contains("widthDip") && w["widthDip"].is_number_integer()) s.widthDip = w["widthDip"].get<int>();
        if (w.contains("heightDip") && w["heightDip"].is_number_integer()) s.heightDip = w["heightDip"].get<int>();
        if (w.contains("alwaysOnTop") && w["alwaysOnTop"].is_boolean()) s.alwaysOnTop = w["alwaysOnTop"].get<bool>();
        if (w.contains("positionLocked") && w["positionLocked"].is_boolean()) s.positionLocked = w["positionLocked"].get<bool>();
        if (w.contains("showInTaskbar") && w["showInTaskbar"].is_boolean()) s.showInTaskbar = w["showInTaskbar"].get<bool>();
    }

    if (doc.contains("appearance") && doc["appearance"].is_object()) {
        const auto& a = doc["appearance"];
        if (a.contains("backdropMode") && a["backdropMode"].is_string()) {
            s.appearance.backdropMode = BackdropModeFromString(a["backdropMode"].get<std::string>());
        }
        if (a.contains("tintPresetIndex") && a["tintPresetIndex"].is_number_unsigned()) {
            s.appearance.tintPresetIndex = a["tintPresetIndex"].get<uint32_t>();
        }
        if (a.contains("sizePresetIndex") && a["sizePresetIndex"].is_number_unsigned()) {
            s.appearance.sizePresetIndex = a["sizePresetIndex"].get<uint32_t>();
        }
        if (a.contains("opacity") && a["opacity"].is_number()) s.appearance.opacity = a["opacity"].get<float>();
        if (a.contains("tintIntensity") && a["tintIntensity"].is_number()) s.appearance.tintIntensity = a["tintIntensity"].get<float>();
        if (a.contains("noiseIntensity") && a["noiseIntensity"].is_number()) s.appearance.noiseIntensity = a["noiseIntensity"].get<float>();
        if (a.contains("borderOpacity") && a["borderOpacity"].is_number()) s.appearance.borderOpacity = a["borderOpacity"].get<float>();
        if (a.contains("cornerRadiusDip") && a["cornerRadiusDip"].is_number()) s.appearance.cornerRadiusDip = a["cornerRadiusDip"].get<float>();
        if (a.contains("shadowIntensity") && a["shadowIntensity"].is_number()) s.appearance.shadowIntensity = a["shadowIntensity"].get<float>();
        if (a.contains("pointerReactiveLighting") && a["pointerReactiveLighting"].is_boolean()) {
            s.appearance.pointerReactiveLighting = a["pointerReactiveLighting"].get<bool>();
        }
    }

    if (doc.contains("calendar") && doc["calendar"].is_object()) {
        const auto& c = doc["calendar"];
        if (c.contains("primarySystem") && c["primarySystem"].is_string()) {
            s.appearance.primarySystem = CalendarSystemFromString(c["primarySystem"].get<std::string>());
        }
        if (c.contains("firstDayOfWeek") && c["firstDayOfWeek"].is_string()) {
            s.appearance.firstDayOfWeek = WeekdayFromString(c["firstDayOfWeek"].get<std::string>());
        }
        if (c.contains("persianNumerals") && c["persianNumerals"].is_boolean()) {
            s.appearance.persianNumerals = c["persianNumerals"].get<bool>();
        }
        if (c.contains("showCurrentWeekHighlight") && c["showCurrentWeekHighlight"].is_boolean()) {
            s.appearance.showCurrentWeekHighlight = c["showCurrentWeekHighlight"].get<bool>();
        }
    }

    ClampAndValidate(s);
    if (outValid) *outValid = true;
    return s;
}

std::string SettingsManager::SerializeToJson(const AppSettings& s) {
    nlohmann::json doc;
    doc["configVersion"] = AppSettings::kCurrentConfigVersion;
    doc["window"] = {
        {"hasSavedPosition", s.hasSavedPosition},
        {"x", s.windowX},
        {"y", s.windowY},
        {"widthDip", s.widthDip},
        {"heightDip", s.heightDip},
        {"alwaysOnTop", s.alwaysOnTop},
        {"positionLocked", s.positionLocked},
        {"showInTaskbar", s.showInTaskbar}
    };
    doc["appearance"] = {
        {"backdropMode", BackdropModeToString(s.appearance.backdropMode)},
        {"tintPresetIndex", s.appearance.tintPresetIndex},
        {"sizePresetIndex", s.appearance.sizePresetIndex},
        {"opacity", s.appearance.opacity},
        {"tintIntensity", s.appearance.tintIntensity},
        {"noiseIntensity", s.appearance.noiseIntensity},
        {"borderOpacity", s.appearance.borderOpacity},
        {"cornerRadiusDip", s.appearance.cornerRadiusDip},
        {"shadowIntensity", s.appearance.shadowIntensity},
        {"pointerReactiveLighting", s.appearance.pointerReactiveLighting}
    };
    doc["calendar"] = {
        {"primarySystem", CalendarSystemToString(s.appearance.primarySystem)},
        {"firstDayOfWeek", WeekdayToString(s.appearance.firstDayOfWeek)},
        {"persianNumerals", s.appearance.persianNumerals},
        {"showCurrentWeekHighlight", s.appearance.showCurrentWeekHighlight}
    };
    return doc.dump(2) + "\n";
}

AppSettings SettingsManager::Load() {
    std::string raw;
    std::error_code ec;
    if (std::filesystem::exists(settingsPath_, ec) && ReadFileToString(settingsPath_, &raw)) {
        bool valid = false;
        AppSettings loaded = ParseJsonSafely(raw, &valid);
        if (valid) {
            return loaded;
        }
        Logger::Instance().Warn(L"Settings", L"Corrupted settings file detected; backing up and restoring defaults");
        std::filesystem::path backup = settingsPath_;
        backup += L".corrupt";
        std::filesystem::copy_file(settingsPath_, backup, std::filesystem::copy_options::overwrite_existing, ec);
    }

    // First run or recovery: check external default_settings.json next to app, else built-in defaults
    AppSettings defaults{};
    if (!defaultSettingsPath_.empty() && std::filesystem::exists(defaultSettingsPath_, ec) &&
        ReadFileToString(defaultSettingsPath_, &raw)) {
        bool valid = false;
        AppSettings parsedDefault = ParseJsonSafely(raw, &valid);
        if (valid) {
            defaults = parsedDefault;
        }
    }
    ClampAndValidate(defaults);
    Save(defaults);
    return defaults;
}

bool SettingsManager::Save(const AppSettings& settings) const {
    if (settingsPath_.empty()) {
        return false;
    }
    std::error_code ec;
    if (!dataDir_.empty()) {
        std::filesystem::create_directories(dataDir_, ec);
    }

    AppSettings validated = settings;
    ClampAndValidate(validated);
    const std::string payload = SerializeToJson(validated);

    std::filesystem::path tmpPath = settingsPath_;
    tmpPath += L".tmp";

    {
        std::ofstream out(tmpPath, std::ios::out | std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            Logger::Instance().Error(L"Settings", L"Failed to open temp settings file for writing");
            return false;
        }
        out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        out.flush();
        if (!out.good()) {
            return false;
        }
    }

    if (!::MoveFileExW(tmpPath.c_str(), settingsPath_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }
    return true;
}

}  // namespace dgc
