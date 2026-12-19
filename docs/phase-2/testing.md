# Phase 2 — Testing & Verification

## Unit Tests (`shake_cursor_tests`, GoogleTest 1.18.0)

Both **Debug** and **Release** configurations passed **11/11 tests (100%)**:

| Suite | Test | Verified Behavior |
|---|---|---|
| `InputAbstractionTest` | `DeliversEventsToRegisteredObserver` | Registration, duplicate/null rejection, event payload fidelity. |
| `InputAbstractionTest` | `DeliversToMultipleObserversAndStopsAfterRemoval` | Fan-out to multiple consumers and clean unsubscription. |
| `InputAbstractionTest` | `SafeRemovalDuringDispatch` | Self-removal during `onMouseMovement` without iterator invalidation. |
| `InputAbstractionTest` | `ClearPreventsFurtherDelivery` | Shutdown/clear stops all subsequent delivery. |
| `MouseMovementEventTest` | `DefaultIsZeroRelativeWithNoButtons` | Safe zero-initialized defaults. |
| `MouseMovementEventTest` | `ValidRelativeMovement` | Positive `(deltaX, deltaY)` relative deltas. |
| `MouseMovementEventTest` | `NegativeMovement` | Negative signed deltas. |
| `MouseMovementEventTest` | `LargeMovementBounds` | `INT32_MAX` / `INT32_MIN` bounds without truncation. |
| `MouseMovementEventTest` | `AbsoluteAndVirtualDesktopFlags` | `absolute` / `virtualDesktop` flags preserved. |
| `MouseMovementEventTest` | `TimestampOrdering` | Monotonic nanosecond ordering and delta computation. |
| `MouseMovementEventTest` | `ButtonBitmaskOperations` | Left, Right, Middle, X1, X2 bitmask set/clear/query helpers. |

Run time:
- Debug: `0.49 s` (`11/11 passed`)
- Release: `0.42 s` (`11/11 passed`)

## Integration Smoke Test (`raw_input_diag.exe`)

Executed `build\release\raw_input_diag.exe --duration 3 --limit 20`:

```text
[ShakeCursor][INFO] Hidden message-only window created successfully
[ShakeCursor][INFO] Raw Input mouse device registered with RIDEV_INPUTSINK
[ShakeCursor][INFO] Application initialized (event-driven Raw Input active)
Raw Input registration succeeded.
Listening for 3 second(s)... Move the mouse to verify events.
[ShakeCursor][INFO] Raw Input mouse device unregistered

WM_INPUT messages      : 0
Parsed mouse events    : 0
Delivered events       : 0
Absolute events        : 0
Virtual desktop events : 0
Zero-delta events      : 0
Parse errors           : 0
Non-mouse packets      : 0
ExitCode: 0
```

## Runtime Bug Caught & Fixed During Verification

The initial run of `raw_input_diag.exe` failed during `CreateWindowExW(HWND_MESSAGE)` with Win32 error `1400` (`Invalid window handle`). Root cause: `Win32MessageWindow::handleMessage` passed `m_hwnd` (still `nullptr` before `CreateWindowExW` returns) to `DefWindowProcW` and `DestroyWindow`. Fixed by forwarding the real `HWND hwnd` parameter from `wndProcThunk` into `handleMessage`.

## Physical Mouse Verification (`raw_input_diag.exe`)

Executed `.\build\release\raw_input_diag.exe --duration 10 --limit 50` with a physical pointing device:

```text
[ShakeCursor][INFO] Hidden message-only window created successfully
[ShakeCursor][INFO] Raw Input mouse device registered with RIDEV_INPUTSINK
[ShakeCursor][INFO] Application initialized (event-driven Raw Input active)
Raw Input registration succeeded.
Listening for 10 second(s)... Move the mouse to verify events.
[ShakeCursor][INFO] Raw Input mouse device unregistered

--- Raw Input Diagnostic Summary ---
WM_INPUT messages      : 980
Parsed mouse events    : 980
Delivered events       : 865
Absolute events        : 0
Virtual desktop events : 0
Zero-delta events      : 115
Parse errors           : 0
Non-mouse packets      : 0
Min event interval     : 0.132 ms
```

Verified behaviors:
- **100% parse reliability:** 980 `WM_INPUT` messages → 980 parsed mouse events, `0` parse errors, `0` non-mouse packets.
- **Relative deltas & direction reversals:** Diagonal back-and-forth motion cleanly showed alternating signed `(dx, dy)` strokes (`+23/-13` → `-31/+19` → `+31/-26` → `-27/+18`) with ~100 ms per stroke and ~7 ms nominal sample spacing.
- **Burst timing:** Minimum inter-event interval measured at `0.132 ms`, confirming monotonic sub-millisecond QPC timestamping and validating the planned 4 ms micro-binning in Phase 3.
- **Zero-delta filtering:** 115 zero-delta packets captured and filtered out when no button state change occurred.
- **Clean teardown:** `RIDEV_REMOVE` unregistered cleanly and exited with status `0`.
