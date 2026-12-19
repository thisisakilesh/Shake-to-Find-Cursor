# Safe Shutdown Order

`src/core/main.cpp` and `Application::shutdown()` preserve the exact Phase 5/6 safety order:

1. Hide / destroy settings window.
2. Cancel high-resolution animation frame timer.
3. Detach `ShakeDetector` from `MouseTracker`.
4. Hide GPU overlay window.
5. Restore real OS cursor (`recoverIfNecessary()` → `MagShowSystemCursor(TRUE)`).
6. Uninitialize `MagnificationCursorVisibility`.
7. Unregister Raw Input (`RIDEV_REMOVE`).
8. Remove notification-area tray icon (`NIM_DELETE`).
9. Destroy overlay & message windows, release D3D11/D2D/DComp COM objects.
10. Release session-local single-instance mutex.

Normal shutdown never leaves the real OS cursor suppressed or a ghost tray icon behind.
