# Phase 6 — Testing & Verification

## Automated Tests (`shake_cursor_tests`, GoogleTest 1.18.0)

- **Debug:** **49/49 PASS (100%)**
- **Release:** **49/49 PASS (100%)**, `4.93 s`

| Phase | Suite | Passed |
|---|---|---|
| Phase 2 | `MouseMovementEventTest` + `InputAbstractionTest` | **11/11** |
| Phase 3 | `MicroBinBufferTest` + `ShakeDetectorTest` | **15/15** |
| Phase 4 | `OverlayAnimationTest` | **6/6** |
| Phase 5 | `CursorVisibilityTest` | **7/7** |
| Phase 6 | `UserSettingsTest` | **10/10** |
| **Total** | | **49/49** |

## Live Runtime Checks Verified

- **Single-instance enforcement:** Second instance exited immediately with code `0` while primary stayed alive.
- **First-launch config generation:** Verified `%LOCALAPPDATA%\ShakeToFindCursor\config.json` created atomically with exact Phase 5 defaults.
- **Idle footprint:** `35.32 MB` working set.

## Manual Verification Pending User Check

Run `.\build\release\shake_cursor.exe` directly (no console needed!) and confirm:
- Tray icon appears in the notification area.
- Right-click opens menu (`Enabled`, `Settings...`, `Launch at startup`, `About`, `Exit`).
- Toggling `Enabled` disables/enables shake response immediately.
- Changing Sensitivity / Cursor Size / Hold Duration in Settings applies live and persists after restarting.
- Clicking `Exit` removes the tray icon and leaves the real cursor visible.
