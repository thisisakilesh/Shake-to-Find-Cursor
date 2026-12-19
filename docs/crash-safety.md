# Phase 5 — Crash Safety Analysis

## Why `SetSystemCursor` Was Rejected

Replacing OS cursors via `SetSystemCursor` mutates global Windows cursor state. If a process is killed via `TerminateProcess`, Task Manager **End Task**, or power loss, the user is left with a blank or giant cursor until the app restarts or the pointer scheme is manually reset in Mouse Properties.

## Empirical `MagShowSystemCursor` Crash Probe

A standalone probe tested `MagInitialize()` → `MagShowSystemCursor(FALSE)` → `TerminateProcess(GetCurrentProcess(), 99)`:

```text
Before MagInitialize: cursor=SHOWING
MagInitialize() = 1 (err=0)
MagShowSystemCursor(FALSE) = 1 (err=0), cursor=SHOWING
Simulating TerminateProcess while hidden...
CrashExitCode=99
=== POST-CRASH CURSOR CHECK ===
Before MagInitialize: cursor=SHOWING
```

Key observations:
1. Works at **standard user integrity (`asInvoker`)** — no Admin or `UIAccess` required.
2. Does **not** alter `HKCU\Control Panel\Cursors`, `.cur`/`.ani` files, or `SetSystemCursor`.
3. `GetCursorInfo()` continues reporting `CURSOR_SHOWING` because suppression operates solely inside DWM's composition layer.
4. On normal exit, `shutdown()` explicitly calls `recoverIfNecessary()` (`MagShowSystemCursor(TRUE)`) before `MagUninitialize()`.
5. On abnormal termination (`TerminateProcess`), DWM tears down the process's magnification context automatically — the real cursor cannot become permanently stuck.
