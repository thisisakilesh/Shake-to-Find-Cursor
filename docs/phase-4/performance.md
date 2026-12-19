# Phase 4 — Performance Measurements

## Measured Idle Footprint (`build\release\shake_cursor.exe`)

Full integrated pipeline initialized (`MouseTracker` + `ShakeDetector` + `CursorOverlayRenderer` with hardware D3D11, DXGI flip-sequential swap chain, Direct2D 1.1, and DirectComposition):

| Metric | Measurement |
|---|---|
| Process state | Alive, overlay `Hidden` |
| Working set memory | **42.96 MB** (includes GPU driver/D3D11/D2D runtime pages) |
| Idle CPU (`t0` → `t0 + 2 s`) | `0.125 s` → `0.125 s` |
| **Idle CPU delta** | **0.0000 s (0%)** |
| Frames rendered while hidden | **`0`** |

## Architectural Efficiency

- Compact floating composition surface (~`320×320 px` scaled by active monitor DPI) instead of a full virtual-desktop swap chain.
- Zero per-frame resource creation (`ID2D1PathGeometry`, brushes, and stroke style created once).
- Waitable timer is **completely canceled** when `OverlayAnimationState::Hidden` — zero polling, zero wakeups, zero `while(true) Sleep(1)` loops.
