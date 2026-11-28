#include "TestFramework.hpp"

#include "dgc/settings/SettingsManager.hpp"

#include <filesystem>
#include <fstream>

namespace {

struct TempDirGuard {
    std::filesystem::path dir;
    explicit TempDirGuard(const wchar_t* name) {
        dir = std::filesystem::temp_directory_path() / name;
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::filesystem::create_directories(dir, ec);
    }
    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
};

}  // namespace

TEST_CASE("Phase4Release: SettingsManager saves, reloads, clamps, and recovers from corruption") {
    TempDirGuard tmp(L"dgc_settings_test_1");
    const auto settingsPath = tmp.dir / L"settings.json";

    dgc::SettingsManager mgr;
    mgr.InitializeWithPaths(settingsPath);

    // 1. First run creates safe defaults
    const dgc::AppSettings first = mgr.Load();
    CHECK(std::filesystem::exists(settingsPath));
    CHECK_EQ(first.configVersion, 1);
    CHECK_EQ(first.widthDip, 396);
    CHECK_EQ(first.heightDip, 412);
    CHECK(first.appearance.backdropMode == dgc::BackdropMode::Acrylic);

    // 2. Custom round-trip save & load
    dgc::AppSettings custom = first;
    custom.hasSavedPosition = true;
    custom.windowX = 140;
    custom.windowY = 220;
    custom.widthDip = 448;
    custom.heightDip = 464;
    custom.alwaysOnTop = true;
    custom.positionLocked = true;
    custom.appearance.backdropMode = dgc::BackdropMode::LiquidGlass;
    custom.appearance.opacity = 0.74f;
    custom.appearance.cornerRadiusDip = 24.0f;
    custom.appearance.primarySystem = dgc::calendar::CalendarSystem::Jalali;
    custom.appearance.firstDayOfWeek = dgc::calendar::Weekday::Saturday;
    custom.appearance.persianNumerals = false;
    REQUIRE(mgr.Save(custom));

    const dgc::AppSettings reloaded = mgr.Load();
    CHECK(reloaded.hasSavedPosition);
    CHECK_EQ(reloaded.windowX, 140);
    CHECK_EQ(reloaded.windowY, 220);
    CHECK_EQ(reloaded.widthDip, 448);
    CHECK_EQ(reloaded.heightDip, 464);
    CHECK(reloaded.alwaysOnTop);
    CHECK(reloaded.positionLocked);
    CHECK(reloaded.appearance.backdropMode == dgc::BackdropMode::LiquidGlass);
    CHECK(reloaded.appearance.primarySystem == dgc::calendar::CalendarSystem::Jalali);
    CHECK(reloaded.appearance.firstDayOfWeek == dgc::calendar::Weekday::Saturday);
    CHECK(!reloaded.appearance.persianNumerals);

    // 3. Corrupted settings file triggers backup and clean recovery
    {
        std::ofstream corruptOut(settingsPath, std::ios::binary | std::ios::trunc);
        corruptOut << "{ invalid json !@#$";
    }
    const dgc::AppSettings recovered = mgr.Load();
    CHECK_EQ(recovered.widthDip, 396);
    std::filesystem::path backup = settingsPath;
    backup += L".corrupt";
    CHECK(std::filesystem::exists(backup));

    // 4. Out-of-range values are safely clamped
    {
        std::ofstream badVals(settingsPath, std::ios::binary | std::ios::trunc);
        badVals << R"({"configVersion":1,"window":{"widthDip":50,"heightDip":99999},"appearance":{"opacity":5.0,"cornerRadiusDip":-10.0}})";
    }
    const dgc::AppSettings clamped = mgr.Load();
    CHECK_EQ(clamped.widthDip, 320);
    CHECK_EQ(clamped.heightDip, 1400);
    CHECK(clamped.appearance.opacity <= 1.0f);
    CHECK(clamped.appearance.cornerRadiusDip >= 8.0f);
}

TEST_CASE("Phase4Release: Portable mode detection isolates portable-data from AppData") {
    TempDirGuard tmp(L"dgc_portable_detect_test");
    CHECK(!dgc::SettingsManager::DetectPortableMode(tmp.dir));

    {
        std::ofstream marker(tmp.dir / L"portable.flag");
        marker << "portable\n";
    }
    CHECK(dgc::SettingsManager::DetectPortableMode(tmp.dir));
}
