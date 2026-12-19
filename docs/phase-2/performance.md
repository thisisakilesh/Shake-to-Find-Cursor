# Phase 2 — Performance Measurements

## Environment

- **OS:** Windows 10/11 (x64)
- **Compiler:** MSYS2 UCRT64 GCC 16.2.0 (`-std=c++20`, `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`)
- **Build System:** CMake 4.4.3 + Ninja 1.13.2
- **Binary:** `build\release\shake_cursor.exe`

## Measured Idle Footprint

Measured over a 2-second sampling window after 2 seconds of warm-up:

| Metric | Measurement |
|---|---|
| Process state | Running (`HWND_MESSAGE` + `RIDEV_INPUTSINK` active) |
| Working set memory | **7.32 MB** |
| CPU time at `t0` | `0.015625 s` |
| CPU time at `t0 + 2 s` | `0.015625 s` |
| **Idle CPU delta** | **0.0000 s (0%)** |

## Active Input Characteristics (Physical Mouse Run, 10 s)

| Metric | Measurement |
|---|---|
| `WM_INPUT` messages | `980` |
| Parsed mouse events | `980` (100%, 0 errors) |
| Delivered movement/button events | `865` |
| Zero-delta packets filtered | `115` |
| Nominal report interval (observed) | `~7.0 ms` (~140 Hz) |
| Minimum inter-event interval | `0.132 ms` |

## Architecture Characteristics

- **Event-driven kernel wait:** The main thread blocks inside `GetMessageW` with zero polling and zero timers.
- **Steady-state allocation:** `MouseTracker` pre-allocates `m_rawBuffer` once at startup to avoid heap allocations per `WM_INPUT` packet.
- **Observed shake waveform (bonus calibration data for Phase 3):** Diagonal back-and-forth shaking produced clean ~100 ms strokes with peak per-report deltas of `23–31` counts (~200–350 counts per stroke), strongly matching the Phase 1 analytical thresholds and confirming the need for rotation-invariant principal-axis detection.
