# Phase 1 — Multi-Monitor, DPI Strategy & Final Architecture

---

## 1. Multi-Monitor & Mixed-DPI Strategy

### 1.1 DPI Awareness Mode

Declare **`PerMonitorV2`** in the application manifest (`<dpiAwareness>PerMonitorV2</dpiAwareness>`) and reinforce it via `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` early in process initialization (before creating any window).

Why `PerMonitorV2`:
- Every coordinate returned by `GetCursorPos`, `MonitorFromPoint`, `GetMonitorInfoW`, and `SetWindowPos` is in true **physical pixels** across all monitors.
- Avoids Windows bitmap-stretching blur on 125%–250% displays.
- Automatically delivers `WM_DPICHANGED` notifications for future settings/UI windows.

### 1.2 Coordinate System & Negative Virtual-Screen Coordinates

- The virtual desktop origin `(SM_XVIRTUALSCREEN, SM_YVIRTUALSCREEN)` may be **negative** when secondary monitors sit left of or above the primary display.
- All position math uses **signed 32-bit integers (`LONG` / `int32_t`)** or `double` — never unsigned arithmetic or clamping to `0`.
- Overlay bounds are computed directly relative to the cursor's physical position `(pt.x, pt.y)` and hotspot offset `(hx, hy)` scaled by `currentScale`.

### 1.3 Overlay Positioning & Scaling Strategy

1. Query `HMONITOR` via `MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST)`.
2. Obtain monitor DPI via `GetDpiForMonitor(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)` (scale factor = `dpiX / 96.0`).
3. Obtain monitor refresh rate via `EnumDisplaySettingsW(szDevice, ENUM_CURRENT_SETTINGS, &mode)` (clamped `30–360 Hz`, default `60 Hz`).
4. Size the overlay canvas conservatively around the maximum enlarged cursor radius (plus optional halo padding) in physical pixels, centered on the cursor hotspot so the pointer tip never drifts while scaling.
5. **Runtime monitor changes:** Listen for `WM_DISPLAYCHANGE` and `WM_SETTINGCHANGE`. When triggered:
   - Refresh the cached monitor table (`MonitorManager`).
   - Re-query active monitor DPI/refresh rate and re-capture baseline cursor metrics.
   - Reset `AnimationController` cleanly to `NORMAL` if a monitor disappears.

---

## 2. Final Modular Architecture

```text
ShakeCursor/
├── Core/
│   ├── Application          # Entry point, single-instance mutex, message loop orchestration
│   ├── Configuration        # Settings struct, defaults, validation, INI/JSON load & save
│   └── Lifecycle            # Startup/shutdown, session lock/unlock, display-change wiring
│
├── Input/
│   ├── MouseTracker         # Raw Input registration (RIDEV_INPUTSINK), GetRawInputData parsing
│   └── MovementHistory      # Fixed-capacity rolling ring buffer, micro-binning, path stats
│
├── Detection/
│   └── ShakeDetector        # Pure C++ algorithm: principal axis, strokes, score, hysteresis, cooldown
│
├── Rendering/
│   ├── ICursorOverlay       # Renderer abstraction (DComp primary, GDI fallback option)
│   ├── CursorOverlay        # Direct2D 1.1 + Direct3D 11 + DirectComposition topmost click-through overlay
│   ├── CursorCapture        # Captures active HCURSOR image & hotspot via GetCursorInfo/DrawIconEx
│   └── AnimationController  # Pure C++ state machine, easing curves, hold timeout, refresh pacing
│
├── Platform/
│   ├── WindowsEnv           # Fullscreen/game detection, cursor visibility, QPC clock, high-res timer
│   ├── Dpi                  # Per-monitor DPI helpers & baseline cursor metric queries
│   └── MonitorManager       # Multi-monitor enumeration, virtual screen bounds, refresh rate lookup
│
├── UI/
│   └── Tray                 # Shell_NotifyIconW tray icon, pause/resume toggle, exit menu
│
├── Diagnostics/
│   └── Logger               # Lightweight async/buffered file + debug-output logger (no PII/coords)
│
└── Tests/
    ├── MovementHistoryTests # Ring buffer eviction, micro-binning, negative deltas, drift
    ├── ShakeDetectorTests   # Synthetic shake/swipe/circle/jitter/DPI/edge-case suites
    └── AnimationTests       # State transitions, interruption, proportional duration, cooldown
```

### Component Responsibilities

| Component | Key Responsibility | Win32 Coupling |
|---|---|---|
| `Application` | Owns main thread, hidden `HWND_MESSAGE` window, `MsgWaitForMultipleObjectsEx` loop, coordinates all subsystems. | High |
| `Configuration` | Strongly typed immutable snapshot struct (`AppConfig`), clamping/validation, persistence under `%LOCALAPPDATA%\ShakeCursor\config.ini` (Phase 2 stub; full UI in Phase 6). | Low |
| `Lifecycle` | Handles `Local\` single-instance mutex, `WM_DISPLAYCHANGE`, `WM_SETTINGCHANGE`, `WM_WTSSESSION_CHANGE`, graceful shutdown. | High |
| `MouseTracker` | Registers/unregisters HID mouse Raw Input; parses `WM_INPUT` into normalized `MouseDeltaEvent { timestampSec, dx, dy, isAbsolute }`. | High |
| `MovementHistory` | Allocation-free ring buffer storing binned deltas inside the active time window; computes total path, net displacement, scatter matrix. | **None (pure C++)** |
| `ShakeDetector` | Executes principal-axis stroke segmentation, scoring, hysteresis, and cooldown. Returns `ShakeEvent`. | **None (pure C++)** |
| `CursorCapture` | Snapshots active system cursor bitmap + hotspot into a premultiplied-alpha buffer when cursor handle changes. | High |
| `CursorOverlay` | Manages topmost click-through D3D11/D2D1/DirectComposition window; draws cached cursor texture with smooth scale & opacity. | High |
| `AnimationController` | Manages `NORMAL / ACTIVATING / ACTIVE_LARGE / DEACTIVATING` state machine, easing, hold timeout, and next-frame wakeup time. | **None (pure C++)** |
| `WindowsEnv` | `SHQueryUserNotificationState` fullscreen guard, `GetCursorInfo` visibility/suppression check, monotonic QPC clock, high-res waitable timer wrapper. | High |
| `Dpi` | `GetDpiForMonitor`, scale factor math, `PerMonitorV2` startup guard. | High |
| `MonitorManager` | Caches display rects, DPI, refresh rates; resolves monitor for any signed virtual-screen point. | High |
| `Tray` | Minimal system tray icon (`Enable / Pause`, `Exit`; extensible for Settings in Phase 6). | High |
| `Logger` | Structured level-filtered logging (`Error`, `Warn`, `Info`, `Debug`) disabled/minimal in release builds. Never logs raw pointer coordinates. | Low |

**Key architectural property:** All algorithm and animation logic (`MovementHistory`, `ShakeDetector`, `AnimationController`) compiles as a **standalone platform-independent static library**, enabling fast deterministic unit tests on every build without needing a display or mouse.

---

## 3. Technology Decisions

| Component | Recommended Technology | Reason |
|---|---|---|
| Language | **C++20** | Modern value semantics, `std::span`, `constexpr`, zero runtime overhead, first-class Win32/COM support. |
| Build System | **CMake 3.25+** | Standard cross-IDE Windows build, clean separation of core library vs. Win32 executable vs. test targets. |
| Mouse Input | **Win32 Raw Input (`RIDEV_INPUTSINK` + `GetRawInputData`)** | Zero polling, ~0% idle CPU, hardware relative deltas, edge-clipping immune, no hook lag or anti-cheat friction. |
| Shake Detection | **Custom pure C++20 (`ShakeDetector`)** | Principal-axis stroke reversal + efficiency + velocity + consistency model; zero external deps, fully unit-testable. |
| Rendering | **Direct2D 1.1 + Direct3D 11 + DXGI + DirectComposition** | Crisp GPU-accelerated premultiplied-alpha overlay, zero global cursor mutation, zero per-frame disk I/O or CPU readback. |
| Animation Timing | **`CreateWaitableTimerExW` (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`)** | Sub-millisecond wakeup accuracy synced to active monitor refresh rate (30–360 Hz); canceled when idle. |
| System Tray | **Win32 `Shell_NotifyIconW`** | Zero-dependency native tray icon; tiny memory footprint. |
| Configuration | **Simple INI / Windows Profile or lightweight JSON (`%LOCALAPPDATA%\ShakeCursor\`)** | Human-readable, no registry pollution, trivial validation; start with INI or simple struct defaults in Phase 2, expose full JSON/UI in Phase 6. |
| Logging | **Custom lightweight header-only logger** | Minimal overhead, zero third-party dependency, outputs to `OutputDebugStringW` + optional rotating log file. |
| Testing | **GoogleTest (via CMake `FetchContent`)** | Industry-standard C++ unit test framework; fast headless execution for core detection & animation libraries. |

---

## 4. Project Directory Structure

```text
ShakeCursor\
├── CMakeLists.txt
├── docs/
│   └── phase-1/
│       ├── reverse-engineering.md
│       ├── windows-api-analysis.md
│       ├── shake-algorithm.md
│       ├── architecture.md
│       └── phase-2-spec.md
├── src/
│   ├── core/
│   │   ├── app_config.hpp
│   │   ├── application.hpp / .cpp
│   │   ├── lifecycle.hpp / .cpp
│   │   └── main.cpp
│   ├── input/
│   │   ├── mouse_types.hpp
│   │   ├── mouse_tracker.hpp / .cpp
│   │   └── movement_history.hpp / .cpp
│   ├── detection/
│   │   └── shake_detector.hpp / .cpp
│   ├── rendering/
│   │   ├── cursor_overlay_interface.hpp
│   │   ├── cursor_capture.hpp / .cpp
│   │   ├── cursor_overlay_dcomp.hpp / .cpp
│   │   └── animation_controller.hpp / .cpp
│   ├── platform/
│   │   ├── windows_env.hpp / .cpp
│   │   ├── dpi.hpp / .cpp
│   │   └── monitor_manager.hpp / .cpp
│   ├── ui/
│   │   └── tray_icon.hpp / .cpp
│   └── diagnostics/
│       └── logger.hpp / .cpp
├── tests/
│   ├── CMakeLists.txt
│   ├── movement_history_tests.cpp
│   ├── shake_detector_tests.cpp
│   └── animation_controller_tests.cpp
└── resources/
    └── app.manifest           # PerMonitorV2, asInvoker (no admin)
```
