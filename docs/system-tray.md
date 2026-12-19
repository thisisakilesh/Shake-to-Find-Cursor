# System Tray Integration

Implemented via Win32 `Shell_NotifyIconW` (`include/ui/TrayIcon.h`, `src/ui/TrayIcon.cpp`).

- **Icon:** Original 32×32 circular badge + arrow silhouette generated programmatically at runtime via `CreateIconIndirect` (zero external assets).
- **Menu:** `Shake to Find Cursor`, `Enabled` (checkmark synced to real `UserSettings::enabled`), `Settings...`, `Launch at startup` (synced to actual `HKCU\...\Run` entry), `About`, `Exit`.
- **Explorer Restart:** Listens for `RegisterWindowMessageW(L"TaskbarCreated")`, deletes stale icon entry, and re-adds it cleanly without duplicates.
- **Focus Safety:** Uses standard `SetForegroundWindow` + `TrackPopupMenu` + `PostMessageW(WM_NULL)` dismissal pattern.
- **Shutdown:** Explicitly calls `Shell_NotifyIconW(NIM_DELETE, ...)` and `DestroyIcon`.
