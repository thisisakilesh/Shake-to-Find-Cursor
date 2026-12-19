#pragma once

#include <cstdint>
#include <functional>

struct HWND__;
using HWND = HWND__*;
struct HINSTANCE__;
using HINSTANCE = HINSTANCE__*;
using UINT = unsigned int;
using WPARAM = std::uintptr_t;
using LPARAM = std::intptr_t;
using LRESULT = std::intptr_t;

namespace shakecursor::platform::windows {

/// Callback invoked for forwarded window messages (e.g. WM_INPUT).
/// Must never throw exceptions across the Win32 callback boundary.
using MessageHandler = std::function<bool(UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult)>;

/// RAII wrapper for a hidden message-only Win32 window (HWND_MESSAGE).
///
/// Registers a unique window class, creates the window without UI or taskbar
/// presence, routes messages to a registered handler, and cleanly destroys the
/// window and unregisters the class on destruction.
class Win32MessageWindow {
public:
    explicit Win32MessageWindow(const wchar_t* className);
    ~Win32MessageWindow();

    Win32MessageWindow(const Win32MessageWindow&) = delete;
    Win32MessageWindow& operator=(const Win32MessageWindow&) = delete;
    Win32MessageWindow(Win32MessageWindow&&) = delete;
    Win32MessageWindow& operator=(Win32MessageWindow&&) = delete;

    /// Registers the window class and creates the hidden message-only window.
    bool create(MessageHandler handler);

    /// Destroys the window and unregisters the class (idempotent).
    void destroy() noexcept;

    /// Posts WM_QUIT indirectly by requesting window closure (safe from any thread).
    void requestClose() noexcept;

    HWND handle() const noexcept { return m_hwnd; }
    bool isValid() const noexcept { return m_hwnd != nullptr; }

    /// Internal message dispatch invoked by the Win32 window procedure.
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) noexcept;

private:
    const wchar_t* m_className = nullptr;
    HINSTANCE m_instance = nullptr;
    HWND m_hwnd = nullptr;
    bool m_classRegistered = false;
    MessageHandler m_handler;
};

}  // namespace shakecursor::platform::windows
