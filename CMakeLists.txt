cmake_minimum_required(VERSION 3.25)

project(ShakeCursor
    VERSION 0.1.0
    DESCRIPTION "Shake the mouse to quickly locate the cursor."
    LANGUAGES CXX RC
)

if(NOT WIN32)
    message(FATAL_ERROR "ShakeCursor targets Windows 10/11 only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SHAKECURSOR_BUILD_TESTS "Build unit tests with GoogleTest" ON)

# Helper function for strict per-target warning flags (no global overrides).
function(shakecursor_apply_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wshadow
        )
    endif()
endfunction()

# Single source of truth for application version, Windows metadata, and installer.
set(APP_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.ico")
set(APP_MANIFEST_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.manifest")
set(RELEASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/release")
set(STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/stage")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/include/core/AppVersion.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/core/AppVersion.h"
    @ONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/app.rc"
    @ONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/installer/ShakeToFindCursor.nsi.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/ShakeToFindCursor.nsi"
    @ONLY
)

# Platform-independent core abstractions (no Win32 headers required).
add_library(shake_input_core INTERFACE)
target_include_directories(shake_input_core INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_compile_features(shake_input_core INTERFACE cxx_std_20)

# Pure C++20 Shake Detection Engine (zero Win32 dependencies).
add_library(shake_detection STATIC
    src/detection/MicroBinBuffer.cpp
    src/detection/ShakeDetector.cpp
)
target_link_libraries(shake_detection PUBLIC shake_input_core)
shakecursor_apply_warnings(shake_detection)

# Windows platform & Raw Input foundation library.
add_library(shake_platform STATIC
    src/diagnostics/Logger.cpp
    src/platform/windows/MonotonicClock.cpp
    src/platform/windows/Win32MessageWindow.cpp
    src/platform/windows/MagnificationCursorVisibility.cpp
    src/platform/windows/SingleInstanceGuard.cpp
    src/platform/windows/StartupManager.cpp
    src/input/MouseTracker.cpp
    src/core/Application.cpp
)
target_include_directories(shake_platform PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(shake_platform PUBLIC
    shake_input_core
    user32
    advapi32
)
target_compile_definitions(shake_platform PUBLIC
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
    _WIN32_WINNT=0x0A00
)
shakecursor_apply_warnings(shake_platform)

# Pure C++20 user settings model, validation, and JSON parser/serializer.
add_library(shake_config STATIC
    src/core/UserSettings.cpp
    src/core/SettingsStore.cpp
)
target_include_directories(shake_config PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(shake_config PUBLIC
    shake_detection
    shake_overlay_core
    shake_platform
)
shakecursor_apply_warnings(shake_config)

# Native Win32 system tray icon and settings UI.
add_library(shake_ui STATIC
    src/ui/TrayIcon.cpp
    src/ui/SettingsWindow.cpp
)
target_include_directories(shake_ui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(shake_ui PUBLIC
    shake_config
    shell32
    gdi32
    comctl32
)
shakecursor_apply_warnings(shake_ui)

# Pure C++20 overlay animation state machine (zero Win32/D3D dependencies).
add_library(shake_overlay_core STATIC
    src/rendering/OverlayAnimation.cpp
)
target_link_libraries(shake_overlay_core PUBLIC shake_input_core)
shakecursor_apply_warnings(shake_overlay_core)

# Windows GPU cursor overlay renderer (D3D11 + DXGI + Direct2D 1.1 + DirectComposition).
add_library(shake_rendering STATIC
    src/rendering/CursorOverlayRenderer.cpp
)
target_include_directories(shake_rendering PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(shake_rendering PUBLIC
    shake_overlay_core
    shake_platform
    d3d11
    d2d1
    dxgi
    dcomp
    shcore
)
shakecursor_apply_warnings(shake_rendering)

# Main native Windows executable (hidden message-only window, tray icon, no console).
add_executable(shake_cursor WIN32
    src/core/main.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/app.rc"
)
target_link_libraries(shake_cursor PRIVATE shake_platform shake_detection shake_rendering shake_config shake_ui)
if(MINGW)
    # Self-contained release binary: statically link GCC/libstdc++/winpthread
    # runtimes so users NEVER need MSYS2 installed.
    target_link_options(shake_cursor PRIVATE -municode -static -static-libgcc -static-libstdc++)
endif()
shakecursor_apply_warnings(shake_cursor)

# Console diagnostic / integration test executable for verifying live Raw Input.
add_executable(raw_input_diag
    src/diag/raw_input_diag.cpp
)
target_link_libraries(raw_input_diag PRIVATE shake_platform)
shakecursor_apply_warnings(raw_input_diag)

# Console diagnostic executable for verifying live ShakeDetector calibration.
add_executable(shake_detector_diag
    src/diag/shake_detector_diag.cpp
)
target_link_libraries(shake_detector_diag PRIVATE shake_platform shake_detection)
shakecursor_apply_warnings(shake_detector_diag)

# Console diagnostic executable for verifying live GPU CursorOverlayRenderer.
add_executable(overlay_diag
    src/diag/overlay_diag.cpp
)
target_link_libraries(overlay_diag PRIVATE shake_platform shake_detection shake_rendering)
shakecursor_apply_warnings(overlay_diag)

# Embed application manifest (PerMonitorV2, asInvoker) on MSVC (MinGW embeds via app.rc).
if(MSVC)
    target_sources(shake_cursor PRIVATE resources/app.manifest)
    target_sources(raw_input_diag PRIVATE resources/app.manifest)
endif()

if(SHAKECURSOR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
