# Phase 2 — Raw Input Pipeline

## Registration

`MouseTracker::start(HWND)` registers a single `RAWINPUTDEVICE`:

```cpp
RAWINPUTDEVICE device{};
device.usUsagePage = 0x01;          // HID Generic Desktop Controls
device.usUsage     = 0x02;          // HID Mouse
device.dwFlags     = RIDEV_INPUTSINK;
device.hwndTarget  = targetWindow;
```

- `RIDEV_INPUTSINK` ensures `WM_INPUT` arrives continuously even when the utility has no foreground window.
- Registration failure is logged via `FormatMessageA` and aborts startup rather than silently continuing.
- Shutdown calls `RegisterRawInputDevices` with `RIDEV_REMOVE` and `hwndTarget = nullptr`.

## Parsing `WM_INPUT`

On every `WM_INPUT`:
1. Calls `GetRawInputData(hRawInput, RID_INPUT, nullptr, &dataSize, sizeof(RAWINPUTHEADER))` to query packet size.
2. Reuses a pre-allocated `std::vector<std::uint8_t>` (`m_rawBuffer`), resizing only if a device produces a larger payload (zero heap allocations in the steady state at 1000–8000 Hz).
3. Calls `GetRawInputData` again to read the payload and validates `raw->header.dwType == RIM_TYPEMOUSE`.
4. Returns `false` from the window message handler so `DefWindowProcW` always runs to clean up the OS raw input buffer.

## Relative vs. Absolute Movement

- When `(mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0`:
  - `deltaX = mouse.lLastX` and `deltaY = mouse.lLastY` represent relative device counts (unaffected by screen-edge clipping, pointer acceleration, or `ClipCursor`).
- When `(mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0`:
  - `event.absolute = true`.
  - `event.virtualDesktop = (mouse.usFlags & MOUSE_VIRTUAL_DESKTOP) != 0`.
  - Raw coordinates are preserved in `deltaX` / `deltaY` without pretending they are relative deltas. Normalization/differencing for ShakeDetector is deferred to Phase 3.

## Mouse Buttons

`MouseTracker` maintains an aggregate `MouseButton` bitmask updated from `mouse.usButtonFlags`:
- `RI_MOUSE_LEFT_BUTTON_DOWN` / `UP` → `MouseButton::Left`
- `RI_MOUSE_RIGHT_BUTTON_DOWN` / `UP` → `MouseButton::Right`
- `RI_MOUSE_MIDDLE_BUTTON_DOWN` / `UP` → `MouseButton::Middle`
- `RI_MOUSE_BUTTON_4_DOWN` / `UP` → `MouseButton::X1`
- `RI_MOUSE_BUTTON_5_DOWN` / `UP` → `MouseButton::X2`

Zero-delta events are only dispatched when a button state transition occurred, keeping the stream clean while preserving button-press/release visibility for future `ignore_while_mouse_button_down` logic.

## Timestamping

Every parsed event receives a monotonic nanosecond timestamp from `MonotonicClock::nowNanoseconds()` (`QueryPerformanceCounter`). Quotient and remainder are computed separately so long uptimes cannot overflow `std::uint64_t` while preserving full sub-microsecond precision.
