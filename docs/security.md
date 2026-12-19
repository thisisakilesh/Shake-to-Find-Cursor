# Security Review (Phase 6)

- **Network calls:** `0`
- **Telemetry / analytics / accounts:** `0`
- **Admin requirement:** None (`requestedExecutionLevel level="asInvoker"`)
- **UIAccess:** None (`uiAccess="false"`)
- **UAC bypass / DLL injection / hooks:** None
- **Global cursor scheme modification (`SetSystemCursor` / `SPI_SETCURSORS`):** None
- **Config parsing safety:** Untrusted-input parser with 64 KB cap, strict range checks, NaN/Infinity rejection, unknown-key skipping, and atomic `.tmp` replacement. Never executes config contents.
- **Single instance:** Session-local `Local\ShakeToFindCursor_SingleInstance` mutex (does not cross user sessions).
- **Startup:** Opt-in `HKCU\...\Run` only, safely quoted executable path.
- **DLL loading:** `Magnification.dll` loaded strictly with `LOAD_LIBRARY_SEARCH_SYSTEM32`.
