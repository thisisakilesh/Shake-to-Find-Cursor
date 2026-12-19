# Elevated Applications & UIPI

Under Windows User Interface Privilege Isolation (UIPI), a Medium-Integrity (`asInvoker`) process cannot draw topmost overlays above High-Integrity windows (e.g., Task Manager, elevated Command Prompt, elevated PowerShell).

- **Overlay:** Falls cleanly behind elevated windows without flashing, crashing, or stalling.
- **Raw Input:** Continues delivering relative movement events normally.
- **Cursor safety:** `MagShowSystemCursor` suppression continues to restore cleanly on timeout or exit; the real OS cursor cannot become permanently hidden.
- **No bypasses:** We do **not** request `requireAdministrator`, `uiAccess="true"`, inject DLLs, or hook elevated processes.
