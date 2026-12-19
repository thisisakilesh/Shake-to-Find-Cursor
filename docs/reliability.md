# Reliability & Crash Safety

- **Zero global cursor mutation:** `SetSystemCursor` and `SPI_SETCURSORS` are never called anywhere in the codebase (verified by static security scan).
- **Idempotent cursor suppression:** `CursorVisibilityGuard` prevents counter drift across 50+ rapid enable/disable cycles and double-acquire/double-release calls.
- **Crash recovery:** `TerminateProcess` probe verified that Windows DWM automatically restores cursor visibility when the Magnification context closes.
- **Graceful graphics fallback:** Hardware D3D11 creation automatically falls back to WARP; `D2DERR_RECREATE_TARGET` and `DXGI_ERROR_DEVICE_REMOVED` trigger clean resource recreation.
- **Configuration resilience:** Missing, partial, truncated, oversized (>64 KB), NaN/Infinity, and malformed JSON files recover cleanly to safe defaults without crashing.
- **Single-instance safety:** 10 simultaneous launches confirmed exactly 1 primary instance stays alive and all secondary launches exit cleanly with code `0`.
