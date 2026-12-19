# Phase 4 — DPI & Multi-Monitor Strategy

- **DPI Awareness:** `PerMonitorV2` declared in `resources/app.manifest` and reinforced via `SetProcessDpiAwarenessContext`.
- **Coordinate Separation:**
  - `Raw Input` relative deltas → `ShakeDetector` (100% DPI- and monitor-independent).
  - `GetCursorPos()` → `CursorOverlayRenderer` placement **only** (signed virtual-screen physical pixels, supporting negative X/Y origins).
- **Hotspot Anchor:** `computeHotspotAnchoredOrigin(cursorPos, {padPx, padPx}, 1.0)` positions the overlay window so the vector geometry tip `(0, 0)` always lands pixel-for-pixel on `GetCursorPos()`, regardless of current scale factor.
- **Mixed-DPI Scaling:** `GetDpiForMonitor(hMon, MDT_EFFECTIVE_DPI, ...)` computes `dpiScale = dpiX / 96.0`. Both the vector pointer height and compact surface dimensions adapt automatically when moving across monitors of different DPIs.
