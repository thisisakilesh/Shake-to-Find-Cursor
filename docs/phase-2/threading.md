# Phase 2 — Threading Model

## Architecture

Phase 2 intentionally uses a **single-threaded event-driven model** for input capture and dispatch:

```text
OS Input Queue
   │
   ▼
Main Thread (GetMessageW loop)
   │
   ▼
Win32MessageWindow::staticWndProc
   │
   ▼
MouseTracker::handleRawInputMessage
   │
   ▼
MouseEventDispatcher::dispatch
   │
   ▼
IMouseInputObserver::onMouseMovement  (synchronous, must not block)
```

## Design Rules

1. **No polling, no busy loop, no unnecessary timers:** The thread sleeps inside the kernel via `GetMessageW` until Windows delivers `WM_INPUT`, `WM_CLOSE`, or `WM_QUIT`.
2. **No worker threads or queues in Phase 2:** Keeping input parsing and dispatch on the owning `HWND` thread eliminates mutex contention, cross-thread wakeups, and unnecessary latency.
3. **Thread-safe shutdown trigger:** `Application::requestShutdown()` uses `std::atomic<bool>` and `PostMessageW(m_hwnd, WM_CLOSE, 0, 0)`, which is safe to invoke from a console Ctrl handler or external thread (used by `raw_input_diag --duration`).
4. **Re-entrancy safety:** `MouseEventDispatcher` defers vector compaction when an observer removes itself or clears observers during `onMouseMovement`.
5. **Exception firewall:** `Win32MessageWindow::handleMessage`, `MouseTracker::handleRawInputMessage`, and `Logger::log` never propagate C++ exceptions across Win32 callback boundaries.
