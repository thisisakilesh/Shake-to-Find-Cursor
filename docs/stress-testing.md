# Phase 7 — Stress Testing

Automated stress scenarios verified in `tests/Phase7HardeningTests.cpp`:

1. **Rapid continuous shake (40 bursts, ~5,000+ events across 0°/45°/90°/135°):** Bounded buffer (`<= 256` bins), finite confidence `[0, 1]`, consistent detections, zero crashes.
2. **Live settings update mid-animation:** Swapping `targetScale`, `appearDurationMs`, `holdTimeoutMs`, and `disappearDurationMs` during `Appearing` keeps scale/opacity finite and bounded, then transitions cleanly to `Hidden`.
3. **50 rapid Enable/Disable cycles mid-animation:** `50` suppressed, `50` restored, `0` failures, `0` drift.
4. **Negative & mixed-DPI virtual coordinates:** `(0, 0)`, `(-1920, 0)`, `(-2560, -1440)`, `(3840, 1080)` across `1.0×–3.2×` preserve exact tip hotspot alignment.
5. **Partial & truncated JSON configs:** Valid fields preserved where parseable; corrupt/truncated files recover safely without crashing.

Live OS stress verified:
- **10× simultaneous launches of `shake_cursor.exe`** against active PID `8048`: **10/10** secondary launches exited cleanly with exit code `0`.
