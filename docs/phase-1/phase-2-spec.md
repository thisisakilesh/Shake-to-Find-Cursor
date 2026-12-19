# Phase 2 — Implementation Specification

This specification is self-contained. Phase 2 can begin directly from this document without repeating Phase 1 analysis.

**Phase 2 Scope:** Build the **core skeleton**, **pure-C++ detection & animation libraries**, **Raw Input tracker**, **multi-monitor/DPI foundation**, **unit tests**, and a minimal **console/tray harness** that logs shake events. Full DirectComposition overlay polish and settings UI follow in subsequent phases (Phase 3–6), though the `ICursorOverlay` interface and stub/prototype hook point are included here.

---

## 1. Files to Create in Phase 2

```text
CMakeLists.txt
resources/app.manifest
src/core/app_config.hpp
src/core/application.hpp
src/core/application.cpp
src/core/lifecycle.hpp
src/core/lifecycle.cpp
src/core/main.cpp
src/input/mouse_types.hpp
src/input/mouse_tracker.hpp
src/input/mouse_tracker.cpp
src/input/movement_history.hpp
src/input/movement_history.cpp
src/detection/shake_detector.hpp
src/detection/shake_detector.cpp
src/rendering/cursor_overlay_interface.hpp
src/rendering/animation_controller.hpp
src/rendering/animation_controller.cpp
src/platform/windows_env.hpp
src/platform/windows_env.cpp
src/platform/dpi.hpp
src/platform/dpi.cpp
src/platform/monitor_manager.hpp
src/platform/monitor_manager.cpp
src/diagnostics/logger.hpp
src/diagnostics/logger.cpp
tests/CMakeLists.txt
tests/movement_history_tests.cpp
tests/shake_detector_tests.cpp
tests/animation_controller_tests.cpp
```

CMake targets:
- `shake_core` (static library): `movement_history`, `shake_detector`, `animation_controller`, `app_config` — **zero Win32 headers**.
- `shake_cursor` (Win32 executable): links `shake_core`, `user32`, `gdi32`, `shell32`, `shcore`, `wtsapi32` (adds `d3d11`, `d2d1`, `dxgi`, `dcomp` in Phase 3).
- `shake_core_tests` (GoogleTest executable): links `shake_core` + `GTest::gtest_main`.

---

## 2. Core Classes & Data Structures

### 2.1 Pure-C++ Types & Libraries (`shake_core`)

- `struct AppConfig`:
  - `DetectionConfig`: `windowSec`, `minBinSec`, `sensitivity`, `noiseFloorCounts`, `minStrokeDistCounts`, `minStrokeSpeedCountsPerSec`, `maxStrokeDurSec`, `minReversals`, `targetReversals`, `refSpeedCountsPerSec`, `activateThreshold`, `sustainThreshold`, `cooldownMs`, `ignoreWhileMouseButtonDown`.
  - `AnimationConfig`: `maxScale`, `activateDurationMs`, `deactivateDurationMs`, `holdTimeoutMs`, `activateEasing`, `deactivateEasing`.
  - `GuardConfig`: `disableInFullscreen`, `requireVisibleCursor`.
- `struct MouseDelta { double timestampSec; double dx; double dy; bool isAbsolute; };`
- `class MovementHistory`:
  - Fixed-capacity ring buffer (e.g., `kCapacity = 256`).
  - `void appendOrMerge(double timestampSec, double dx, double dy, double minBinSec);`
  - `void evictOlderThan(double cutoffSec);`
  - `void clear();`
  - `size_t size() const;`
  - `double totalPathLength() const;`
  - `double netDisplacement() const;`
  - `ScatterMatrix computeScatter() const;`
- `enum class ShakeResult { None, Triggered, Continued, Ended };`
- `class ShakeDetector`:
  - `explicit ShakeDetector(const DetectionConfig& config);`
  - `void updateConfig(const DetectionConfig& config);`
  - `ShakeResult processDelta(const MouseDelta& delta);`
  - `void notifyInactive(double timestampSec);`
  - `void reset();`
  - `bool isActive() const;`
- `enum class AnimationPhase { Normal, Activating, ActiveLarge, Deactivating };`
- `struct AnimationFrame { AnimationPhase phase; double scale; bool needsNextFrame; double nextWakeDelaySec; };`
- `class AnimationController`:
  - `explicit AnimationController(const AnimationConfig& config);`
  - `void updateConfig(const AnimationConfig& config);`
  - `void onShakeTriggered(double nowSec, double refreshIntervalSec);`
  - `void onShakeContinued(double nowSec);`
  - `AnimationFrame tick(double nowSec, double refreshIntervalSec);`
  - `void forceReset();`
  - `AnimationPhase phase() const;`
  - `double currentScale() const;`

### 2.2 Platform & Application Layer (`shake_cursor`)

- `class ICursorOverlay` (interface):
  - `bool initialize() = 0;`
  - `void showFrame(POINT cursorScreenPos, double scale, double monitorDpiScale) = 0;`
  - `void hide() = 0;`
  - `void onDisplayChange() = 0;`
- `class MouseTracker`:
  - `bool registerDevice(HWND messageWindow);`
  - `void unregisterDevice();`
  - `std::optional<MouseDelta> parseWmInput(LPARAM lParam, double nowSec);`
- `class MonitorManager`:
  - `void refresh();`
  - `MonitorInfo monitorFromPoint(POINT pt) const;` (`RECT rcMonitor`, `UINT dpiX`, `UINT dpiY`, `double dpiScale`, `int refreshRateHz`).
- `class WindowsEnv`:
  - `static double monotonicNowSec();` (`QueryPerformanceCounter`).
  - `static bool isCursorVisibleAndUnsuppressed();` (`GetCursorInfo`).
  - `static bool isFullscreenOrBusy();` (`SHQueryUserNotificationState`).
  - `static bool isAnyMouseButtonDown();` (`GetAsyncKeyState`).
  - `class HighResTimer`: RAII wrapper around `CreateWaitableTimerExW(CREATE_WAITABLE_TIMER_HIGH_RESOLUTION)`.
- `class Lifecycle`:
  - RAII `Local\ShakeCursor_SingleInstance` mutex.
  - Registers session notifications (`WTSRegisterSessionNotification`).
  - Translates `WM_DISPLAYCHANGE`, `WM_SETTINGCHANGE`, `WM_WTSSESSION_CHANGE` into clean callbacks.
- `class Application`:
  - Initializes DPI awareness, logger, lifecycle, message-only window, `MouseTracker`, `MonitorManager`, `ShakeDetector`, `AnimationController`.
  - Runs `MsgWaitForMultipleObjectsEx` loop (zero timer wakeups while `AnimationPhase::Normal`).

---

## 3. Win32 APIs Used in Phase 2

| Category | APIs |
|---|---|
| DPI | `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`, `GetDpiForMonitor` |
| Input | `RegisterRawInputDevices`, `GetRawInputData` |
| Window & Loop | `RegisterClassExW`, `CreateWindowExW(HWND_MESSAGE)`, `MsgWaitForMultipleObjectsEx`, `PeekMessageW`, `DispatchMessageW` |
| Timing | `QueryPerformanceFrequency`, `QueryPerformanceCounter`, `CreateWaitableTimerExW`, `SetWaitableTimer`, `CancelWaitableTimer` |
| Cursor / Guards | `GetCursorPos`, `GetCursorInfo`, `SHQueryUserNotificationState`, `GetAsyncKeyState` |
| Monitors | `EnumDisplayMonitors`, `MonitorFromPoint`, `GetMonitorInfoW`, `EnumDisplaySettingsW`, `GetSystemMetrics` |
| Single Instance / Session | `CreateMutexW`, `WTSRegisterSessionNotification`, `WTSUnRegisterSessionNotification` |

---

## 4. Runtime Data Flow

```text
OS HID Mouse Event
   │
   ▼ WM_INPUT (hidden HWND_MESSAGE)
MouseTracker::parseWmInput(lParam, WindowsEnv::monotonicNowSec())
   │
   ▼ MouseDelta { t, dx, dy, isAbsolute }
   │  (guard: ignore if paused or button-down guard active)
   ▼
ShakeDetector::processDelta(delta)
   │
   ├─► MovementHistory::appendOrMerge / evictOlderThan
   ├─► principal axis + stroke segmentation + composite score
   │
   ▼ ShakeResult::Triggered / Continued
   │  (guard: isCursorVisibleAndUnsuppressed() && !isFullscreenOrBusy())
   ▼
MonitorManager::monitorFromPoint(GetCursorPos())
   │
   ▼ refreshIntervalSec, dpiScale
AnimationController::onShakeTriggered(nowSec, refreshIntervalSec)
   │
   ▼ schedules HighResTimer (only while phase != Normal)
Timer fires in MsgWaitForMultipleObjectsEx
   │
   ▼
AnimationController::tick(nowSec, refreshIntervalSec)
   │
   ├─► Phase != Normal: ICursorOverlay::showFrame(cursorPos, scale, dpiScale)
   └─► Phase == Normal: ICursorOverlay::hide() + cancel timer (idle 0% CPU)
```

---

## 5. Initial Default Configuration

```ini
[Detection]
window_sec = 0.45
min_bin_sec = 0.004
sensitivity = 1.0
noise_floor_counts = 8.0
min_stroke_dist_counts = 45.0
min_stroke_speed_counts_per_sec = 600.0
max_stroke_dur_sec = 0.22
min_reversals = 2
target_reversals = 3
ref_speed_counts_per_sec = 1400.0
activate_threshold = 1.0
sustain_threshold = 0.55
cooldown_ms = 350
ignore_while_mouse_button_down = false

[Animation]
max_scale = 3.5
activate_duration_ms = 140
deactivate_duration_ms = 220
hold_timeout_ms = 450
activate_easing = EaseOutCubic
deactivate_easing = EaseInOutCubic

[Guards]
disable_in_fullscreen = true
require_visible_cursor = true
```

---

## 6. Test Plan (`shake_core_tests`)

### `MovementHistoryTests`
1. Ring buffer wrap-around preserves newest samples and evicts oldest cleanly.
2. Micro-binning merges bursts arriving within `4 ms` without losing displacement.
3. Time-window eviction keeps `totalPathLength` and `netDisplacement` exact (no floating-point drift).
4. Zero-delta packets are ignored.
5. Negative deltas in all quadrants compute correct scatter matrix.

### `ShakeDetectorTests`
1. **True positives:** Rapid horizontal shake, vertical shake, 45° diagonal shake, and varied stroke counts trigger `Triggered`.
2. **High-polling-rate invariance:** Same physical shake sampled at 125 Hz, 1000 Hz, and 4000 Hz yields consistent activation.
3. **Sensitivity scaling:** Raising `sensitivity` lowers required physical displacement proportionally.
4. **False-positive rejection:**
   - Fast straight swipe across 3840 px → `None`.
   - Slow tight circle over 1.0 s → `None`.
   - High-frequency ±2 count sensor jitter → `None`.
   - Single overshoot and correction (1 reversal) → `None`.
5. **Hysteresis & cooldown:** Sustained shaking stays `Continued`; trailing motion inside `cooldownMs` does not re-trigger.
6. **Reset:** Calling `reset()` clears history and active state immediately.

### `AnimationControllerTests`
1. Transitions `Normal → Activating → ActiveLarge → Deactivating → Normal` with monotonic scale bounds `[1.0, maxScale]`.
2. Re-shaking during `Deactivating` reverses smoothly from current scale with proportional remaining duration.
3. `0 ms` durations jump instantly to target phase.
4. Hold timeout resets cleanly on `onShakeContinued`.
5. `needsNextFrame` is `false` when `Normal` (guarantees zero idle timer wakeups).

---

## 7. Risks & Unresolved Questions

| Risk / Question | Impact | Mitigation / Decision Point |
|---|---|---|
| **Elevated windows (UIPI)** | Overlay cannot render over Task Manager / admin terminals when running as Medium Integrity. | Document limitation; evaluate optional signed `uiAccess="true"` build in a later release phase. |
| **Absolute RDP / touchpad deltas** | Different RDP clients emit `MOUSE_MOVE_ABSOLUTE` with varying scales (`0–65535` vs virtual desktop). | Test on real RDP session and Precision Touchpad; confirm normalization scale factor in Phase 2/3. |
| **Custom app-drawn cursors** | `GetCursorInfo` returns generic/hidden or app-specific handle that may look different from an electron/game cursor. | Fall back to crisp built-in vector arrow or subtle highlight ring if `DrawIconEx` fails or returns blank alpha. |
| **DirectComposition on VMs without GPU** | Some VMs or legacy RDP sessions fail hardware D3D11 creation. | Use `D3D_DRIVER_TYPE_WARP` fallback inside `CursorOverlay` (Phase 3). |
| **Optimal default thresholds** | Default `45 counts` / `600 counts/s` are calibrated analytically, not yet empirically across real mice/touchpads. | Include a lightweight debug CSV/metric dump in Phase 2 harness (opt-in flag only) to tune defaults on real hardware. |

---

## 8. Recommended Next Steps

1. **Review & sign off** on Phase 1 documentation (`docs/phase-1/*.md`).
2. **Initialize Phase 2** with `CMakeLists.txt`, `resources/app.manifest`, and the `shake_core` static library + GoogleTest suite.
3. **Empirically calibrate** `ShakeDetector` defaults using a mouse, high-DPI gaming mouse, and laptop Precision Touchpad via the Phase 2 harness.
4. **Proceed to Phase 3** to implement `CursorCapture` and `CursorOverlay` (Direct2D 1.1 + Direct3D 11 + DirectComposition) and attach the `Tray` UI.
