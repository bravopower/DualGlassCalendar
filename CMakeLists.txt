cmake_minimum_required(VERSION 3.21)

project(DualGlassCalendar
    VERSION 1.0.0
    DESCRIPTION "Native Windows Floating Dual Gregorian/Jalali Glass Calendar"
    LANGUAGES CXX RC
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for tooling and IDE diagnostics
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Static CRT linking for MSVC (/MT for Release, /MTd for Debug)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(cmake/CompilerOptions.cmake)

option(DGC_BUILD_TESTS "Build DualGlassCalendar unit tests" ON)

# ---------------------------------------------------------------------------
# Core foundation & utilities library (platform-level helpers, logging, COM)
# ---------------------------------------------------------------------------
add_library(dgc_utilities STATIC
    src/utilities/Logger.cpp
    src/utilities/StringUtils.cpp
    src/utilities/WindowsVersion.cpp
)

target_include_directories(dgc_utilities
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

dgc_apply_compiler_options(dgc_utilities)

target_link_libraries(dgc_utilities
    PUBLIC
        kernel32
        user32
)

# ---------------------------------------------------------------------------
# Dual Calendar Engine library (UI-independent Gregorian <-> Jalali engine)
# ---------------------------------------------------------------------------
add_library(dgc_calendar STATIC
    src/calendar/CalendarConverter.cpp
    src/calendar/DualCalendarEngine.cpp
)

target_include_directories(dgc_calendar
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

dgc_apply_compiler_options(dgc_calendar)

# ---------------------------------------------------------------------------
# Graphics & Composition library (DXGI, D3D11, Direct2D, DirectWrite, DComp)
# ---------------------------------------------------------------------------
add_library(dgc_graphics STATIC
    src/graphics/GraphicsDevice.cpp
    src/graphics/FontManager.cpp
    src/graphics/DesktopBackdropSampler.cpp
    src/graphics/LiquidGlassSurface.cpp
    src/graphics/CalendarRenderer.cpp
    src/graphics/TestPanelRenderer.cpp
    src/composition/CompositionHost.cpp
    src/composition/BackdropController.cpp
)

target_include_directories(dgc_graphics
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

dgc_apply_compiler_options(dgc_graphics)

target_link_libraries(dgc_graphics
    PUBLIC
        dgc_utilities
        dgc_calendar
        d3d11
        dxgi
        d2d1
        dwrite
        dcomp
        dwmapi
)

# ---------------------------------------------------------------------------
# Window & System Integration library (Win32 floating window, DPI, tray)
# ---------------------------------------------------------------------------
add_library(dgc_window STATIC
    src/window/FloatingWindow.cpp
    src/system/TrayIcon.cpp
    src/system/SingleInstance.cpp
)

target_include_directories(dgc_window
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

dgc_apply_compiler_options(dgc_window)

target_link_libraries(dgc_window
    PUBLIC
        dgc_utilities
        dgc_graphics
        user32
        gdi32
        shell32
        shcore
        dwmapi
        uxtheme
)

# ---------------------------------------------------------------------------
# Settings persistence library (nlohmann/json, Portable/Installed isolation)
# ---------------------------------------------------------------------------
add_library(dgc_settings STATIC
    src/settings/SettingsManager.cpp
)

target_include_directories(dgc_settings
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

dgc_apply_compiler_options(dgc_settings)

target_link_libraries(dgc_settings
    PUBLIC
        dgc_utilities
        dgc_graphics
        shell32
        ole32
)

# ---------------------------------------------------------------------------
# Main Application Executable
# ---------------------------------------------------------------------------
add_executable(DualGlassCalendar WIN32
    src/app/main.cpp
    src/app/Application.cpp
    resources/app.rc
)

target_include_directories(DualGlassCalendar
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

dgc_apply_compiler_options(DualGlassCalendar)

if(MINGW)
    target_link_options(DualGlassCalendar PRIVATE -municode)
endif()

target_link_libraries(DualGlassCalendar
    PRIVATE
        dgc_settings
        dgc_window
        dgc_graphics
        dgc_utilities
)

# ---------------------------------------------------------------------------
# Unit Tests & Smoke Tests
# ---------------------------------------------------------------------------
if(DGC_BUILD_TESTS)
    enable_testing()

    add_executable(dgc_tests
        tests/TestMain.cpp
        tests/TestFoundation.cpp
        tests/TestPhase1Window.cpp
        tests/TestPhase2Calendar.cpp
        tests/TestPhase3Graphics.cpp
        tests/TestPhase4ReleaseSettings.cpp
    )

    target_include_directories(dgc_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )

    dgc_apply_compiler_options(dgc_tests)

    target_link_libraries(dgc_tests
        PRIVATE
            dgc_settings
            dgc_calendar
            dgc_window
            dgc_graphics
            dgc_utilities
    )

    add_test(NAME dgc_unit_tests COMMAND dgc_tests)
endif()
