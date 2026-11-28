<div align="center">

# Dual Glass Calendar

**Native C++20 Floating Windows Desktop Calendar — Simultaneous Gregorian & Persian (Jalali) with Dark Glass & Liquid Glass UI**

**تقویم شناور بومی ویندوز (C++20) — نمایش هم‌زمان تاریخ میلادی و هجری شمسی با طراحی شیشه‌ای تاریک و Liquid Glass**

[English](#-english-documentation) • [فارسی](#-مستندات-فارسی)

</div>

---

## Preview | پیش‌نمایش

<p align="center">
  <img src="docs/screenshots/phase3_default.png" alt="Dual Glass Calendar - Gregorian Primary" width="280" />
  <img src="docs/screenshots/phase3_jalali_primary.png" alt="Dual Glass Calendar - Jalali Primary RTL" width="280" />
  <img src="docs/screenshots/phase3_quick_controls.png" alt="Dual Glass Calendar - Quick Appearance Controls" width="280" />
</p>

<p align="center">
  <img src="docs/screenshots/phase4_liquid_glass_comparison.png" alt="Direct2D Glass vs Liquid Glass Prototype" width="760" />
</p>

---

## 🇬🇧 English Documentation

### Overview
**Dual Glass Calendar** is a lightweight, native Windows 10/11 desktop widget written in modern **C++20** using **Win32**, **Direct3D 11**, **DXGI Flip-Model Swap Chain**, **Direct2D 1.1**, **DirectWrite**, and **DirectComposition** — with zero Chromium, Electron, WebView, or heavy runtime frameworks.

It uses an event-driven rendering architecture (no continuous 60 Hz polling loop), delivering ultra-low idle CPU usage, responsive dragging/resizing, and simultaneous Gregorian and Persian (Jalali) calendar synchronization.

### Key Features
- **Simultaneous Dual Calendar:** Large, prominent primary dates with synchronized secondary dates underneath (`28` / `۷ آذر`), switchable between **Gregorian-primary** and **Jalali-primary** modes.
- **Verified Jalali Engine:** Ported from the Borkowski / `jalaali-js` algorithm and cross-validated 100% against `.NET PersianCalendar` across `1200–1501 SH` (`1821–2123 CE`), including `1399`, `1403`, and `1408` leap years.
- **Five Glass Backdrop Modes:**
  - **Acrylic** (`DWMWA_SYSTEMBACKDROP_TYPE` on Windows 11, `SetWindowCompositionAttribute` fallback on Windows 10)
  - **Mica** & **Mica Alt** (Windows 11 22H2+)
  - **Direct2D Glass** (per-pixel premultiplied alpha rounded card with frosted gradient, micro-noise grain, specular 1px border, and soft outer drop shadow)
  - **Liquid Glass (Prototype)** (GPU `GaussianBlur` → `Saturation` → `DisplacementMap` using an analytical SDF bevel normal map confined to the outer 18 DIP rim so text remains sharp, inner shadow depth, chromatic specular highlights, and pointer-responsive lighting)
- **Bundled Persian Typography:** Embeds standard **Vazirmatn v33.003** (`Regular`, `Medium`, `SemiBold`, `Bold`) via an in-memory DirectWrite Private Font Collection (`IDWriteFontCollectionLoader`) — no system font installation required — with RTL shaping, mixed Persian/English layout, `IDWriteFontFallback`, and Persian (`۰–۹`) / Latin (`0–9`) numeral toggle.
- **Desktop Integration:** Per-Monitor V2 DPI awareness, 8-edge resizing, smooth `HTCAPTION` dragging, Always-on-Top, Lock Position, System Tray icon with `TaskbarCreated` recovery, Single-Instance protection, multi-monitor off-screen recovery, and atomic `nlohmann/json` settings persistence.

### Download & Installation (`v1.0.0`)
Download from the **GitHub Releases** page:
- **Installer (`DualGlassCalendar-Setup-1.0.0.exe`):** Per-user Windows installer (`%LOCALAPPDATA%\Programs\DualGlassCalendar`, no administrator rights required). Includes Start Menu shortcut, optional Desktop shortcut, optional Windows startup checkbox (unchecked by default), upgrade preservation, and clean uninstaller. Settings are stored in `%APPDATA%\DualGlassCalendar\settings.json`.
- **Portable (`DualGlassCalendar-Portable-1.0.0.zip`):** Extract anywhere and run `DualGlassCalendar.exe`. Includes `portable.flag` so all settings and logs stay self-contained in `.\portable-data\` without touching `%APPDATA%` or the Registry.

> **Note on Windows SmartScreen:** `v1.0.0` binaries are not Authenticode code-signed yet, so Windows SmartScreen may show an *"Unknown publisher"* notice. Always verify the SHA-256 checksum against `SHA256SUMS.txt` before running.

### Controls & Interactions
- **Move:** Drag from the header or any empty glass area.
- **Resize:** Drag any of the 8 window edges or corners.
- **Change Month:** Click `<` / `>` chevrons or scroll the **mouse wheel**.
- **Select Date / Jump to Today:** Click any day cell, or click the **Today** pill.
- **Quick Appearance Controls:** Click the top-right sliders icon to cycle Backdrop, Tint, Size (`Compact` / `Standard` / `Expanded`), Opacity, and Corner Radius.
- **Context Menu:** Right-click the widget or system tray icon for Primary Calendar, Week Start (`Sunday` / `Monday` / `Saturday`), Persian/Latin numerals, Always-on-Top, Lock Position, Minimize to Tray, and Exit.

### System Requirements & Limitations
- **Target OS:** Windows 10 version 2004 (Build 19041) or newer, or Windows 11 (`x64`).
- **Graphics:** Direct3D 11 capable GPU (with automatic WARP fallback).
- **Platform Notes:**
  - `Mica` / `Mica Alt` require Windows 11 22H2 (Build 22621+).
  - Live `Liquid Glass` desktop refraction uses `WDA_EXCLUDEFROMCAPTURE` + `IDXGIOutputDuplication` on local single-adapter desktops and automatically falls back to Hybrid Acrylic + optical bezel lighting in RDP, isolated desktops, or hybrid-GPU configurations.
  - Built and tested on Windows 11 Pro (`10.0.26100`); physical Windows 10 and clean separate-VM tests are pending user verification.

### Project Structure
```text
DualGlassCalendar/
├── CMakeLists.txt
├── LICENSE                     # MIT License
├── README.md
├── cmake/                      # Compiler & static CRT / linkage options
├── docs/                       # DEVLOG, FEATURES, screenshots
├── include/dgc/                # Public headers (app, calendar, composition, graphics, settings, system, utilities, window)
├── installer/                  # Inno Setup 6 script (DualGlassCalendar.iss) & Portable README
├── release/                    # Release notes & SHA-256 checksums
├── resources/                  # app.rc, app.manifest, app.ico, Vazirmatn TTFs + OFL.txt, default_settings.json
├── src/                        # Modular C++20 implementation
├── tests/                      # Unit & integration tests (23 CTest cases)
└── third_party/nlohmann/       # nlohmann/json v3.11.3 single-header
```

### Build from Source
**Requirements:** CMake 3.21+, C++20 (`x64`) via **Visual Studio 2022** (MSVC `/MT`) or **MinGW-w64 UCRT** (`g++` 14+/16+ with Ninja & `-static`).

#### MinGW-w64 + Ninja
> *Note:* If your workspace folder path contains non-ASCII characters (such as `S:\تاریخ`), Ninja/Make may fail on ANSI `chdir`. Run via an ASCII NTFS junction (e.g., `cmd /c mklink /J %TEMP%\dgc_ws "S:\تاریخ"`).
```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure
```

#### Visual Studio 2022
```powershell
cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64
cmake --build build-vs --config Release
ctest --test-dir build-vs -C Release --output-on-failure
```

---

## 🇮🇷 مستندات فارسی

### معرفی پروژه
**Dual Glass Calendar (تقویم شیشه‌ای دوزبانه)** یک ویجت تقویم شناور، سبک و کاملاً بومی برای دسکتاپ **ویندوز ۱۰ و ۱۱** است که با **C++20** و رابط‌های گرافیکی بومی ویندوز (**Win32 API**، **Direct3D 11**، **DXGI Flip-Model Swap Chain**، **Direct2D 1.1**، **DirectWrite** و **DirectComposition**) پیاده‌سازی شده و هیچ وابستگی به Electron، WebView، Chromium یا فریم‌ورک‌های سنگین ندارد.

معماری رندر برنامه کاملاً **رویدادمحور (Event-Driven)** است (بدون حلقه دائمی ۶۰ فریم‌برثانیه در حالت بیکاری) تا کمترین مصرف CPU و حافظه را روی دسکتاپ داشته باشد.

### ویژگی‌های کلیدی
- **نمایش هم‌زمان تقویم میلادی و هجری شمسی:** نمایش عدد بزرگ تاریخ اصلی در بالا و تاریخ معادل کوچک‌تر در پایین (`28` / `۷ آذر`) با امکان تغییر تقویم اصلی بین **میلادی** و **شمسی**.
- **موتور دقیق تبدیل تاریخ:** پیاده‌سازی‌شده بر اساس الگوریتم معتبر **Borkowski / jalaali-js** و راستی‌آزمایی‌شده به‌صورت صددرصدی در بازه **۱۲۰۰ تا ۱۵۰۱ هجری شمسی** (۱۸۲۱ تا ۲۱۲۳ میلادی)، شامل سال‌های کبیسه ۱۳۹۹، ۱۴۰۳ و ۱۴۰۸.
- **۵ حالت ظاهر شیشه‌ای:**
  - **Acrylic** (افکت تار و شیشه‌ای بومی ویندوز ۱۱ و ۱۰)
  - **Mica** و **Mica Alt** (پشتیبانی در ویندوز ۱۱ نسخه 22H2 به بعد)
  - **Direct2D Glass** (رندر شیشه تاریک تمام‌نرم‌افزاری با آلفای پیکسلی، سایه نرم بیرونی، نویز ظریف شیشه و لبه‌های گرد آنتی‌الیاس)
  - **Liquid Glass (نسخه آزمایشی)** (الهام‌گرفته از شیشه اپتیکی با شکست نور در لبه‌های خمیده از طریق `GaussianBlur` + `Saturation` + `DisplacementMap` روی نقشه نرمال SDF، سایه‌های داخلی عمق‌دار، درخشش دوگانه لبه و نورپردازی واکنش‌گر به حرکت ماوس)
- **تایپوگرافی استاندارد فارسی (فونت وزیرمتن):** فونت **Vazirmatn v33.003** (وزن‌های Regular، Medium، SemiBold، Bold) به‌صورت کامل داخل فایل اجرایی (`DirectWrite Private Font Collection`) تعبیه شده است و بدون نیاز به نصب فونت روی ویندوز، متن فارسی راست‌چین (`RTL`)، اعداد فارسی (`۰–۹`) و لاتین (`0–9`) و متون ترکیبی فارسی/انگلیسی را به‌درستی رندر می‌کند.
- **یکپارچگی کامل با ویندوز:** پشتیبانی از DPI پویا (Per-Monitor V2)، تغییر اندازه از تمام ۸ لبه و گوشه، جابه‌جایی روان با کشیدن، گزینه **Always on Top**، قفل موقعیت (**Lock Position**)، آیکون **System Tray** با بازیابی خودکار پس از ریستارت Explorer، جلوگیری از اجرای هم‌زمان چند نسخه (**Single Instance**)، و ذخیره امن تنظیمات با فرمت JSON.

### راهنمای نصب و اجرا (`v1.0.0`)
فایل‌های انتشار را از بخش **Releases** در گیت‌هاب دریافت کنید:
- **نسخه نصبی (`DualGlassCalendar-Setup-1.0.0.exe`):** نصب برای کاربر جاری در `%LOCALAPPDATA%\Programs\DualGlassCalendar` (بدون نیاز به دسترسی ادمین)، دارای میانبر منوی استارت، گزینه اختیاری دسکتاپ، گزینه اختیاری اجرا هنگام بالا آمدن ویندوز (در حالت پیش‌فرض غیرفعال)، و حفظ تنظیمات هنگام آپدیت و حذف برنامه. تنظیمات در `%APPDATA%\DualGlassCalendar\settings.json` ذخیره می‌شوند.
- **نسخه پرتابل (`DualGlassCalendar-Portable-1.0.0.zip`):** بدون نیاز به نصب؛ کافیست فایل فشرده را در هر پوشه‌ای اکسترکت و `DualGlassCalendar.exe` را اجرا کنید. وجود فایل `portable.flag` باعث می‌شود تمام تنظیمات و لاگ‌ها فقط در پوشه `.\portable-data\` ذخیره شوند و هیچ تغییری در `%APPDATA%` یا رجیستری ویندوز ایجاد نشود.

> **نکته درباره هشدار SmartScreen ویندوز:** فایل‌های نسخه `v1.0.0` هنوز دارای امضای دیجیتال (Code Signing Certificate) نیستند؛ بنابراین ممکن است ویندوز هنگام اجرا پیام *"Unknown publisher"* نمایش دهد. پیش از اجرا حتماً مقدار **SHA-256** فایل را با فایل `SHA256SUMS.txt` تطبیق دهید.

### راهنمای کاربری و کنترل‌ها
- **جابه‌جایی:** روی هدر یا فضای خالی شیشه‌ای کلیک و درگ کنید.
- **تغییر اندازه:** از تمام لبه‌ها و گوشه‌های پنجره بکشید.
- **تغییر ماه:** از دکمه‌های `<` و `>` یا **اسکرول ماوس (Mouse Wheel)** استفاده کنید.
- **انتخاب روز و بازگشت به امروز:** روی هر روز کلیک کنید یا دکمه **Today** را بزنید.
- **تنظیمات سریع ظاهر:** روی آیکون اسلایدر در گوشه بالا-راست کلیک کنید تا حالت پس‌زمینه، رنگ، اندازه (`Compact` / `Standard` / `Expanded`)، شفافیت و گردی گوشه‌ها را تغییر دهید.
- **منوی راست‌کلیک:** تغییر تقویم اصلی (میلادی/شمسی)، روز شروع هفته (یکشنبه/دوشنبه/شنبه)، اعداد فارسی/انگلیسی، همیشه در بالا، قفل موقعیت، کوچک‌کردن در سینی سیستم و خروج.

### پیش‌نیازها و محدودیت‌های شناخته‌شده
- **سیستم‌عامل:** ویندوز ۱۰ نسخه 2004 (Build 19041) یا بالاتر، و ویندوز ۱۱ (۶۴ بیتی `x64`).
- **کارت گرافیک:** پشتیبانی از Direct3D 11 (با پشتیبانی خودکار از WARP در صورت نبود درایور سخت‌افزاری).
- **نکات فنی:**
  - حالت‌های `Mica` و `Mica Alt` نیازمند ویندوز ۱۱ نسخه 22H2 (Build 22621+) هستند.
  - شکست نور زنده در `Liquid Glass` از `WDA_EXCLUDEFROMCAPTURE` و `IDXGIOutputDuplication` استفاده می‌کند؛ در محیط‌هایی مثل Remote Desktop (RDP) یا برخی لپ‌تاپ‌های دوگرافیکه که Desktop Duplication در دسترس نیست، برنامه به‌طور خودکار به حالت ترکیبی `Acrylic` + لبه‌های اپتیکی سوییچ می‌کند.

### لایسنس‌ها | Licenses
- **Application Source Code:** [MIT License](LICENSE)
- **Vazirmatn Font:** SIL Open Font License 1.1 ([resources/fonts/OFL.txt](resources/fonts/OFL.txt))
- **nlohmann/json:** MIT License (`third_party/nlohmann/json.hpp`)
