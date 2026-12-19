# Phase 5 — Animation Polish

The Phase 4 animation architecture is preserved intact:
- **Appear:** `150 ms`, `EaseOutCubic`, `1.0× → 3.2×`, opacity `0.0 → 1.0`.
- **Hold:** `900 ms` after the most recent `SHAKE DETECTED` event.
- **Disappear:** `200 ms`, `EaseInOutCubic`, `3.2× → 1.0×`, opacity `1.0 → 0.0`.
- **Retrigger:** Extends hold timeout while `Appearing`/`Visible`; smoothly reverses from current interpolated scale/opacity while `Disappearing`.

## Phase 5 Synchronization Refinement

To eliminate any single-frame double-cursor flash:
1. **On trigger:** `Application::notifyOverlayTriggered()` calls `m_cursorVisibility->acquireSuppression()` **before** `m_overlay->showOrRefresh()`.
2. **On animation completion (`Hidden`):** `m_overlay->update()` hides the overlay window **first**, then `Application` immediately calls `m_cursorVisibility->releaseSuppression()`.
3. **On shutdown:** Timer canceled → overlay hidden → `m_cursorVisibility->recoverIfNecessary()` → `MagUninitialize()`.

No smoothing was added to Raw Input used by `ShakeDetector`; detection remains untouched and authoritative.
