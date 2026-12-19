# Windows UI Boundaries & UIPI Analysis

**Shake to Find Cursor** runs at **Medium Integrity (`asInvoker`, `uiAccess="false"`)** by design. No undocumented window bands (`CreateWindowInBand`, `ZBID_*`), UIAccess bypasses, UAC bypasses, or DLL injection are used.

| Surface | Overlay Visibility | Raw Input | Cursor Suppression Safety | Classification |
|---|---|---|---|---|
| Normal desktop apps (Explorer, browsers, editors) | Above target window | Yes | Safe (auto-restored) | **Supported** |
| Borderless/windowed games | Above window when unfocused/cursor shown | Yes | Safe | **Supported** |
| Elevated apps (Task Manager, Admin CMD/PowerShell) | **Behind elevated window (UIPI)** | Yes (`WM_INPUT` still delivers!) | Safe (never stuck) | **Not supported by Windows security boundary (LIMITATION)** |
| Windows notification banners / Action Center / Start | **May be covered by shell z-order band** | Yes | Safe (never stuck) | **Not supported by documented standard-user API (LIMITATION)** |
| UAC / Secure Desktop (`Winlogon`) | Hidden while OS switches desktop | Paused on secure desktop | Safe (recovers on return to `Default`) | **Not supported by Windows security boundary (LIMITATION)** |
| Exclusive fullscreen D3D | Covered by OS flip presentation | Yes | Safe | **Partially supported** |

## Decision

Standard-user integrity is preserved. Attempting to force our overlay above elevated apps, notification banners, or UAC would require undocumented window-band APIs or `uiAccess="true"` / Admin elevation, which are explicitly rejected to keep the application safe, clean, and least-privilege.
