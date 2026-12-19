# Phase 5 — Testing & Physical Verification Matrix

## Automated Tests (`shake_cursor_tests`, GoogleTest 1.18.0)

- **Debug:** **39/39 passed (100%)**
- **Release:** **39/39 passed (100%)**, `1.34 s`

| Suite | Count | Status |
|---|---|---|
| `CursorVisibilityTest` (Phase 5) | 7 | PASS — initial state, acquire/release, idempotent double-acquire/release, 25 repeated cycles with zero drift, hide failure safe fallback, restore failure + recovery retry, RAII `ScopedCursorSuppression`. |
| `OverlayAnimationTest` (Phase 4) | 6 | PASS |
| `ShakeDetectorTest` (Phase 3) | 10 | PASS |
| `MicroBinBufferTest` (Phase 3) | 5 | PASS |
| `InputAbstractionTest` (Phase 2) | 4 | PASS |
| `MouseMovementEventTest` (Phase 2) | 7 | PASS |

## Physical Test Matrix

| Test | Expected | Result |
|---|---|---|
| Normal cursor | One cursor | PENDING USER CHECK |
| Shake | No double cursor | PENDING USER CHECK |
| Stop | Cursor restored | PENDING USER CHECK |
| Continuous shake | Stable, no jump | PENDING USER CHECK |
| 20 retriggers | No drift | PENDING USER CHECK (unit-tested 25 cycles) |
| Left / Right / Top / Bottom edge | Correct | PENDING USER CHECK |
| Secondary monitor / Mixed DPI | Correct | PENDING USER CHECK (single 1366×768 monitor present) |
| Elevated app | Falls behind cleanly (no UIPI bypass) | PENDING USER CHECK |
| Alt+Tab | Correct | PENDING USER CHECK |
| Click / Drag / Right click / Scroll | Pass-through | PENDING USER CHECK |
| App restart | Correct | PENDING USER CHECK |
| Forced termination (`TerminateProcess`) | Real cursor restored | **PASS** (verified empirically with `mag_probe --crash`) |
| Sleep/resume | Correct | PENDING USER CHECK |

Run to physically verify the double-cursor fix:

```powershell
Set-Location "<repo-root>"
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
.\build\release\overlay_diag.exe --duration 20
```
