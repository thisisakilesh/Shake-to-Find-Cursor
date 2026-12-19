# Phase 3 — State Machine, Hysteresis & Cooldown

## States

```text
Idle
  │ valid relative movement arrives
  ▼
Tracking
  │ confidence >= activationThreshold (0.72)
  │ AND qualifiedStrokes >= 3
  │ AND qualifiedReversals >= 2
  ▼
Triggered  (emits DetectionResult.detected = true ONCE)
  │ immediate transition (prevents repeated firing)
  ▼
Cooldown   (350 ms; ignores re-triggering while active)
  │ elapsed >= cooldownDurationNs
  │ AND confidence < deactivationThreshold (0.40) [or idle gap]
  ▼
Idle
```

## Guards & Edge-Case Transitions

- **Button-down guard (`ignoreWhileMouseButtonDown = true`):** Clears active bins and transitions `Tracking → Idle` whenever any button is pressed.
- **Idle gap (`> 2.0 s`):** Clears active bins and returns cleanly to `Idle` (once any active cooldown has elapsed).
- **Absolute input (`event.absolute == true`):** Increments `eventsIgnoredAbsolute` and leaves relative tracking untouched.
- **Backward timestamps (`t < lastT`):** Rejected safely; increments `eventsIgnoredInvalidTime`.
- **`dt == 0` bursts:** Clamped by `minDtNs = 0.25 ms` during velocity calculation so division by zero is impossible.

## Hysteresis

Separate `activationThreshold = 0.72` and `deactivationThreshold = 0.40`, combined with the immediate `Triggered → Cooldown` transition, prevent oscillation near the threshold and guarantee exactly one `detected = true` emission per shake burst.
