# Phase 3 — Shake Detector Architecture

## Pipeline

```text
Windows Raw Input (Phase 2)
   │
   ▼ MouseMovementEvent (platform-independent)
ShakeDetector (implements IMouseInputObserver)
   │
   ├─► Guards: absolute input, backward timestamp, idle gap, button-down drag guard
   ├─► MicroBinBuffer (4 ms temporal bins, fixed std::array<MicroBin, 256>)
   ├─► Principal-Axis Analysis (2x2 covariance eigenvector, rotation-invariant)
   ├─► Stroke Segmentation (projected dead-zone hysteresis, stack-allocated array)
   ├─► Direction Reversal & Balance Analysis
   ├─► Composite Confidence Scorer (6 normalized signals)
   ├─► State Machine (Idle → Tracking → Triggered → Cooldown → Idle)
   │
   ▼
DetectionResult (platform-independent)
   │
   ▼
SHAKE DETECTED callback (consumed by Phase 4 overlay)
```

## Components

| Component | Files | Responsibility |
|---|---|---|
| `ShakeDetectorConfig` | `include/detection/DetectionConfig.h` | All tunable thresholds, window durations, cooldown, and drag guard defaults. |
| `DetectionTypes` | `include/detection/DetectionTypes.h` | `DetectorState`, `Vec2`, `MicroBin`, `StrokeSummary`, `ConfidenceBreakdown`, `DetectionResult`, `ShakeDetectorStats`. |
| `MicroBinBuffer` | `include/detection/MicroBinBuffer.h`, `src/detection/MicroBinBuffer.cpp` | Allocation-free bounded ring buffer for 4 ms aggregation, eviction, path/net distance, and principal axis. |
| `ShakeDetector` | `include/detection/ShakeDetector.h`, `src/detection/ShakeDetector.cpp` | Pure C++20 detection engine with explicit state machine, hysteresis, cooldown, and callback hooks. |
| `shake_detector_diag` | `src/diag/shake_detector_diag.cpp` | Console diagnostic tool connecting Phase 2 Raw Input directly to `ShakeDetector`. |

## Isolation Guarantees

- `shake_detection` links **only** `shake_input_core` (zero Win32 headers, zero `GetCursorPos`, zero `RAWINPUT`, zero Direct2D/Direct3D).
- Completely independent of screen resolution, monitor layout, negative virtual coordinates, and DPI scaling.
- Zero cursor modification calls anywhere in Phase 3.
