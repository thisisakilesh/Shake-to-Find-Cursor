#pragma once

#include "core/UserSettings.h"

#include <functional>

struct HWND__;
using HWND = HWND__*;

namespace shakecursor::ui {

/// Minimal native Win32 settings window for Phase 6.
///
/// Sections:
/// - General (Enabled, Launch at Windows startup)
/// - Detection (Sensitivity, Cooldown, Ignore while mouse button is held)
/// - Animation (Cursor Size, Appear/Hold/Disappear durations)
///
/// Closing hides the window instead of terminating the tray app.
class SettingsWindow {
public:
    using SettingsChangedCallback = std::function<void(const core::UserSettings&)>;

    SettingsWindow() = default;
    ~SettingsWindow();

    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;

    /// Displays the settings window (creates lazily if needed) populated with `current`.
    void show(const core::UserSettings& current, SettingsChangedCallback onChanged);

    /// Refreshes displayed controls if the window is currently open.
    void sync(const core::UserSettings& current) noexcept;

    /// Closes and destroys the settings window cleanly (idempotent).
    void destroy() noexcept;

    bool isOpen() const noexcept { return m_hwnd != nullptr; }

    /// Internal message dispatch invoked by the Win32 window procedure.
    long long handleMessage(HWND hwnd, unsigned int msg,
                            unsigned long long wParam, long long lParam) noexcept;

private:
    void createControls(HWND hwnd) noexcept;
    void applyToControls(const core::UserSettings& s) noexcept;
    core::UserSettings readFromControls() const noexcept;
    void updateLabels() noexcept;

    HWND m_hwnd = nullptr;
    bool m_classRegistered = false;
    core::UserSettings m_current{};
    SettingsChangedCallback m_onChanged;

    // Control handles
    HWND m_chkEnabled = nullptr;
    HWND m_chkStartup = nullptr;
    HWND m_trkSensitivity = nullptr;
    HWND m_lblSensitivity = nullptr;
    HWND m_trkCooldown = nullptr;
    HWND m_lblCooldown = nullptr;
    HWND m_chkButtonGuard = nullptr;
    HWND m_trkScale = nullptr;
    HWND m_lblScale = nullptr;
    HWND m_editAppear = nullptr;
    HWND m_editHold = nullptr;
    HWND m_editDisappear = nullptr;
    void* m_font = nullptr;
};

}  // namespace shakecursor::ui
