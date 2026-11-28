# Dual Glass Calendar — Development Log

## 2026-11-28 — Phase 0: Project Foundation
- Inspected environment: Windows 11 Pro (10.0.26100). Visual Studio 2022 / Windows SDK are not installed; WinLibs MinGW-w64 UCRT (`g++` 16.1.0), `cmake` 4.4.1, `ninja` 1.13.2, and `ctest` 4.4.1 are installed and verified.
- Created modular CMake project structure (`src/`, `include/`, `resources/`, `data/`, `tests/`, `installer/`, `docs/`).
- Configured `cmake/CompilerOptions.cmake` with C++20, Unicode, strict warnings, MSVC `/MT` support, and MinGW static libgcc/libstdc++ linkage.
- Implemented `ComPtr`, `HResult`, `StringUtils`, `WindowsVersion` (`RtlGetVersion`), thread-safe `Logger`, and lightweight C++20 `TestFramework`.

## 2026-11-28 — Phase 1: Native Floating Window
- Implemented `GraphicsDevice` using D3D11 (`D3D11_CREATE_DEVICE_BGRA_SUPPORT`), `IDXGIFactory2::CreateSwapChainForComposition` (`DXGI_FORMAT_B8G8R8A8_UNORM`, `DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL`, `DXGI_ALPHA_MODE_PREMULTIPLIED`), `ID2D1DeviceContext`, and `IDWriteFactory`.
- Implemented `CompositionHost` (`IDCompositionDevice`, `IDCompositionTarget`, `IDCompositionVisual`) bound to the composition swap chain.
- Implemented `BackdropController` supporting Windows 11 `DWMWA_SYSTEMBACKDROP_TYPE` (Acrylic, Mica, Mica Alt), Windows 10 `SetWindowCompositionAttribute` Acrylic fallback, and Direct2D glass fallback.
- Implemented `FloatingWindow` (`WS_POPUP`, `WS_EX_NOREDIRECTIONBITMAP`, edge resizing, `HTCAPTION` drag, `WM_DPICHANGED`, multi-monitor recovery, context menu, and event-driven `WM_PAINT` rendering).
- Implemented `TrayIcon` (with `TaskbarCreated` recovery), `SingleInstance`, `Application`, and Phase 1 `TestPanelRenderer`.
- Verified static linkage (`-static` on MinGW removes `libwinpthread-1.dll` dependency; `DualGlassCalendar.exe` imports only Windows OS DLLs).
- Verified live startup on Windows 11 Build 26100: D3D11 + DXGI SwapChainForComposition + Direct2D + DirectComposition + `DWMWA_SYSTEMBACKDROP_TYPE` Acrylic initialized cleanly. Fixed `TaskbarCreated` callback dispatch and deferred tray creation gracefully when `Shell_TrayWnd` is absent in headless test sessions.

## 2026-11-28 — Phase 2: Dual Calendar Engine
- Implemented UI-independent `dgc_calendar` library (`CalendarTypes.hpp`, `CalendarConverter`, `DualCalendarEngine`) with zero Direct2D/Win32 UI dependencies.
- Ported Borkowski / `jalaali-js` Gregorian <-> Jalali conversion to C++20, cross-checked against `.NET System.Globalization.PersianCalendar` across 1200–1600 SH (100% agreement on 1200–1501 SH / 1821–2123 CE; documented 1502–1503 SH / 2123–2124 CE break-table divergence).
- Implemented leap-year & month-length calculations, Gregorian/Jalali navigation, today detection, date selection, 6x7 dual-date grid builder, ISO/Jalali week numbers, and localized month/weekday/numeral helpers.
- Added comprehensive Phase 2 unit tests including an exhaustive 110,000+ day bijection test over 1200–1501 SH.

## 2026-11-28 — Phase 3: Glassmorphism Calendar Interface
- Bundled standard `Vazirmatn` v33.003 (`Regular`, `Medium`, `SemiBold`, `Bold` + `OFL.txt`) in `resources/fonts/` and embedded as `RCDATA` in `resources/app.rc`.
- Implemented `FontManager` with an in-memory DirectWrite Private Font Collection (`IDWriteFontCollectionLoader` / `IDWriteFontFileLoader` / `IDWriteFontFileStream`), RTL configuration, and `IDWriteFontFallback` support.
- Implemented `GlassAppearance` and `CalendarRenderer` matching the supplied Dark Glass reference (`media_1795849928581_4d8dff6c.jpg`), displaying prominent Gregorian dates with smaller RTL Persian Jalali dates underneath, white Today pill, frosted Selected pill, tiled noise texture, specular border, cached `IDWriteTextLayout`s, and temporary Phase 3 appearance controls.
- Integrated `CalendarRenderer`, mouse wheel month navigation, partial hover invalidation, context menu controls, and hide-to-tray resource trimming into `FloatingWindow` while preserving `TestPanelRenderer`.
- Phase 3 Final Validation & Visual Refinement:
  - Fixed Jalali-primary header hierarchy (`headerTitleFaFormat_` 20 DIP / `headerYearFaFormat_` 13.5 DIP / `headerSubEnFormat_` 11.4 DIP), flush-left RTL alignment for Persian subtitle (`DWRITE_TEXT_ALIGNMENT_TRAILING` in RTL), and `tm.left + tm.width` year offset.
  - Elevated Persian date contrast (`0.68` alpha on normal days, `0.26` out-of-month, `0.92` on Today pill), set `opacity = 0.68f` / `borderOpacity = 0.26f`, and kept `showCurrentWeekHighlight = false` by default to match the clean reference grid.
  - Added `--allow-multiple` CLI opt-in for automated benchmarking while keeping single-instance enforcement by default.
  - Verified 20/20 CTest unit tests (including 8-edge/caption `WM_NCHITTEST`, `PositionLocked`, `AlwaysOnTop`, `WM_MOUSEWHEEL`, `WM_DPICHANGED` 100–200%, 2-monitor move, and 10× hide/show).
  - Measured live Release `DualGlassCalendar.exe`: 5-run startup avg `55.2 ms`; 30s idle Working Set `54.97 MB`, Private Bytes `41.37 MB`, GPU Dedicated `8.78 MB`, GPU Shared `2.72 MB`; 60s idle CPU `15.62 ms` (`0.026%` of 1 logical core, `0.0033%` across 8 logical processors); 20× hide/show Working Set `55.18 MB` / Private Bytes `42.31 MB`.
  - Refined DWM corner handling (`DWMWCP_ROUND` on Windows 11 with null `HRGN` and 8 DIP aligned Direct2D border) to preserve natural DWM outer shadow and anti-aliased corners; `Direct2DFallback` retains full adjustable `cornerRadiusDip` (`20` DIP default).

## 2026-11-28 — Phase 4: Liquid Glass Material Prototype & Direct2D Boundary Fix
- Fixed the extra rectangular outer border in `Direct2D Glass` (`BackdropController.cpp`): suppressed DWM border color (`DWMWA_BORDER_COLOR = DWMWA_COLOR_NONE`) in all modes, disabled DWM box rounding (`DWMWCP_DONOTROUND`) for `Direct2DFallback`, and increased `outerMargin` from `10.0` to `14.0` DIP so the Direct2D multi-layer drop shadow never clips against the swap-chain boundary.
- Investigated optical refraction options on Windows 10/11 (`D2D1GaussianBlur`, `D2D1Saturation`, `D2D1DisplacementMap`, `IDXGIOutputDuplication` + `WDA_EXCLUDEFROMCAPTURE`, and hybrid DWM Acrylic fallback).
- Implemented `DesktopBackdropSampler` (on-demand GPU desktop crop using `WDA_EXCLUDEFROMCAPTURE` + `IDXGIOutputDuplication` on `Show`, `WM_EXITSIZEMOVE`, `WM_DISPLAYCHANGE`, with graceful fallback when `DuplicateOutput` returns `E_ACCESSDENIED`).
- Implemented `LiquidGlassSurface` with cached analytical rounded-rect SDF bevel normal map (refraction confined to the outer 18 DIP rim so calendar text stays sharp), cached GPU `GaussianBlur -> Saturation -> DisplacementMap` graph, inner shadow depth, dual specular/chromatic rim highlights, and event-driven pointer-responsive radial lighting.
- Verified 21/21 CTest unit tests in Debug and Release (`0.78 s`) and generated side-by-side comparison screenshot (`docs/screenshots/phase4_liquid_glass_comparison.png`).

## 2026-11-28 — Release Engineering v1.0.0
- Added `SettingsManager` (`nlohmann/json` v3.11.3) with automatic Portable (`.\portable-data\`) vs Installed (`%APPDATA%\DualGlassCalendar\`) isolation, atomic `MoveFileExW` saves, schema clamping, and `.corrupt` recovery.
- Added `VS_VERSION_INFO` (`1.0.0.0`) to `resources/app.rc`, `LICENSE` (MIT), and `resources/defaults/default_settings.json`.
- Created Inno Setup 6.7.3 installer (`installer/DualGlassCalendar.iss` -> `release/DualGlassCalendar-Setup-1.0.0.exe`) and Portable ZIP (`release/DualGlassCalendar-Portable-1.0.0.zip`), plus `SHA256SUMS.txt` and `RELEASE_NOTES.txt`.
- Verified 23/23 CTest unit tests in Debug and Release, plus end-to-end Portable isolation, SingleInstance, fresh per-user install, upgrade with settings preservation, single HKCU startup entry, and clean uninstall preserving `%APPDATA%\DualGlassCalendar\`.
