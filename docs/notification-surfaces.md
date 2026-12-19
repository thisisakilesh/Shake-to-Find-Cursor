# Notification Banner Behavior

## Investigation

Evaluated documented Win32, DWM, Shell, and DirectComposition APIs for keeping a standard-user (`asInvoker`, `uiAccess="false"`) topmost window above Windows 10/11 toast notification banners.

- `WS_EX_TOPMOST` / `HWND_TOPMOST` places a window at the top of the **standard desktop band** only.
- Windows notification banners, Action Center, Start menu, and Shell chrome render in higher system UI bands managed by `explorer.exe` / `ShellExperienceHost`.
- **No documented standard-user Win32/DWM/DirectComposition API** permits a normal app to permanently sit above those system bands without undocumented `CreateWindowInBand` / `ZBID_*` calls or `uiAccess="true"`.

## Decision: Option B — Respect Windows Security/Compositor Model

Keep Windows notification banners above our overlay. The overlay remains safe, click-through, and the real OS cursor is always restored reliably when the animation completes.
