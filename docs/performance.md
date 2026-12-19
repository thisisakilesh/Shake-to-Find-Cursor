# Phase 6 — Performance Measurements

## Idle Footprint (`build\release\shake_cursor.exe`)

Full production stack active (`SingleInstanceGuard` + `SettingsStore` + `MouseTracker` + `ShakeDetector` + `CursorOverlayRenderer` + `MagnificationCursorVisibility` + `TrayIcon`):

| Metric | Phase 4 | Phase 5 | Phase 6 |
|---|---|---|---|
| Working set memory (idle) | `42.96 MB` | `34.83 MB` | **`35.32 MB`** |
| Idle CPU delta (2 s window) | `0.0000 s` | `0.0000 s` | `~0.00–0.0156 s` (1 OS tick) |
| Hidden-frame count | `0` | `0` | **`0`** |
| Polling loops / background threads | `0` | `0` | **`0`** |

Adding tray icon, settings UI, JSON persistence, single-instance guard, and startup manager increased idle RAM by only **0.49 MB**.
