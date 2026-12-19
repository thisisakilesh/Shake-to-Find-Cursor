# Shake to Find Cursor

A lightweight, native Windows utility that detects rapid mouse shaking and temporarily enlarges a crisp GPU-rendered pointer so you can locate it instantly.

## Version & Status

- **Current version:** `0.1.0`
- **Status:** **Private / Beta** (unsigned release build)
- **Platform:** Windows 10 / 11 (x64)

## Technology

- **Language:** C++20
- **Input:** Win32 Raw Input (`RIDEV_INPUTSINK` + `GetRawInputData`)
- **Rendering:** Direct3D 11 + DXGI Composition Swap Chain + Direct2D 1.1 + DirectComposition
- **Cursor Visibility:** Windows Magnification API (`MagShowSystemCursor`)
- **UI & Shell:** Native Win32 (`Shell_NotifyIconW` system tray, Settings window)
- **Build & Packaging:** CMake 3.25+, Ninja / MSVC, GoogleTest, NSIS 3.12

## Security Principles

- **Offline-first:** Zero network calls, zero telemetry, zero analytics, zero accounts.
- **Least privilege:** Standard user (`asInvoker`), no administrator rights required, no `UIAccess`.
- **Clean architecture:** No DLL injection, no kernel drivers, no global hooks, no undocumented APIs.
- **Crash-safe cursor handling:** Never calls `SetSystemCursor` or modifies `HKCU\Control Panel\Cursors`; Windows DWM automatically restores cursor visibility if the process exits or terminates unexpectedly.
- **User-local configuration:** Stored atomically under `%LOCALAPPDATA%\ShakeToFindCursor\config.json`.
- **Opt-in startup:** `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` only when explicitly enabled by the user.

## Build From Source

> **End users do not need a development toolchain.** The standalone Release executable statically links its runtime dependencies and runs on stock Windows 10/11.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

See [CONTRIBUTING.md](CONTRIBUTING.md) and [docs/release-process.md](docs/release-process.md) for development and installer details.

## Known Limitations

- **Elevated (Administrator) applications:** Under Windows UIPI, a standard-user overlay sits behind elevated windows (Task Manager, Admin terminals). Your real cursor remains safe and recoverable.
- **Windows notification banners / system shell UI:** Shell surfaces render in higher OS z-order bands and may temporarily cover the overlay.
- **UAC / Secure Desktop:** Isolated by Windows; zero bypass attempted.
- **Unsigned beta builds:** Early `0.1.0` builds are not Authenticode-signed and may trigger standard Windows SmartScreen prompts.
- **Multi-monitor / mixed-DPI QA:** Design and unit tests cover negative virtual coordinates and mixed DPI; additional multi-display physical QA is recommended before public release.

## Documentation

- [Security Policy](SECURITY.md)
- [Contributing Guide](CONTRIBUTING.md)
- [Clean-Room Reference Policy](docs/reference-policy.md)
- [Release Process](docs/release-process.md)
- [Windows Boundaries & UIPI](docs/windows-boundaries.md)
- [Release Checklist](docs/release-checklist.md)

## License

This project is licensed under the [MIT License](LICENSE).
