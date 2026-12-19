# Phase 1 — Windows API Analysis, Visualization Comparison & Security

---

## 1. Mouse Input Mechanism Comparison

| Mechanism | Latency | Reliability | Idle CPU | Compatibility | Complexity | Gaming Compatibility | Security / AV Profile |
|---|---|---|---|---|---|---|---|
| **Raw Input (`WM_INPUT` + `RIDEV_INPUTSINK` + `GetRawInputData`)** | Very low (kernel-buffered event) | High; provides hardware relative deltas unaffected by screen edges or `ClipCursor` | **~0%** (purely event-driven) | Windows Vista–11; handles mice, touchpads, RDP (`MOUSE_MOVE_ABSOLUTE`) | Low–Moderate | **Excellent**; never delays or drops game input, cannot be timed out by the OS | **Very clean**; standard documented API, rarely flagged by AV |
| **`GetCursorPos` (event-triggered or polled)** | Low if event-triggered; variable if polled | Medium; clips at monitor edges and fails when cursor is locked | ~0% if driven by `WM_INPUT`, **non-zero if polled** | High, but loses precision under acceleration/clipping | Very low | Poor for locked-cursor/edge scenarios | Clean |
| **`SetWindowsHookEx(WH_MOUSE_LL)`** | Adds synchronous hop to **every** mouse event system-wide | Medium; Windows silently unhooks slow callbacks (`LowLevelHooksTimeout`) | ~0% when idle, **high overhead at 1000–8000 Hz** | Blocked from elevated windows by UIPI | Low | **Poor**; noticeable micro-stutter and input lag; disliked by anti-cheat systems | **High false-positive risk**; commonly flagged as keylogger/spyware behavior by AV/EDR |
| **Timer Polling (`GetCursorPos` loop)** | High (bounded by timer interval) | Poor; misses fast reversals between ticks | **Poor** (constant wakeups) | High | Very low | Poor (misses rapid flicks) | Clean, but wasteful |
| **DirectInput / XInput** | Low | Poor for global desktop tracking (deprecated for mice; focus-dependent) | Low–Moderate | Legacy API; not designed for background utilities | High | Poor for background desktop use | Clean |

### Recommendation: **Raw Input (`WM_INPUT` + `RIDEV_INPUTSINK` + `GetRawInputData`)**

We will register a generic mouse device (`HID_USAGE_PAGE_GENERIC` / `HID_USAGE_GENERIC_MOUSE`) with `RIDEV_INPUTSINK` on a hidden message-only window and **parse every `RAWINPUT` packet via `GetRawInputData`** (using `GetRawInputBuffer` in future phases if profiling ever shows 4000–8000 Hz queue pressure).

- Use **`lLastX` / `lLastY`** relative deltas for shake detection (immune to screen-edge clamping and mouse-pointer speed quirks).
- Handle **`MOUSE_MOVE_ABSOLUTE`** (RDP, VMs, absolute tablets) by computing consecutive differences normalized to the virtual desktop rectangle.
- Use **`GetCursorPos`** **only** for placing the visual overlay on screen.

---

## 2. Cursor Visualization Approach Comparison

| Approach | Visual Quality | Smooth Scaling | Global OS Safety | App Custom Cursors | Highlight / Halo Support | Refresh / Perf | Complexity |
|---|---|---|---|---|---|---|---|
| **Swap system cursors (`SetSystemCursor`)** | Native scheme fidelity up to 256 px | Poor (per-frame disk/resource loads; discrete frame sizes) | **Risky** (hard kill leaves giant cursor until restored) | **No** | **No** | Moderate (heavy I/O + kernel churn during animation) | Moderate |
| **Custom static `.cur` replacement** | Fixed quality | Poor | Risky (same global mutation) | No | No | Low if static | Low |
| **GDI Layered Window (`UpdateLayeredWindow` + DIB)** | Good | Good (CPU-bound scaling) | **Safe** (process exit removes overlay immediately) | Yes (can draw halo/cursor) | Yes | Moderate (CPU bitmap upload every frame) | Low–Moderate |
| **Direct2D + `UpdateLayeredWindow`** | High (anti-aliased vector/bitmap) | High | **Safe** | Yes | Yes | Moderate (GPU render → CPU readback → layered upload) | Moderate |
| **Direct2D 1.1 + Direct3D 11 + DXGI + DirectComposition (Topmost Click-Through Overlay)** | **Excellent** (crisp GPU-accelerated premultiplied alpha) | **Excellent** (60–360 Hz, arbitrary scale, zero per-frame disk I/O) | **Safe** (never mutates global OS state) | **Yes** | **Yes** (smooth glow/ring, DPI-crisp cursor copy) | **Excellent** (zero readback, hardware-composited) | Moderate–High |
| **DirectComposition + Magnifier API (`MagSetWindowSource`)** | Variable (blurs raster pixels) | Fair | Safe | Yes | Limited | Heavy (screen capture overhead) | High |

### Recommendation: **Direct2D + Direct3D 11 + DXGI + DirectComposition Transparent Overlay**

We will render into a small, topmost, click-through overlay window:
```text
WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP
```
- Bound to a `IDCompositionTarget` / `IDCompositionVisual` backed by a premultiplied-alpha DXGI composition swap chain (`DXGI_ALPHA_MODE_PREMULTIPLIED`).
- **On activation** (or when `GetCursorInfo` reports a new cursor handle), capture the current system cursor image once via `DrawIconEx` into a high-resolution offscreen texture (or fall back to a crisp built-in vector arrow when capture is unavailable) and cache it on the GPU.
- **Per animation frame**, update only the transform/scale/opacity and window position — **no disk I/O, no `SetSystemCursor`, no CPU readback**.
- **On exit, crash, or hard kill**, the DWM automatically destroys the window and visual tree; the user's real OS cursor is never corrupted.
- **Architecture seam:** Wrap rendering behind an `ICursorOverlay` interface so alternative renderers (e.g., GDI fallback for environments without D3D/DComp or software rasterization via WARP) remain cleanly isolated.

---

## 3. Security & Compatibility Analysis

| Area | Risk / Behavior | Engineering Mitigation |
|---|---|---|
| **Antivirus / Windows Defender** | Unsigned binaries using `WH_MOUSE_LL` or DLL injection frequently trigger heuristic warnings. | Avoid hooks and injection entirely. Use only documented `RegisterRawInputDevices`, DirectComposition, and `Shell_NotifyIconW`. Code-sign release binaries when distributing publicly. |
| **Privilege level** | Requesting Administrator triggers UAC prompts and expands blast radius unnecessarily. | Run at **standard user integrity (Medium Integrity)**. Do not embed `requireAdministrator` in the manifest. |
| **Elevated (Admin) applications & UIPI** | A Medium-Integrity overlay cannot draw on top of High-Integrity windows (Task Manager, elevated terminals). | Accepted documented limitation for standard-user builds. Raw Input continues receiving events; overlay simply falls behind elevated windows cleanly without crashing. Optional future signed-build path: `uiAccess="true"` in a trusted directory (never mandatory). |
| **UAC / Secure Desktop** | Isolated Winlogon desktop blocks standard user windows and input sinks. | Expected OS security boundary. Do not attempt to bypass. Automatically recover when user returns to `Default` desktop (handle `WM_WTSSESSION_CHANGE` / resume cleanly). |
| **Games & Anti-Cheat** | Hooks, overlays, or cursor mutation can interfere with anti-cheat or cause micro-stutter. | Raw Input is passive and read-only. Never inject DLLs or call `SetWindowsHookEx`. Suppress activation when `SHQueryUserNotificationState` reports `QUNS_RUNNING_D3D_FULL_SCREEN`, `QUNS_BUSY`, or `QUNS_PRESENTATION_MODE`, or when cursor is hidden (`!(CURSORINFO.flags & CURSOR_SHOWING)`). Provide a quick tray toggle to pause detection. |
| **Exclusive fullscreen apps** | Topmost desktop overlays do not composite over exclusive fullscreen D3D surfaces. | Automatic suppression via `SHQueryUserNotificationState` avoids wasted GPU frames. |
| **Remote Desktop (RDP) / VMs** | RDP frequently sends `MOUSE_MOVE_ABSOLUTE` events and software-rendered graphics adapters. | Support absolute-coordinate deltas in `MouseTracker`. Support D3D11 WARP fallback if hardware D3D/DirectComposition creation fails. |
| **Startup behavior** | Users expect optional launch at sign-in. | Opt-in only via `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` (per-user, no admin needed). Never write to `HKLM`. |
| **Multiple user sessions / Fast User Switching** | Per-session window stations isolate input and rendering; mutexes must not collide globally. | Use a **session-local named mutex** (`Local\ShakeCursor_SingleInstance`), never `Global\`. Listen to session lock/unlock events to reset detector state cleanly. |
| **Crash safety** | Process crash must not alter user desktop state. | Because we do not call `SetSystemCursor` or modify registry cursor schemes, any crash or `TerminateProcess` leaves Windows completely intact. |
| **Privacy / Network** | Motion tracking utilities can look suspicious if they touch the network. | **Zero network access, zero telemetry, zero logging of cursor coordinates** in production logs (log only state transitions, errors, and anonymized metrics when debug logging is explicitly enabled). |

---

## 4. Notable Edge Cases

1. **Software/touchpad absolute input:** Touchpads and stylus pens may emit `MOUSE_MOVE_ABSOLUTE` or `CURSOR_SUPPRESSED`; handle absolute packets separately and ignore suppressed touch cursor states.
2. **High-DPI cursor capture:** When capturing the active cursor image for the overlay, query bitmap dimensions accurately and normalize against the cursor hotspot (`ICONINFO::xHotspot`, `yHotspot`) so scaling anchors cleanly at the pointer tip, not the top-left corner.
3. **Overlay flicker on initial show:** Keep the DirectComposition window permanently created (hidden or fully transparent/offscreen when `NORMAL` — zero-size or `ShowWindow(SW_HIDE)` so it consumes zero compositor passes when idle), and reveal only after the first valid frame is committed.
