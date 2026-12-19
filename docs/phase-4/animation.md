# Phase 4 — Animation State Machine

## States

```text
Hidden
  │ SHAKE DETECTED
  ▼
Appearing   (EaseOutCubic, 150 ms: 1.0x → 3.2x, opacity 0.0 → 1.0)
  │ progress >= 1.0
  ▼
Visible     (holdTimeoutMs = 900 ms)
  │ elapsed >= holdTimeoutMs since last trigger
  ▼
Disappearing (EaseInOutCubic, 200 ms: 3.2x → 1.0x, opacity 1.0 → 0.0)
  │ progress >= 1.0
  ▼
Hidden      (window hidden, waitable timer canceled)
```

## Retrigger Semantics

- **While `Appearing` or `Visible`:** Resets `m_lastTriggerNs` to extend hold timeout without restarting scale from `1.0x`. Continuous shaking keeps the pointer enlarged smoothly.
- **While `Disappearing`:** Smoothly reverses back to `Appearing` starting from the *current interpolated scale and opacity*, with transition duration scaled proportionally to the remaining distance.

## Frame Pacing

- When `Hidden`: no timer is armed; `MsgWaitForMultipleObjectsEx` sleeps indefinitely (**0% CPU**).
- When visible: `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` paced to the active monitor's refresh rate (`EnumDisplaySettingsW`, clamped `30–360 Hz`, fallback `60 Hz`).
