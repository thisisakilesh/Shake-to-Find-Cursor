# Phase 4 — Overlay Window Design

## Window Styles

```cpp
WS_EX_LAYERED
| WS_EX_TRANSPARENT
| WS_EX_TOPMOST
| WS_EX_NOACTIVATE
| WS_EX_TOOLWINDOW
| WS_EX_NOREDIRECTIONBITMAP
```

- **Click-through:** `WS_EX_LAYERED | WS_EX_TRANSPARENT` plus `WM_NCHITTEST → HTTRANSPARENT`. Mouse clicks, drags, right-clicks, and scroll events pass directly to underlying windows.
- **Focus-safe:** `WS_EX_NOACTIVATE` plus `WM_MOUSEACTIVATE → MA_NOACTIVATE` and `SWP_NOACTIVATE`.
- **Topmost without bypassing OS security:** Above normal desktop windows; standard user (`asInvoker`), never attempts to cover UAC/secure desktop or elevated windows.
- **No GDI redirection surface:** `WS_EX_NOREDIRECTIONBITMAP` eliminates redundant GDI backing memory for pure DirectComposition transparency.
- **Hidden when idle:** `ShowWindow(SW_HIDE)` whenever `OverlayAnimationState::Hidden` so DWM performs zero composition work at rest.

## Coverage Strategy: Compact Floating Window (vs. Full Virtual Desktop)

We chose a **single compact floating overlay window** (~`320×320 px` scaled by active monitor DPI) centered around the cursor hotspot instead of a full virtual-desktop swap chain:
- Much lower VRAM usage across dual/triple/4K monitors.
- Avoids GPU max-texture dimension limits on wide setups.
- Seamless mixed-DPI support by resizing only when the cursor enters a monitor with a different DPI.
- Safe negative virtual-screen positioning via signed `SetWindowPos` coordinates.
