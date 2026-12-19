# Phase 1 — Reference Repository Analysis & Behavior Specification

> **Clean-room notice:** All analysis below describes observable behavior, Win32 API usage, algorithms, and architectural trade-offs for educational and specification purposes only. No source code, identifiers, class layouts, comments, cursor files, or assets are copied or reproduced from either reference repository.

---

## 1. Reference Repositories Overview

| Repository | Role | License | Nature |
|---|---|---|---|
| `Darius-Varnelis/shake-to-find-cursor` | **Primary reference** | MIT | Single-file Windhawk tool mod (v1.2) bringing macOS-style "Shake to locate" to Windows by swapping system cursors on raw mouse movement. |
| `brideinflame-rgb/Mac-OS-Widgets` | Secondary reference | GPL-3.0 | Unrelated Windhawk desktop-widget mod (macOS-style widgets for Windows 11). Reviewed strictly for native Windows composition/rendering idioms (Direct2D + per-pixel alpha layered surfaces). |

Because `Mac-OS-Widgets` contains no cursor or shake-detection logic, its only architectural takeaway for this project is confirming that a standalone Windows utility can pair **Direct2D (`ID2D1Factory1` / `ID2D1DeviceContext`)** with **per-pixel alpha window composition** inside a dedicated background process without injecting into `explorer.exe`.

---

## 2. Primary Reference Analysis (`shake-to-find-cursor`)

### 2.1 Process & Hosting Model

- Runs as a Windhawk *tool mod* inside its own dedicated background process (`windhawk.exe`), avoiding DLL injection into Windows Explorer.
- Guards against running in Session 0 (services) and uses a named mutex for single-instance enforcement.
- Spawns a dedicated worker thread hosting a hidden message-only window (`HWND_MESSAGE`) with `DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2`.

### 2.2 Input Detection

| Aspect | Observed Behavior |
|---|---|
| Capture mechanism | Registers a generic HID mouse Raw Input device (`RIDEV_INPUTSINK`) bound to the hidden message-only window so it receives `WM_INPUT` even when unfocused. |
| Event parsing | **Does not read the `RAWINPUT` payload.** It uses `WM_INPUT` purely as an event-driven wakeup signal and immediately queries `GetCursorPos` to obtain screen coordinates. |
| Available data | Only the post-acceleration, screen-clamped virtual desktop position `(x, y)` and a monotonic millisecond timestamp derived from `QueryPerformanceCounter`. No hardware relative deltas (`lLastX`/`lLastY`), no button state, no device handle/type distinction (mouse vs. touchpad vs. pen). |
| Coordinate type | **Absolute** virtual-screen coordinates in physical pixels (under per-monitor DPI v2). |
| High-frequency handling | Drops identical consecutive positions (eliminating clicks, wheel ticks, and sub-pixel reports). Merges samples arriving within ~4 ms of the previous sample into the latest entry of a rolling double-ended queue (`std::deque`), keeping memory bounded even with 1000 Hz+ mice. |

### 2.3 Shake Detection Algorithm

#### Plain-English Summary

The reference checks whether the cursor has **traveled a long total distance** while remaining **confined inside a relatively small area** during a recent sliding time window.

1. Each movement sample appends a point `(time, x, y)` and records the Euclidean distance from the prior sample, maintaining a running total path length.
2. Samples older than the configured time window are evicted from the front of the queue, subtracting their segment lengths from the running total.
3. Detection triggers when:
   - At least 3 samples exist in the window.
   - Total path length meets or exceeds a fixed pixel distance threshold (default `800 px`).
   - The axis-aligned bounding box of all samples in the window has a diagonal ≥ `1 px`.
   - The ratio `totalPathLength / boundingBoxDiagonal` meets or exceeds a configured multiplier (default `3.5`, expressed as `350%`).

A straight swipe has a ratio close to `1.0` (`100%`). Rapid back-and-forth strokes fold the path onto itself inside a small bounding box, driving the ratio toward `4.0+`.

#### Behavioral Pseudocode (Independent Description)

```text
on_cursor_moved(timestamp_ms, pos_x, pos_y):
    if pos == last_sample.pos:
        return

    if sample_count >= 2 and (timestamp_ms - last_sample.time) < 4:
        replace last_sample position and recompute its segment length
    else:
        append (timestamp_ms, pos_x, pos_y, distance(prev, pos))

    while sample_count > 1 and (timestamp_ms - oldest_sample.time) > window_ms:
        evict oldest_sample and subtract its incoming segment length

    if sample_count <= 1:
        total_path = 0

    if sample_count < 3 or total_path < min_distance_px:
        return false

    bbox_diagonal = hypot(max_x - min_x, max_y - min_y)
    if bbox_diagonal < 1.0:
        return false

    return (total_path / bbox_diagonal) >= min_path_to_diagonal_ratio
```

### 2.4 Cursor Visualization

- **Mechanism:** Mutates the **actual Windows system cursors** (17 standard `OCR_*` slots: arrow, I-beam, wait, crosshair, resize handles, hand, etc.) via `SetSystemCursor`. No overlay window is created.
- **Asset sourcing:** Reads file paths for the active pointer scheme from `HKCU\Control Panel\Cursors`, calls `LoadImageW` requesting the target pixel dimension (leveraging multi-size `.cur` frames when present), falls back to built-in `user32.dll` cursor resources, and finally falls back to scaling the current cursor with `CopyImage`.
- **Baseline size:** Queries the current arrow cursor's bitmap width via `GetIconInfo` / `GetObjectW` (reflecting both DPI scaling and Windows Accessibility pointer size), falling back to `SM_CXCURSOR` or 32 px.
- **Animation optimization:** While growing or shrinking, only the *currently active* cursor shape (obtained via `GetCursorInfo`) is resized each frame to avoid loading 17 files per frame. All 17 cursor types are updated once the target enlarged state is reached. Animated `.ani` cursors are deferred to the final size because reloading them per frame is slow.
- **Multi-monitor & DPI:** Queries the monitor under the cursor (`MonitorFromPoint` + `GetMonitorInfoW`) for screen height (default upper size ceiling) and display refresh rate (`EnumDisplaySettingsW`, clamped 30–360 Hz). Operating under per-monitor DPI v2 keeps coordinates in physical pixels.
- **Restoration & crash recovery:** Calls `SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0)` to reload the user's configured scheme on return to idle, on window destruction, on next startup if a persistent "cursors modified" flag is still set, and inside an unhandled exception filter.

### 2.5 Configuration

All 10 parameters are exposed through Windhawk's external settings store:

| Category | Parameter | Default | Role |
|---|---|---|---|
| Animation | Enlarged size (%) | `400` | Initial target scale relative to baseline cursor size (4×). |
| Animation | Keep growing while shaking (%) | `50` | Additional logarithmic growth rate per extra second of shaking (0 disables). |
| Animation | Size limit (px) | `0` | Hard pixel ceiling (`0` = current monitor height). |
| Detection | Shake distance (px) | `800` | Minimum cumulative path length within the time window. |
| Detection | Back-and-forth ratio (%) | `350` | Minimum `pathLength / boundingBoxDiagonal` percentage. |
| Detection | Time window (ms) | `1000` | Sliding lookback window for movement samples. |
| Animation | Stay enlarged for (ms) | `500` | Hold duration after shaking stops before shrinking. |
| Animation | Grow animation (ms) | `150` | Duration for normal → enlarged transition (`0` = instant). |
| Animation | Shrink animation (ms) | `250` | Duration for enlarged → normal transition (`0` = instant). |
| Guard | Disable in fullscreen apps/games | `On` | Skips activation when `SHQueryUserNotificationState` reports busy, D3D fullscreen, or presentation mode. |

### 2.6 Performance Profile

- **Idle CPU:** Effectively `0%`. The worker thread blocks on `MsgWaitForMultipleObjectsEx` with the waitable timer canceled when idle.
- **Event frequency:** Bounded by mouse report rate (125–8000 Hz) for `WM_INPUT` wakeups, merged down to ~250 Hz (4 ms spacing) in the sample queue.
- **Memory:** Very small (~a few KB for ≤ 250 samples plus cursor path metadata).
- **Bottlenecks:**
  1. During animation, **every frame executes `LoadImageW` and `SetSystemCursor` kernel calls**, repeating file I/O and resource parsing up to 360 times/second on high-refresh monitors.
  2. Calling `GetCursorPos` and `GetCursorInfo` on every `WM_INPUT` wakeup adds unnecessary user-mode/kernel transitions when high-polling-rate gaming mice are active.

---

## 3. Critical Assessment: Strengths vs. Weaknesses

### Strengths worth adopting in spirit
- Event-driven `RIDEV_INPUTSINK` input model (zero polling, zero idle CPU, no `WH_MOUSE_LL` hook stall).
- High-resolution waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`) synced to the active monitor's refresh rate.
- Interruptible state machine where re-shaking during shrink smoothly reverses direction with proportional duration.
- Explicit guards for hidden/suppressed cursors and fullscreen apps.
- Per-monitor DPI awareness v2 from thread creation onward.

### Weaknesses our design must solve

| Weakness | Impact |
|---|---|
| **Ignores raw relative deltas (`GetRawInputData`)** | Using `GetCursorPos` clips motion against monitor edges and fails when games/apps lock the cursor with `ClipCursor`. Shaking near the left/right bezel fails to trigger. |
| **Absolute pixel threshold (`800 px`)** | Behaves inconsistently across 1080p vs. 4K displays, mixed-DPI setups, and varying mouse DPI/sensitivity settings. |
| **No reversal / velocity / consistency checks** | Slow tight circles (drawing, sculpting, CAD, micro-adjusting) inside a 1-second window can accumulate 800 px and falsely trigger. |
| **No drag/button context or cooldown** | Cannot distinguish active dragging/painting or continuous FPS camera motion in windowed/borderless games from intentional shaking. |
| **Mutating global system cursors (`SetSystemCursor`)** | Hard process termination (`TerminateProcess`, power loss, Task Manager End Task) leaves the user stuck with a giant cursor. Cannot scale app-drawn custom cursors. Cannot render visual accents (halo/ring). |
| **256 px `.cur` limit & per-frame disk loading** | Scaling beyond 256 px softens bitmaps; calling `LoadImageW` on every frame wastes CPU/I/O during high-refresh animations. |
| **Calling `SystemParametersInfoW` in an unhandled exception filter** | Unsafe if the crash occurred inside `user32`, the heap, or under the loader lock. |
| **Single-purpose Windhawk dependency** | Cannot ship as a standalone Windows utility without Windhawk. |

---

## 4. Target Behavior Specification (Our Product)

1. **Always ready, invisible at rest:** Runs in the background as a normal-privilege user-space tray utility with near-zero idle CPU and no visible windows.
2. **Reliable shake detection:** Detects intentional rapid back-and-forth shaking horizontally, vertically, or diagonally across any monitor, DPI, or mouse sensitivity — including near screen edges.
3. **Low false positives:** Ignores straight swipes, slow circles, reading/scrolling, normal precision work, dragging/painting (optional guard), and active fullscreen/game input.
4. **Crisp, reversible enlargement:** Smoothly enlarges the cursor indicator (and optionally highlights it) without mutating global OS cursor state, then smoothly returns to normal after motion pauses.
5. **Safe under failure:** Killing or crashing the process leaves the operating system cursor untouched and fully functional.
6. **Configurable & testable:** Core detection and animation logic are decoupled from Win32 APIs so they can be unit-tested deterministically against recorded or synthetic motion streams.
