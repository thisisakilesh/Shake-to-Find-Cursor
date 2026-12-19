Shake to Find Cursor — Version 0.1.0
=====================================

A lightweight, native Windows utility that enlarges the mouse pointer when you
rapidly shake the mouse so you can locate it immediately.

Features
--------
- Standalone single-file executable (no MSYS2 or runtime install required)
- Standard user privileges (no administrator rights needed)
- Offline-first: zero network access, zero telemetry
- Does not modify global Windows cursor schemes
- System tray icon with Enable/Disable, Settings, Launch at startup, and Exit
- User settings stored in: %LOCALAPPDATA%\ShakeToFindCursor\config.json

Usage
-----
1. Launch Shake to Find Cursor.
2. Look for the blue cursor badge icon in the Windows system tray (^ overflow).
3. Shake your mouse rapidly to enlarge the cursor.
4. Right-click the tray icon to open Settings or toggle Launch at startup.

Known Windows Limitations
-------------------------
- Because the app runs with standard user privileges, Windows UIPI prevents
  the enlarged overlay from appearing above elevated (Administrator) windows,
  Windows notification banners, or the UAC secure desktop. Your real cursor
  remains safe and recoverable at all times.
- This early 0.1.0 release binary is unsigned; Windows SmartScreen may show a
  standard warning for new unsigned software.

Uninstall
---------
Use Windows "Installed apps" / "Apps & features" or run Uninstall.exe inside
the installation folder. Your settings in %LOCALAPPDATA%\ShakeToFindCursor\
are preserved.
