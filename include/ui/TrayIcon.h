#pragma once

#include <cstdint>
#include <functional>

struct HWND__;
using HWND = HWND__*;
using UINT = unsigned int;
using WPARAM = std::uintptr_t;
using LPARAM = std::intptr_t;
using LRESULT = std::intptr_t;

namespace shakecursor::ui {

/// Callbacks fired by the native Windows notification-area tray icon.
struct TrayCallbacks {
    std::function<void()> onToggleEnabled;
    std::function<void()> onOpenSettings;
    std::function<void()> onToggleStartup;
    std::function<void()> onAbout;
    std::function<void()> onExit;
};

/// Native Win32 system tray icon (Shell_NotifyIconW) with:
/// - Programmatically generated original icon (zero copied assets)
/// - Explorer restart recovery via TaskbarCreated
/// - Focus-safe context menu synchronized with actual app state
class TrayIcon {
public:
    static constexpr UINT kTrayCallbackMessage = 0x8000u + 101u;  // WM_APP + 101

    TrayIcon();
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    /// Initializes the tray icon bound to `ownerWindow`.
    bool initialize(HWND ownerWindow, TrayCallbacks callbacks, bool enabled, bool startupEnabled);

    /// Updates displayed tooltip and menu check states from real app state.
    void syncState(bool enabled, bool startupEnabled) noexcept;

    /// Handles WM_APP tray messages, WM_COMMAND, and TaskbarCreated.
    /// Returns true if handled.
    bool handleWindowMessage(UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult) noexcept;

    /// Removes the tray icon cleanly (idempotent).
    void shutdown() noexcept;

    bool isInitialized() const noexcept { return m_initialized; }

private:
    bool addOrModifyIcon(bool add) noexcept;
    void showContextMenu() noexcept;
    void createOriginalIcon() noexcept;
    void destroyIcon() noexcept;

    HWND m_hwnd = nullptr;
    void* m_icon = nullptr;
    UINT m_taskbarCreatedMsg = 0;
    bool m_initialized = false;
    bool m_enabled = true;
    bool m_startupEnabled = false;
    TrayCallbacks m_callbacks;
};

}  // namespace shakecursor::ui
