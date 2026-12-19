# Launch at Windows Startup

Implemented in `include/platform/windows/StartupManager.h` and `src/platform/windows/StartupManager.cpp`.

- **Registry key:** `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`
- **Value name:** `ShakeToFindCursor`
- **Format:** Safely quoted executable path (e.g. `"%LOCALAPPDATA%\Programs\ShakeToFindCursor\shake_cursor.exe"`).
- **Opt-in only:** Created only when the user explicitly enables `Launch at startup`; removed cleanly when disabled.
- **Least privilege:** Per-user only, zero admin privileges, zero scheduled tasks, zero services, zero `HKLM` writes.
