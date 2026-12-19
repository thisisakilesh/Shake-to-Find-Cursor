# Phase 8 Report — Standalone Packaging, Installer & Distribution

## 1. Release Version
**`0.1.0`** (single source of truth in `CMakeLists.txt` → generated `AppVersion.h`, `app.rc`, and `ShakeToFindCursor.nsi`).

## 2. Build Environment
- Windows 10/11 (x64)
- MSYS2 UCRT64 GCC 16.2.0 (`-std=c++20`)
- CMake 4.4.3 + Ninja 1.13.2 + NSIS 3.12

## 3. Release Build Result
- Debug: **PASS** (`54/54` tests)
- Release: **PASS** (`54/54` tests, `2.47 s`)
- Standalone executable: `2,763.6 KB` (`build\release\stage\shake_cursor.exe`)

## 4. Runtime Dependency Audit (PE Imports)
Before Phase 8, `shake_cursor.exe` depended on `libgcc_s_seh-1.dll` and `libstdc++-6.dll`.
After linking with `-static -static-libgcc -static-libstdc++`, **zero MSYS2/GCC DLLs remain**. Every PE import is a built-in Windows 10/11 system DLL:
- `ADVAPI32.dll`, `COMCTL32.dll`, `d2d1.dll`, `d3d11.dll`, `dcomp.dll`, `GDI32.dll`, `KERNEL32.dll`, `api-ms-win-crt-*.dll`, `SHCORE.dll`, `SHELL32.dll`, `USER32.dll`.

## 5. MSYS2 Dependency Decision
**Statically linked** GCC/libstdc++/winpthread runtimes into `shake_cursor.exe`. Users never need MSYS2, MinGW, or redistributed runtime DLLs.

## 6. Installer Technology
**NSIS 3.12** (installed via MSYS2 `pacman`, zlib compression, Unicode amd64). Selected for simplicity, transparency, mature uninstall support, and tiny `843.8 KB` setup size.

## 7. Installation Behavior
- Per-user (`RequestExecutionLevel user` — zero admin required)
- Default directory: `%LOCALAPPDATA%\Programs\ShakeToFindCursor`
- Start Menu shortcuts + optional Desktop shortcut
- Checks session mutex before installing; asks user to exit if running
- Does **NOT** auto-enable `Launch at startup`

## 8. Uninstallation Behavior
- Checks session mutex before uninstalling
- Removes executable, `README.txt`, `Uninstall.exe`, shortcuts, `HKCU\...\Run` entry (if enabled), and uninstall registry metadata
- **Preserves** `%LOCALAPPDATA%\ShakeToFindCursor\config.json` as user data

## 9. User-Data Handling
Settings remain strictly under `%LOCALAPPDATA%\ShakeToFindCursor\config.json` (never inside install directory).

## 10. Startup Handling
Unchanged Phase 6 opt-in `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` with safely quoted path.

## 11. Executable Metadata & Icon
- Original multi-resolution icon (`resources/app.ico`: `16, 32, 48, 256 px`) embedded via `resources/app.rc.in` (ID `101`).
- Verified Windows `VersionInfo`: `ProductName = Shake to Find Cursor`, `ProductVersion = 0.1.0`, `FileVersion = 0.1.0.0`, `OriginalFilename = shake_cursor.exe`.
- `TrayIcon` loads embedded icon resource `101` (with programmatic fallback).

## 12. Code-Signing Status
**Unsigned** (no Authenticode certificate available). No fake or self-signed certificate was used.

## 13. SmartScreen Considerations
Early unsigned releases may trigger standard Windows SmartScreen prompts. No obfuscation, packers, or SmartScreen bypasses are used.

## 14. Security Audit
```text
Network:                       0
Telemetry:                     0
Admin requirement:             none (asInvoker / RequestExecutionLevel user)
UIAccess:                      none
UAC bypass:                    none
DLL injection:                 none
Kernel driver:                 none
Global cursor modification:    none
SetSystemCursor:               0
SPI_SETCURSORS:                0
Shell execution:               0
PowerShell execution:          0
Automatic downloads:           0
Hidden persistence:            0
```

## 15. Clean-Machine & Upgrade Test Status
- **Clean-PATH smoke test** (`PATH=C:\Windows\system32;C:\Windows`, no MSYS2): **PASS** (`ALIVE`, `35.7 MB` WS, `0.0000 s` idle CPU delta).
- **Clean Windows VM test / in-place upgrade test:** Not executed locally (no clean VM available).

## 16. Performance Results (Standalone Release)
- Working set (idle): **`35.7 MB`**
- Idle CPU delta (2 s): **`0.0000 s (0%)`**
- Hidden frames: **`0`**

## 17. Automated Tests
- Phase 2: `11/11`
- Phase 3: `15/15`
- Phase 4: `6/6`
- Phase 5: `7/7`
- Phase 6: `10/10`
- Phase 7: `5/5`
- **Total: `54/54 PASS`**

## 18. Release Artifacts & SHA-256 Hashes
Located in `release\`:
- `ShakeToFindCursor-0.1.0-Setup.exe` (`864,016 bytes` / `843.8 KB`)
- `README.txt` (`1,512 bytes`)
- `SHA256SUMS.txt`:
  ```text
  f210293020eab29f9d30103b80a0a35a035abb205affc53581768fe1c62d630b  ShakeToFindCursor-0.1.0-Setup.exe
  ```

## 19. Known Limitations
- Unsigned binary (needs real Authenticode certificate before public launch).
- Clean Windows VM install/uninstall and multi-monitor/mixed-DPI QA remain to be run on separate hardware/VM.
- Standard-user UIPI / Windows notification-banner z-order boundaries (documented in Phase 7).

## 20. Final Status

```text
READY FOR PRIVATE/BETA DISTRIBUTION
```
