# Phase 3 — Real-Hardware Calibration

## Baseline Data (Phase 2 Physical Mouse Run)

Observed diagonal shake from `raw_input_diag.exe` (~140 Hz, `~7 ms` nominal spacing, `0.132 ms` minimum burst interval):
- Alternating diagonal strokes: `+23/-13` → `-31/+19` → `+31/-26` → `-27/+18`
- Stroke duration: **~93–106 ms**
- Projected stroke amplitude: **~215–278 device counts**
- Mean stroke velocity: **~2,300–2,620 counts/s**

## Default Threshold Selection

| Parameter | Default | Rationale vs. Real Data |
|---|---|---|
| `microBinDurationNs` | `4 ms` | Coalesces `0.132 ms` bursts cleanly without smearing `~100 ms` strokes. |
| `analysisWindowDurationNs` | `650 ms` | Holds 4–6 natural strokes comfortably. |
| `maxInterStrokeGapNs` | `240 ms` | Allows brief pauses between strokes while rejecting unrelated gestures. |
| `minimumStrokeAmplitude` | `45 counts` | Well below typical ~215–278 count shakes while filtering micro-adjustments. |
| `referenceAmplitude` | `180 counts` | Natural shakes easily saturate the amplitude score. |
| `minimumVelocity` | `550 counts/s` | Rejects slow wandering/drawing while allowing gentle intentional shakes. |
| `referenceVelocity` | `1800 counts/s` | Natural ~2,400 counts/s shakes achieve full velocity credit. |
| `activationThreshold` | `0.72` | Triggered reliably by real capture and all 12 rotated synthetic angles (`0°–315°`). |
| `deactivationThreshold` | `0.40` | Wide hysteresis margin preventing oscillation. |
| `cooldownDurationNs` | `350 ms` | Suppresses duplicate triggers during trailing deceleration. |

## Live Diagnostic Tool

Run with a physical mouse to verify live detections and inspect confidence breakdown:

```powershell
Set-Location "<repo-root>"
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
.\build\release\shake_detector_diag.exe --duration 15 --verbose
```
