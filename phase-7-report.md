# Phase 7 Report — Windows Boundary Compatibility, Reliability & Release Hardening

## 1. Objective
Harden **Shake to Find Cursor** for real Windows 10/11 environments and explicitly document documented vs. unsupported OS security/compositor boundaries without using hacks or unsafe APIs.

## 2. Baseline Status
- Phase Gate passed: **49/49** existing tests passing in both Debug and Release.
- Static security scan confirmed **0** forbidden APIs (`SetSystemCursor`, `SPI_SETCURSORS`, `CreateProcess`, `ShellExecute`, `SetWindowsHookEx`, `ZBID_*`, `CreateWindowInBand`, `WinHTTP`, `WinINet`, `powershell`, `UIAccess`, `requireAdministrator`).

## 3. Windows Integrity / UIPI & Boundary Findings
- **Normal apps:** Supported.
- **Elevated apps (UIPI):** LIMITATION — Medium-Integrity overlay sits behind High-Integrity windows; Raw Input and cursor safety continue unaffected.
- **Notification banners:** LIMITATION (Option B chosen) — no documented standard-user API places an app above Windows shell notification bands; real OS cursor remains safe.
- **UAC / Secure Desktop:** LIMITATION — OS isolates secure desktop; zero bypass attempted.
- Details: [windows-boundaries.md](docs/windows-boundaries.md), [notification-surfaces.md](docs/notification-surfaces.md), [elevated-apps.md](docs/elevated-apps.md).

## 4. Stress, Single-Instance & Hardening Tests
- Added `tests/Phase7HardeningTests.cpp` (**5/5 PASS**): 40-burst rapid continuous shake (~5,000+ events), live mid-animation settings changes, 50 enable/disable cycles, negative/mixed-DPI hotspot invariance, partial/truncated config recovery.
- **10× simultaneous single-instance stress** against live PID `8048`: **10/10** extra launches exited cleanly with exit code `0`.

## 5. Long-Run & Performance Snapshot
- Live running instance (PID `8048`, ~8 min uptime): **`12.75 MB`** trimmed working set, **`36.53 MB`** private memory, `1073` handles, `12` threads.
- Fresh idle baseline (Phase 6): `35.32 MB` WS, `~0%` CPU, `0` hidden frames.

## 6. Security Final Check
```text
Network:                       0
Telemetry:                     0
Admin requirement:             none (asInvoker)
UIAccess:                      none (uiAccess="false")
UAC bypass:                    none
DLL injection:                 none
Kernel driver:                 none
Global cursor modification:    none
SetSystemCursor:               0
SPI_SETCURSORS:                0
Undocumented window-band APIs: 0
PowerShell execution:          0
Shell command execution:       0
```

## 7. Files Added / Modified
- Added: `tests/Phase7HardeningTests.cpp`, `docs/windows-boundaries.md`, `docs/notification-surfaces.md`, `docs/elevated-apps.md`, `docs/reliability.md`, `docs/stress-testing.md`, `docs/long-run-testing.md`, `docs/phase-7-testing.md`, `phase-7-report.md`
- Modified: `tests/CMakeLists.txt`

## 8. Release-Readiness Assessment

**READY FOR PACKAGING**

*(With standard documented Windows UIPI/notification-band limitations, and recommending a manual multi-monitor + 1-hour soak test prior to public release.)*

## 9. Recommended Phase 8
**Phase 8 — Standalone Packaging & Distribution**: static/bundled MinGW runtime DLLs (or MSVC release build), clean portable ZIP / optional per-user installer, version resources, and release checklist.
