# Phase 3 — Testing & Verification

## Unit Tests (`shake_cursor_tests`, GoogleTest 1.18.0)

- **Debug:** **26/26 passed (100%)**, `0.57 s`
- **Release:** **26/26 passed (100%)**, `0.61 s`

### Phase 3 Test Coverage (15 new tests + 11 Phase 2 regression tests)

| Suite | Count | Covered Scenarios |
|---|---|---|
| `MicroBinBufferTest` | 5 | 4 ms merging, exact bin-boundary split, stale eviction, bounded ring-buffer wrap-around, principal-axis angles (`0°`, `45°`, `90°`) & consistency. |
| `ShakeDetectorTest` | 10 | No/single movement, normal straight movements across 6 angles, ±2 count jitter, slow wandering circle, weak/low-amp/slow/too-few-stroke shakes, full 12-angle rotation invariance (`0°–315°`), **real Phase 2 hardware diagonal capture replay**, state machine transitions + cooldown double-trigger prevention, mouse-button drag guard, edge cases (`dt=0`, backward timestamp, absolute input, `INT32_MAX`/`INT32_MIN`). |
| `InputAbstractionTest` | 4 | Existing Phase 2 regression tests — all passing. |
| `MouseMovementEventTest` | 7 | Existing Phase 2 regression tests — all passing. |

### Automated Live Smoke Test (`shake_detector_diag.exe --duration 2`)

Confirmed clean startup, Raw Input registration (`RIDEV_INPUTSINK`), configuration reporting, clean `RIDEV_REMOVE` unregistration, and exit code `0`.

## Physical Shake Test Status

**PHYSICALLY VERIFIED** on live Windows hardware with `.\build\release\shake_detector_diag.exe --duration 15 --verbose`:

```text
WM_INPUT messages        : 1343
Events processed         : 1343
Ignored (button down)    : 0
Ignored (absolute)       : 0
Ignored (invalid time)   : 0
State transitions        : 69
Max confidence observed  : 0.953
Peak velocity observed   : 13286 cnt/s
Total shakes detected    : 17
```

Observed highlights:
- **First trigger latency:** `263 ms` from start of motion (`217729.197 s → 217729.460 s`) at `confidence = 0.789`, `axis = 156.8°`, `strokes = 3`, `reversals = 2`.
- **Peak sustained shake:** `confidence = 0.953`, `axis = 135.1°`, `axisConsistency = 0.98`, `pathEff = 0.03`, `maxAmp = 391 cnt`.
- **Cooldown discipline:** Consecutive detections during sustained shaking occurred strictly every `~356 ms` (≥ configured `350 ms` cooldown) — zero double-triggers inside cooldown.
- **No false positives during pauses** (`217732.308 → 217733.339`, `217733.567 → 217734.485`, `217736.578 → 217737.297`).
- **Clean shutdown:** `RIDEV_REMOVE` unregistered cleanly with zero errors.

