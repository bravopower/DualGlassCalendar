# Dual Glass Calendar — Feature Status

## Completed (Phase 0 & Phase 1)
- [x] CMake C++20 project structure (MSVC `/MT` & MinGW static UCRT ready)
- [x] Thread-safe file + debug logger (`%LOCALAPPDATA%\DualGlassCalendar\logs\app.log`)
- [x] `ComPtr`, `FormatHResult`, `IsDeviceLostHResult`, `Utf8ToWide` / `WideToUtf8`
- [x] `RtlGetVersion`-based Windows 10 / Windows 11 feature detection
- [x] Lightweight C++20 unit test runner + `ctest` integration
- [x] DXGI Flip-Model Composition SwapChain (`B8G8R8A8_UNORM`, `PREMULTIPLIED`)
- [x] Direct2D 1.1 `ID2D1DeviceContext` + DirectWrite + DirectComposition visual tree
- [x] Device-loss recovery (`DXGI_ERROR_DEVICE_REMOVED` / `RESET` / `D2DERR_RECREATE_TARGET`)
- [x] Borderless `FloatingWindow` with `WS_EX_NOREDIRECTIONBITMAP`
- [x] Smooth dragging, 8-edge resizing, position lock, always-on-top, Per-Monitor V2 DPI scaling
- [x] Multi-monitor off-screen recovery
- [x] `BackdropController`: Win11 Acrylic / Mica / Mica Alt + Win10 Acrylic + Direct2D Glass fallback
- [x] System tray icon (`TaskbarCreated` recovery), context menu, single-instance guard
- [x] Phase 1 interactive visual test panel
- [x] Phase 2: UI-independent Dual Calendar Engine (`CalendarConverter`, `DualCalendarEngine`)
  - [x] Bidirectional Gregorian <-> Jalali conversion (Borkowski / `jalaali-js`, verified 1200–1501 SH)
  - [x] Leap years & month lengths (including 1399, 1403, 1408)
  - [x] Month navigation, today detection, selection state, 6x7 dual-date grid, week numbers, Persian numerals
- [x] Phase 3: Glassmorphism Calendar Interface
  - [x] Bundled `Vazirmatn` v33.003 + `OFL.txt` via DirectWrite Private Font Collection (in-memory `RCDATA` + fallback)
  - [x] Reference-inspired Dark Glass card (`CalendarRenderer` with frosted gradient sheen, tiled noise, specular 1px rim, soft outer shadow)
  - [x] Dual Gregorian + Jalali 7-column calendar cells with cached `IDWriteTextLayout` objects
  - [x] Today white pill, selected frosted pill, hover highlight, weekend tint, out-of-month dimming
  - [x] Mouse wheel & chevron month navigation, Today button, date selection, and temporary Phase 3 quick appearance controls
- [x] Phase 4 Prototype: Liquid Glass Optical Material + Direct2D Glass Boundary Fix
  - [x] Eliminated duplicate outer rectangular border in `Direct2D Glass` (`DWMWCP_DONOTROUND` + `DWMWA_COLOR_NONE` + 14 DIP shadow margin)
  - [x] `LiquidGlassSurface`: GPU `GaussianBlur` + `Saturation` + `DisplacementMap` (SDF bevel normal map), inner shadows, dual specular/chromatic rim, pointer-responsive lighting
  - [x] `DesktopBackdropSampler`: event-driven `WDA_EXCLUDEFROMCAPTURE` + `IDXGIOutputDuplication` with Hybrid Acrylic fallback
- [x] Release Engineering v1.0.0
  - [x] `SettingsManager` (`nlohmann/json`): `%APPDATA%\DualGlassCalendar\` vs `.\portable-data\` isolation, atomic saves, corrupt recovery
  - [x] Inno Setup per-user installer (`release/DualGlassCalendar-Setup-1.0.0.exe`) with upgrade, uninstaller, optional desktop & startup tasks
  - [x] Self-contained Portable ZIP (`release/DualGlassCalendar-Portable-1.0.0.zip`), `SHA256SUMS.txt`, and `RELEASE_NOTES.txt`

## Pending (Future Phases)
- [ ] Phase 4 Full: Custom Direct2D Settings Window + `nlohmann/json` persistence (pending Liquid Glass prototype review)
- [ ] Phase 5: Global hotkey, Windows startup registry, multi-monitor polish
- [ ] Phase 6: Holiday JSON datasets, daily notes, theme profiles, optional clock
- [ ] Phase 7: Profiling, regression suite, portable ZIP, Inno Setup installer
