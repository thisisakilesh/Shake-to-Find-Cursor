# Phase 5 — Cursor Visibility Investigation & Design

## Problem

In Phase 4, the GPU DirectComposition overlay drew an enlarged vector pointer while the real OS cursor remained visible underneath, creating a **double cursor**.

## Evaluated Win32 Mechanisms

| Mechanism | Global Desktop? | Works with Click-Through Overlay? | Crash-Safe (`TerminateProcess`)? | Mutates Cursor Scheme? | Decision |
|---|---|---|---|---|---|
| `ShowCursor(FALSE/TRUE)` | **No** (thread-local display counter) | No | Yes | No | **Rejected** |
| `SetCursor(nullptr)` | **No** (per-window/thread) | No (overlay is `WS_EX_TRANSPARENT` / `HTTRANSPARENT`) | Yes | No | **Rejected** |
| `WM_SETCURSOR` on overlay | No (requires hit-testing) | No (breaks click-through) | Yes | No | **Rejected** |
| `SetSystemCursor` (blank swap) | Yes | Yes | **No** (hard kill leaves cursor blank until restored!) | Yes (global cursor table) | **Rejected as default** |
| **`Magnification.dll` → `MagShowSystemCursor(FALSE/TRUE)`** | **Yes** (DWM composition layer) | **Yes** | **Yes** (DWM restores on process exit/termination) | **No** (zero registry or `SetSystemCursor` calls) | **CHOSEN** |

## Chosen Implementation

- **`ICursorVisibilityController`** (`include/platform/ICursorVisibilityController.h`): platform-independent ownership interface.
- **`CursorVisibilityGuard`** (`include/platform/CursorVisibilityGuard.h`): pure C++20 idempotent state machine (`Visible → SuppressionRequested → Suppressed → ReleaseRequested → Visible`). Prevents counter drift across repeated shakes and fails safe to `Visible` if the backend fails.
- **`MagnificationCursorVisibility`** (`include/platform/windows/MagnificationCursorVisibility.h`, `src/platform/windows/MagnificationCursorVisibility.cpp`): loads `Magnification.dll` securely from `System32` via `LOAD_LIBRARY_SEARCH_SYSTEM32` and invokes the official documented `MagInitialize` / `MagShowSystemCursor` / `MagUninitialize` APIs.

## Fallback

If `Magnification.dll` fails to load or `MagInitialize` / `MagShowSystemCursor` fails, `Application` logs a warning and continues cleanly in overlay-only mode (normal cursor + enlarged overlay).
