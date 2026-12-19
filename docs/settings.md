# Settings Window

Built with native Win32 controls (`BUTTON`, `STATIC`, `EDIT`, `msctls_trackbar32`), zero external UI frameworks.

## Sections

- **General**
  - `Enable Shake to Find Cursor` — toggles detection immediately; disabling hides overlay and releases cursor suppression.
  - `Launch at Windows startup` — opt-in per-user `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`.
- **Detection**
  - `Sensitivity` slider (`0–100%`, maps to `activation_threshold` `0.95 → 0.50`).
  - `Cooldown (ms)` slider (`100–1500 ms`).
  - `Ignore while mouse button is held` checkbox (drag/CAD/painting safety).
- **Animation**
  - `Cursor Size` slider (`1.5×–6.0×`).
  - `Appear (ms)`, `Hold (ms)`, `Disappear (ms)` numeric controls.

## Live Updates

Clicking **Apply** validates, saves atomically to `%LOCALAPPDATA%\ShakeToFindCursor\config.json`, updates `ShakeDetector` and `CursorOverlayRenderer` live on the main message thread (zero data races), and syncs tray menu checkmarks. Closing the window hides it rather than terminating the tray utility.
