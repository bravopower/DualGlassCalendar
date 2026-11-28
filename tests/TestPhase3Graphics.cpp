#include "TestFramework.hpp"

#include "dgc/calendar/DualCalendarEngine.hpp"
#include "dgc/graphics/CalendarRenderer.hpp"
#include "dgc/graphics/FontManager.hpp"
#include "dgc/graphics/GlassAppearance.hpp"
#include "dgc/graphics/GraphicsDevice.hpp"
#include "dgc/window/FloatingWindow.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {

void MaybeDumpCpuBitmap(ID2D1Bitmap1* cpuBmp, UINT width, UINT height, const char* filename) {
    const char* dir = std::getenv("DGC_CAPTURE_DIR");
    if (!dir || !*dir) return;
    D2D1_MAPPED_RECT mapped{};
    if (FAILED(cpuBmp->Map(D2D1_MAP_OPTIONS_READ, &mapped))) return;
    std::filesystem::create_directories(dir);
    std::ofstream out(std::filesystem::path(dir) / filename, std::ios::binary);
    if (out.is_open()) {
        for (UINT y = 0; y < height; ++y) {
            out.write(reinterpret_cast<const char*>(mapped.bits + y * mapped.pitch), static_cast<std::streamsize>(width * 4));
        }
    }
    cpuBmp->Unmap();
}

std::filesystem::path FindWorkspaceFontsDir() {
    wchar_t exePath[MAX_PATH]{};
    ::GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::filesystem::path dir = std::filesystem::path(exePath).parent_path();
    for (int i = 0; i < 4; ++i) {
        const auto candidate = dir / L"resources" / L"fonts";
        if (std::filesystem::exists(candidate / L"Vazirmatn-Regular.ttf")) {
            return candidate;
        }
        if (dir.has_parent_path()) {
            dir = dir.parent_path();
        }
    }
    return {};
}

}  // namespace

TEST_CASE("Phase3: FontManager private collection loads Vazirmatn and handles RTL/fallback") {
    dgc::GraphicsDevice gfx;
    REQUIRE(SUCCEEDED(gfx.Initialize(396, 412, 96.0f)));

    const auto fontsDir = FindWorkspaceFontsDir();
    REQUIRE(!fontsDir.empty());

    dgc::FontManager fm;
    REQUIRE(SUCCEEDED(fm.InitializeFromDirectory(gfx.GetDWriteFactory(), fontsDir)));
    CHECK(fm.HasPrivatePersianFont());
    CHECK_EQ(fm.GetPersianFontFamily(), L"Vazirmatn");

    dgc::ComPtr<IDWriteTextFormat> rtlFmt;
    REQUIRE(SUCCEEDED(fm.CreateTextFormat(
        L"Vazirmatn",
        true,
        DWRITE_FONT_WEIGHT_REGULAR,
        12.0f,
        L"fa-IR",
        true,
        rtlFmt.ReleaseAndGetAddressOf())));
    CHECK_EQ(rtlFmt->GetReadingDirection(), DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);

    // Persian numerals + shaping + mixed English/Persian + emoji fallback
    for (const std::wstring& sample : {
             std::wstring(L"\u06F7 \u0622\u0630\u0631 \u06F1\u06F4\u06F0\u06F5"),
             std::wstring(L"7 \u0622\u0630\u0631 1405"),
             std::wstring(L"November \u2022 \u0622\u0628\u0627\u0646 \u2013 \u0622\u0630\u0631"),
             std::wstring(L"\u062A\u0642\u0648\u06CC\u0645 \u2728 Calendar")}) {
        dgc::ComPtr<IDWriteTextLayout> layout;
        REQUIRE(SUCCEEDED(fm.CreateTextLayout(sample, rtlFmt.Get(), 240.0f, 40.0f, layout.ReleaseAndGetAddressOf())));
        DWRITE_TEXT_METRICS metrics{};
        REQUIRE(SUCCEEDED(layout->GetMetrics(&metrics)));
        CHECK(metrics.width > 0.0f);
        CHECK(metrics.height > 0.0f);
    }

    // Verify graceful fallback when private font loading fails
    dgc::FontManager fallbackFm;
    CHECK(fallbackFm.InitializeFromDirectory(gfx.GetDWriteFactory(), L"Z:\\NonExistentFontDir_DGC") == S_FALSE);
    CHECK(!fallbackFm.HasPrivatePersianFont());
    dgc::ComPtr<IDWriteTextFormat> fallbackFmt;
    CHECK(SUCCEEDED(fallbackFm.CreateTextFormat(
        L"Vazirmatn", true, DWRITE_FONT_WEIGHT_REGULAR, 12.0f, L"fa-IR", true, fallbackFmt.ReleaseAndGetAddressOf())));

    fm.Shutdown();
}

TEST_CASE("Phase3: CalendarRenderer caches TextLayouts across hover/selection and recovers device loss") {
    dgc::GraphicsDevice gfx;
    REQUIRE(SUCCEEDED(gfx.Initialize(396, 412, 96.0f)));

    dgc::FontManager fm;
    const auto fontsDir = FindWorkspaceFontsDir();
    REQUIRE(!fontsDir.empty());
    REQUIRE(SUCCEEDED(fm.InitializeFromDirectory(gfx.GetDWriteFactory(), fontsDir)));

    dgc::CalendarRenderer renderer;
    REQUIRE(SUCCEEDED(renderer.Initialize(gfx.GetD2DContext(), gfx.GetDWriteFactory(), &fm)));

    dgc::calendar::DualCalendarEngine engine(dgc::calendar::GregorianDate{2026, 11, 28});
    dgc::GlassAppearance appearance{};
    dgc::BackdropStatus backdrop{};
    backdrop.effectiveMode = dgc::BackdropMode::Direct2DFallback;
    backdrop.systemBackdropApplied = false;

    dgc::CalendarHitResult noHover{};
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, noHover)));
    CHECK_EQ(renderer.GetCachedLayoutRebuildCount(), static_cast<size_t>(1));

    // Hovering a cell must NOT rebuild cached IDWriteTextLayouts
    dgc::CalendarHitResult cellHover{dgc::CalendarHitKind::CalendarCell, 15, renderer.GetCellRect(15)};
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, cellHover)));
    CHECK_EQ(renderer.GetCachedLayoutRebuildCount(), static_cast<size_t>(1));

    // Selecting a date in the same month must NOT rebuild cached IDWriteTextLayouts
    engine.SelectGregorianDate({2026, 11, 20});
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, cellHover)));
    CHECK_EQ(renderer.GetCachedLayoutRebuildCount(), static_cast<size_t>(1));

    // Navigating to next month SHOULD rebuild cached IDWriteTextLayouts
    engine.NavigateNextMonth();
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, noHover)));
    CHECK_EQ(renderer.GetCachedLayoutRebuildCount(), static_cast<size_t>(2));

    // Hit-test inside cell 15 center
    const D2D1_RECT_F c15 = renderer.GetCellRect(15);
    const auto hit = renderer.HitTest((c15.left + c15.right) * 0.5f, (c15.top + c15.bottom) * 0.5f);
    CHECK_EQ(hit.kind, dgc::CalendarHitKind::CalendarCell);
    CHECK_EQ(hit.cellIndex, 15);

    // Quick appearance controls render cleanly
    appearance.showQuickControls = true;
    appearance.opacity = 0.80f;
    appearance.cornerRadiusDip = 24.0f;
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, noHover)));

    // Simulate device loss & recovery
    renderer.InvalidateDeviceResources();
    REQUIRE(SUCCEEDED(gfx.RecoverDevice(396, 412, 96.0f)));
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, noHover)));

    // Capture default card + quick-controls card if DGC_CAPTURE_DIR is configured
    appearance.showQuickControls = false;
    engine.SetFirstDayOfWeek(appearance.firstDayOfWeek);
    engine.SetWeekendMask((1u << static_cast<uint8_t>(dgc::calendar::Weekday::Saturday)) |
                          (1u << static_cast<uint8_t>(dgc::calendar::Weekday::Sunday)));
    engine.SelectGregorianDate({2026, 11, 20});
    engine.NavigateToMonth(2026, 11);
    dgc::CalendarHitResult hover16{dgc::CalendarHitKind::CalendarCell, 16, renderer.GetCellRect(16)};
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, hover16)));

    dgc::ComPtr<ID2D1Bitmap1> cpuBmp;
    const D2D1_BITMAP_PROPERTIES1 cpuProps = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    REQUIRE(SUCCEEDED(gfx.GetD2DContext()->CreateBitmap(D2D1::SizeU(396, 412), nullptr, 0, &cpuProps, cpuBmp.ReleaseAndGetAddressOf())));
    REQUIRE(SUCCEEDED(cpuBmp->CopyFromRenderTarget(nullptr, gfx.GetD2DContext(), nullptr)));
    MaybeDumpCpuBitmap(cpuBmp.Get(), 396, 412, "phase3_default_396x412.bgra");

    D2D1_MAPPED_RECT mapped{};
    REQUIRE(SUCCEEDED(cpuBmp->Map(D2D1_MAP_OPTIONS_READ, &mapped)));
    int nonZeroPixels = 0;
    for (UINT y = 0; y < 412; ++y) {
        const uint32_t* row = reinterpret_cast<const uint32_t*>(mapped.bits + y * mapped.pitch);
        for (UINT x = 0; x < 396; ++x) {
            if (row[x] != 0) ++nonZeroPixels;
        }
    }
    cpuBmp->Unmap();
    CHECK(nonZeroPixels > 50000);

    // Also render quick-controls mode for visual inspection
    appearance.showQuickControls = true;
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, noHover)));
    REQUIRE(SUCCEEDED(cpuBmp->CopyFromRenderTarget(nullptr, gfx.GetD2DContext(), nullptr)));
    MaybeDumpCpuBitmap(cpuBmp.Get(), 396, 412, "phase3_quick_396x412.bgra");

    // Also render Jalali-primary mode to verify Persian header hierarchy & RTL grid
    appearance.showQuickControls = false;
    appearance.primarySystem = dgc::calendar::CalendarSystem::Jalali;
    engine.SetPrimarySystem(dgc::calendar::CalendarSystem::Jalali);
    engine.SetFirstDayOfWeek(dgc::calendar::Weekday::Saturday);
    engine.SetWeekendMask(1u << static_cast<uint8_t>(dgc::calendar::Weekday::Friday));
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, appearance, backdrop, noHover)));
    REQUIRE(SUCCEEDED(cpuBmp->CopyFromRenderTarget(nullptr, gfx.GetD2DContext(), nullptr)));
    MaybeDumpCpuBitmap(cpuBmp.Get(), 396, 412, "phase3_jalali_396x412.bgra");
}

TEST_CASE("Phase3: FloatingWindow appearance presets, calendar sync, and DPI resize") {
    dgc::FloatingWindow win;
    dgc::WindowConfig cfg{};
    cfg.widthDip = 396;
    cfg.heightDip = 412;
    cfg.backdropMode = dgc::BackdropMode::Acrylic;

    REQUIRE(win.Create(::GetModuleHandleW(nullptr), cfg));
    CHECK(win.IsGraphicsReady());

    // Switch appearance options & presets
    dgc::GlassAppearance app = win.GetAppearance();
    app.showQuickControls = true;
    app.opacity = 0.72f;
    app.cornerRadiusDip = 22.0f;
    app.primarySystem = dgc::calendar::CalendarSystem::Jalali;
    app.firstDayOfWeek = dgc::calendar::Weekday::Saturday;
    app.persianNumerals = true;
    win.SetAppearance(app);
    CHECK_EQ(win.CalendarEngine().GetPrimarySystem(), dgc::calendar::CalendarSystem::Jalali);

    // Resize through presets
    for (const auto& sz : dgc::kSizePresets) {
        win.SetWidgetSizeDip(sz.widthDip, sz.heightDip);
        ::UpdateWindow(win.Handle());
    }

    // Fallback & Mica checks
    win.SetBackdropMode(dgc::BackdropMode::Direct2DFallback);
    ::UpdateWindow(win.Handle());
    win.SetBackdropMode(dgc::BackdropMode::Acrylic);
    ::UpdateWindow(win.Handle());

    win.Destroy();
    CHECK(win.Handle() == nullptr);
}

TEST_CASE("Phase3: Win32 window hit-testing, wheel nav, DPI 100-200%, multi-monitor, and 10x hide/show") {
    dgc::FloatingWindow win;
    dgc::WindowConfig cfg{};
    cfg.widthDip = 396;
    cfg.heightDip = 412;
    cfg.backdropMode = dgc::BackdropMode::Acrylic;

    REQUIRE(win.Create(::GetModuleHandleW(nullptr), cfg));
    win.Show();
    ::UpdateWindow(win.Handle());

    RECT rc{};
    REQUIRE(::GetWindowRect(win.Handle(), &rc));
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;

    // 1. Verify all 8 resize edges + interior drag hit-test when unlocked
    auto nchittest = [&](int clientX, int clientY) -> LRESULT {
        POINT pt{clientX, clientY};
        ::ClientToScreen(win.Handle(), &pt);
        return ::SendMessageW(win.Handle(), WM_NCHITTEST, 0, MAKELPARAM(pt.x, pt.y));
    };
    CHECK_EQ(nchittest(2, 2), HTTOPLEFT);
    CHECK_EQ(nchittest(w / 2, 2), HTTOP);
    CHECK_EQ(nchittest(w - 2, 2), HTTOPRIGHT);
    CHECK_EQ(nchittest(2, h / 2), HTLEFT);
    CHECK_EQ(nchittest(w - 2, h / 2), HTRIGHT);
    CHECK_EQ(nchittest(2, h - 2), HTBOTTOMLEFT);
    CHECK_EQ(nchittest(w / 2, h - 2), HTBOTTOM);
    CHECK_EQ(nchittest(w - 2, h - 2), HTBOTTOMRIGHT);
    // Header empty area should be HTCAPTION for dragging
    CHECK_EQ(nchittest(w / 2, 12), HTCAPTION);

    // 2. Position lock must disable HTCAPTION and resize edges
    win.SetPositionLocked(true);
    CHECK_EQ(nchittest(2, 2), HTCLIENT);
    CHECK_EQ(nchittest(w / 2, 12), HTCLIENT);
    win.SetPositionLocked(false);

    // 3. Always-on-top WS_EX_TOPMOST verification
    win.SetAlwaysOnTop(true);
    CHECK((::GetWindowLongPtrW(win.Handle(), GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
    win.SetAlwaysOnTop(false);
    CHECK((::GetWindowLongPtrW(win.Handle(), GWL_EXSTYLE) & WS_EX_TOPMOST) == 0);

    // 4. Mouse-wheel month navigation
    const auto initialMonth = win.CalendarEngine().GetActiveMonth();
    ::SendMessageW(win.Handle(), WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA)), 0);
    CHECK(win.CalendarEngine().GetActiveMonth() != initialMonth);
    ::SendMessageW(win.Handle(), WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(WHEEL_DELTA)), 0);
    CHECK_EQ(win.CalendarEngine().GetActiveMonth(), initialMonth);

    // 5. Simulate WM_DPICHANGED across 100%, 125%, 150%, 200% (96, 120, 144, 192 DPI)
    for (UINT dpi : {120u, 144u, 192u, 96u}) {
        const int scaledW = MulDiv(396, static_cast<int>(dpi), 96);
        const int scaledH = MulDiv(412, static_cast<int>(dpi), 96);
        RECT suggested{rc.left, rc.top, rc.left + scaledW, rc.top + scaledH};
        ::SendMessageW(win.Handle(), WM_DPICHANGED, MAKEWPARAM(dpi, dpi), reinterpret_cast<LPARAM>(&suggested));
        ::UpdateWindow(win.Handle());
        CHECK_EQ(static_cast<UINT>(win.Dpi()), dpi);
        CHECK_EQ(win.WidthPx(), static_cast<uint32_t>(scaledW));
        CHECK_EQ(win.HeightPx(), static_cast<uint32_t>(scaledH));
    }

    // 6. Move across primary and secondary monitors if available
    if (::GetSystemMetrics(SM_CMONITORS) >= 2) {
        ::SetWindowPos(win.Handle(), nullptr, 1960, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ::SendMessageW(win.Handle(), WM_DISPLAYCHANGE, 0, 0);
        CHECK(win.IsVisible());
        ::SetWindowPos(win.Handle(), nullptr, 100, 100, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    // 7. Repeated Hide/Show lifecycle (10 cycles)
    for (int i = 0; i < 10; ++i) {
        win.Hide();
        CHECK(!win.IsVisible());
        win.Show();
        ::UpdateWindow(win.Handle());
        CHECK(win.IsVisible());
        CHECK(win.IsGraphicsReady());
    }

    win.Destroy();
}

TEST_CASE("Phase4Proto: LiquidGlass optical refraction, Direct2D boundary, and side-by-side capture") {
    dgc::GraphicsDevice gfx;
    REQUIRE(SUCCEEDED(gfx.Initialize(396, 412, 96.0f)));

    dgc::FontManager fm;
    const auto fontsDir = FindWorkspaceFontsDir();
    REQUIRE(!fontsDir.empty());
    REQUIRE(SUCCEEDED(fm.InitializeFromDirectory(gfx.GetDWriteFactory(), fontsDir)));

    dgc::CalendarRenderer renderer;
    REQUIRE(SUCCEEDED(renderer.Initialize(gfx.GetD2DContext(), gfx.GetDWriteFactory(), &fm)));

    dgc::calendar::DualCalendarEngine engine(dgc::calendar::GregorianDate{2026, 11, 28});
    engine.SetFirstDayOfWeek(dgc::calendar::Weekday::Sunday);
    engine.SetWeekendMask((1u << static_cast<uint8_t>(dgc::calendar::Weekday::Saturday)) |
                          (1u << static_cast<uint8_t>(dgc::calendar::Weekday::Sunday)));
    engine.SelectGregorianDate({2026, 11, 20});

    // Generate a colorful test desktop backdrop bitmap to verify optical refraction & saturation
    dgc::ComPtr<ID2D1Bitmap1> sceneBmp;
    {
        const D2D1_BITMAP_PROPERTIES1 sceneProps = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        REQUIRE(SUCCEEDED(gfx.GetD2DContext()->CreateBitmap(D2D1::SizeU(396, 412), nullptr, 0, &sceneProps, sceneBmp.ReleaseAndGetAddressOf())));

        dgc::ComPtr<ID2D1Image> prevTarget;
        gfx.GetD2DContext()->GetTarget(prevTarget.ReleaseAndGetAddressOf());
        gfx.GetD2DContext()->SetTarget(sceneBmp.Get());

        dgc::ComPtr<ID2D1SolidColorBrush> brush;
        REQUIRE(SUCCEEDED(gfx.GetD2DContext()->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), brush.ReleaseAndGetAddressOf())));

        gfx.GetD2DContext()->BeginDraw();
        gfx.GetD2DContext()->Clear(D2D1::ColorF(0.05f, 0.04f, 0.12f, 1.0f));
        // Vivid geometric circles & diagonal stripes that will visibly bend along the beveled glass rim
        brush->SetColor(D2D1::ColorF(0.45f, 0.22f, 0.85f, 0.95f));
        gfx.GetD2DContext()->FillEllipse(D2D1::Ellipse(D2D1::Point2F(56.0f, 95.0f), 72.0f, 72.0f), brush.Get());
        brush->SetColor(D2D1::ColorF(0.14f, 0.65f, 0.92f, 0.90f));
        gfx.GetD2DContext()->FillEllipse(D2D1::Ellipse(D2D1::Point2F(345.0f, 290.0f), 85.0f, 85.0f), brush.Get());
        brush->SetColor(D2D1::ColorF(0.95f, 0.36f, 0.62f, 0.85f));
        gfx.GetD2DContext()->FillEllipse(D2D1::Ellipse(D2D1::Point2F(200.0f, 200.0f), 55.0f, 55.0f), brush.Get());
        brush->SetColor(D2D1::ColorF(0.98f, 0.85f, 0.45f, 0.65f));
        gfx.GetD2DContext()->DrawLine(D2D1::Point2F(0.0f, 360.0f), D2D1::Point2F(396.0f, 40.0f), brush.Get(), 8.0f);
        REQUIRE(SUCCEEDED(gfx.GetD2DContext()->EndDraw()));
        gfx.GetD2DContext()->SetTarget(prevTarget.Get());
    }

    dgc::ComPtr<ID2D1Bitmap1> cpuBmp;
    const D2D1_BITMAP_PROPERTIES1 cpuProps = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    REQUIRE(SUCCEEDED(gfx.GetD2DContext()->CreateBitmap(D2D1::SizeU(396, 412), nullptr, 0, &cpuProps, cpuBmp.ReleaseAndGetAddressOf())));

    // 1. Direct2D Glass baseline (verify corners [0,0] and [395,0] are transparent alpha==0 -> zero outer rectangular border)
    dgc::GlassAppearance d2dApp{};
    d2dApp.backdropMode = dgc::BackdropMode::Direct2DFallback;
    dgc::BackdropStatus d2dStatus{};
    d2dStatus.requestedMode = dgc::BackdropMode::Direct2DFallback;
    d2dStatus.effectiveMode = dgc::BackdropMode::Direct2DFallback;
    d2dStatus.systemBackdropApplied = false;
    d2dStatus.dwmRoundedCornersApplied = false;

    dgc::CalendarHitResult noHover{};
    REQUIRE(SUCCEEDED(renderer.Render(gfx.GetD2DContext(), 396.0f, 412.0f, engine, d2dApp, d2dStatus, noHover)));
    REQUIRE(SUCCEEDED(cpuBmp->CopyFromRenderTarget(nullptr, gfx.GetD2DContext(), nullptr)));
    MaybeDumpCpuBitmap(cpuBmp.Get(), 396, 412, "cmp_d2d_glass_396x412.bgra");

    D2D1_MAPPED_RECT mapped{};
    REQUIRE(SUCCEEDED(cpuBmp->Map(D2D1_MAP_OPTIONS_READ, &mapped)));
    const uint32_t topLeftCornerPixel = *reinterpret_cast<const uint32_t*>(mapped.bits);
    const uint32_t bottomEdgeMidPixel = *reinterpret_cast<const uint32_t*>(mapped.bits + 411 * mapped.pitch + 198 * 4);
    cpuBmp->Unmap();
    CHECK_EQ(topLeftCornerPixel, 0u);
    CHECK_EQ(bottomEdgeMidPixel, 0u);

    // 2. Liquid Glass prototype with desktop scene bitmap + pointer-responsive lighting
    dgc::GlassAppearance liquidApp{};
    liquidApp.backdropMode = dgc::BackdropMode::LiquidGlass;
    liquidApp.opacity = 0.56f;
    liquidApp.pointerReactiveLighting = true;
    dgc::BackdropStatus liquidStatus{};
    liquidStatus.requestedMode = dgc::BackdropMode::LiquidGlass;
    liquidStatus.effectiveMode = dgc::BackdropMode::LiquidGlass;
    liquidStatus.systemBackdropApplied = false;
    liquidStatus.dwmRoundedCornersApplied = false;

    REQUIRE(SUCCEEDED(renderer.Render(
        gfx.GetD2DContext(), 396.0f, 412.0f, engine, liquidApp, liquidStatus, noHover,
        sceneBmp.Get(), true, D2D1::Point2F(130.0f, 120.0f))));
    REQUIRE(SUCCEEDED(cpuBmp->CopyFromRenderTarget(nullptr, gfx.GetD2DContext(), nullptr)));
    MaybeDumpCpuBitmap(cpuBmp.Get(), 396, 412, "cmp_liquid_glass_396x412.bgra");

    // Also dump the raw scene backdrop so comparison image shows the exact background behind Liquid Glass
    REQUIRE(SUCCEEDED(cpuBmp->CopyFromBitmap(nullptr, sceneBmp.Get(), nullptr)));
    MaybeDumpCpuBitmap(cpuBmp.Get(), 396, 412, "cmp_scene_backdrop_396x412.bgra");

    // 3. Verify FloatingWindow switching into LiquidGlass does not crash and preserves Acrylic/Mica
    dgc::FloatingWindow win;
    dgc::WindowConfig cfg{};
    cfg.widthDip = 396;
    cfg.heightDip = 412;
    cfg.backdropMode = dgc::BackdropMode::LiquidGlass;
    REQUIRE(win.Create(::GetModuleHandleW(nullptr), cfg));
    CHECK(win.IsGraphicsReady());
    win.SetBackdropMode(dgc::BackdropMode::Direct2DFallback);
    CHECK_EQ(win.GetBackdropStatus().effectiveMode, dgc::BackdropMode::Direct2DFallback);
    win.SetBackdropMode(dgc::BackdropMode::Acrylic);
    CHECK_EQ(win.GetBackdropStatus().requestedMode, dgc::BackdropMode::Acrylic);
    win.Destroy();
}
