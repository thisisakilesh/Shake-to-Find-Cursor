# Security Policy

## Supported Versions

| Version | Status |
|---|---|
| `0.1.x` | Private / Beta (unsigned — no formal security guarantee for beta builds) |

Supported operating systems: **Windows 10 / 11 (x64)**.

## Reporting a Vulnerability

*(Security contact placeholder: configure a private repository security advisory or contact address before making this repository public.)*

Please do not disclose suspected security issues in public issues before a fix or assessment is prepared.

## Security Architecture Summary

- **Standard user only:** `requestedExecutionLevel level="asInvoker"`, `uiAccess="false"`.
- **Offline & private:** Zero network communication, zero telemetry, zero analytics, zero credentials accessed.
- **Safe input handling:** Passive Win32 Raw Input (`RIDEV_INPUTSINK` + `GetRawInputData`) — no `SetWindowsHookEx`, no keyboard logging.
- **Safe cursor suppression:** Uses the documented Windows Magnification API (`Magnification.dll` loaded strictly via `LOAD_LIBRARY_SEARCH_SYSTEM32`). Never calls `SetSystemCursor` or `SPI_SETCURSORS`, and never modifies global cursor schemes.
- **Untrusted config defense:** 64 KB cap, strict schema/range validation, NaN/Infinity rejection, atomic temp-file replacement.

## Prohibited Behavior

This project intentionally forbids: DLL injection, remote thread injection, kernel drivers, UAC bypass, `UIAccess` abuse, undocumented window-band APIs, hidden persistence, PowerShell/shell execution from runtime or installer, and silent downloads.
