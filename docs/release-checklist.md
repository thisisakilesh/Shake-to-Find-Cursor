# Release Checklist — Shake to Find Cursor v0.1.0

- [x] Clean Debug & Release CMake builds succeed
- [x] Automated tests: **54/54 PASS** (Phases 2–7)
- [x] PE import audit: **0 MSYS2/MinGW runtime DLL dependencies** (`-static -static-libgcc -static-libstdc++`)
- [x] Clean-PATH smoke test (no `C:\msys64` on `PATH`): **PASS** (`35.7 MB` WS, `0.0000 s` idle CPU delta)
- [x] Original multi-resolution icon (`resources/app.ico`: `16, 32, 48, 256 px`) embedded in EXE, tray, and installer
- [x] Canonical version metadata (`0.1.0` / `0.1.0.0`) configured from `CMakeLists.txt`
- [x] Per-user NSIS 3.12 installer (`RequestExecutionLevel user`, `%LOCALAPPDATA%\Programs\ShakeToFindCursor`)
- [x] Running-instance check in both installer and uninstaller (via session mutex)
- [x] Startup registration NOT auto-enabled by installer
- [x] User configuration (`%LOCALAPPDATA%\ShakeToFindCursor\config.json`) preserved on uninstall
- [x] Clean `release/` folder (`ShakeToFindCursor-0.1.0-Setup.exe`, `SHA256SUMS.txt`, `README.txt`)
- [x] Authentic SHA-256 checksum generated
- [x] Static security audit: **0** network, telemetry, forbidden APIs, or undocumented APIs
- [ ] Authenticode code signing *(pending EV/OV certificate; currently unsigned beta)*
- [ ] Clean Windows VM install/upgrade/uninstall test *(no VM available locally)*
- [ ] Live multi-monitor / mixed-DPI QA *(single `1366×768` display locally)*
