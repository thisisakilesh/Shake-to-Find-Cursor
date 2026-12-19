# Phase 2 — Implementation Summary

## Overview

Phase 2 delivers the standalone native Windows C++20 Raw Input foundation for **Shake-to-Find Cursor**. It strictly excludes shake detection, scoring, overlays, rendering, animation, system tray UI, settings UI, startup registration, and persistence.

```text
Windows HID Mouse
   │
   ▼ WM_INPUT (hidden HWND_MESSAGE)
Win32MessageWindow
   │
   ▼
MouseTracker (GetRawInputData)
   │
   ▼ normalized MouseMovementEvent (no RAWINPUT leakage)
MouseEventDispatcher (IMouseInput)
   │
   ▼
Registered IMouseInputObserver (e.g. raw_input_diag)
```

## Components Implemented

| Component | Path | Responsibility |
|---|---|---|
| `MouseMovementEvent` | `include/input/MouseMovementEvent.h` | Platform-independent event struct (`deltaX`, `deltaY`, `timestampNs`, `absolute`, `virtualDesktop`, `buttonState`) and `MouseButton` bitmask helpers. |
| `IMouseInput` / `IMouseInputObserver` / `MouseEventDispatcher` | `include/input/IMouseInput.h` | Clean observer interface with duplicate rejection, null rejection, and re-entrant safe removal during dispatch. |
| `MouseTracker` | `include/input/MouseTracker.h`, `src/input/MouseTracker.cpp` | Windows Raw Input adapter (`RIDEV_INPUTSINK`, `GetRawInputData`, button-state tracking, `RAWINPUT` hidden completely from public headers). |
| `Win32MessageWindow` | `include/platform/windows/Win32MessageWindow.h`, `src/platform/windows/Win32MessageWindow.cpp` | RAII hidden message-only window (`HWND_MESSAGE`), class registration/unregistration, `GWLP_USERDATA` routing, exception firewall around `WndProc`. |
| `MonotonicClock` | `include/platform/windows/MonotonicClock.h`, `src/platform/windows/MonotonicClock.cpp` | High-resolution monotonic clock using `QueryPerformanceCounter` with overflow-safe nanosecond conversion. |
| `Logger` | `include/diagnostics/Logger.h`, `src/diagnostics/Logger.cpp` | Level-filtered diagnostic logger (`Error`, `Warn`, `Info`, `Debug`), `OutputDebugStringA`, optional stderr mirroring, Win32 error formatting. |
| `ApplicationConfig` / `Application` | `include/core/ApplicationConfig.h`, `include/core/Application.h`, `src/core/Application.cpp` | `PerMonitorV2` DPI setup, hidden window + `MouseTracker` lifecycle, event-driven `GetMessageW` loop, graceful shutdown. |
| `shake_cursor` | `src/core/main.cpp` | Native GUI-subsystem (`WIN32`) entry point (no console window). |
| `raw_input_diag` | `src/diag/raw_input_diag.cpp` | Console integration diagnostic harness (`--duration`, `--limit`) verifying live Raw Input delivery. |

## Win32 APIs Used

- `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`
- `RegisterClassExW`, `UnregisterClassW`, `CreateWindowExW(HWND_MESSAGE)`, `DestroyWindow`, `DefWindowProcW`
- `GetMessageW`, `TranslateMessage`, `DispatchMessageW`, `PostMessageW`, `PostQuitMessage`
- `RegisterRawInputDevices`, `GetRawInputData`
- `QueryPerformanceFrequency`, `QueryPerformanceCounter`
- `OutputDebugStringA`, `FormatMessageA`, `LocalFree`
- `SetConsoleCtrlHandler` (diagnostic binary only)

## Deviations from `phase-2-spec.md`

- **Narrower scope per Phase 2 prompt:** `ShakeDetector`, `MovementHistory`, `AnimationController`, `MonitorManager`, `Lifecycle` session notifications, and `ICursorOverlay` were intentionally deferred to Phase 3 so Phase 2 stays strictly focused on verified Raw Input capture.
- **Header layout:** Public headers live under `include/{core,input,diagnostics,platform/windows}/` to match the Phase 2 prompt structure.
- **Compiler compatibility:** CMake targets both MSVC (`/W4 /permissive- /utf-8`) and MinGW/GCC (`-Wall -Wextra -Wpedantic -Wconversion -Wshadow`). On this machine, MSYS2 UCRT64 GCC + Ninja + GoogleTest were used for verification.
