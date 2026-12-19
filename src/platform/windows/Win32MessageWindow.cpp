#include "platform/windows/Win32MessageWindow.h"

#include "diagnostics/Logger.h"

#include <windows.h>

namespace shakecursor::platform::windows {
namespace {

LRESULT CALLBACK wndProcThunk(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
    Win32MessageWindow* self = nullptr;

    if (msg == WM_NCCREATE) {
        const auto* createStruct = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        if (createStruct != nullptr) {
            self = static_cast<Win32MessageWindow*>(createStruct->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
    } else {
        self = reinterpret_cast<Win32MessageWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self != nullptr) {
        return self->handleMessage(hwnd, msg, wParam, lParam);
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

Win32MessageWindow::Win32MessageWindow(const wchar_t* className)
    : m_className(className),
      m_instance(GetModuleHandleW(nullptr)) {}

Win32MessageWindow::~Win32MessageWindow() {
    destroy();
}

bool Win32MessageWindow::create(MessageHandler handler) {
    if (m_hwnd != nullptr) {
        return true;
    }
    if (m_className == nullptr || m_className[0] == L'\0') {
        diagnostics::Logger::error("Win32MessageWindow: invalid window class name");
        return false;
    }

    m_handler = std::move(handler);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &wndProcThunk;
    wc.hInstance = m_instance;
    wc.lpszClassName = m_className;

    if (!RegisterClassExW(&wc)) {
        const DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS) {
            diagnostics::Logger::logWin32Error("RegisterClassExW failed", err);
            m_handler = nullptr;
            return false;
        }
    } else {
        m_classRegistered = true;
    }

    m_hwnd = CreateWindowExW(
        0,
        m_className,
        L"",
        0,
        0, 0, 0, 0,
        HWND_MESSAGE,
        nullptr,
        m_instance,
        this);

    if (m_hwnd == nullptr) {
        const DWORD err = GetLastError();
        diagnostics::Logger::logWin32Error("CreateWindowExW(HWND_MESSAGE) failed", err);
        if (m_classRegistered) {
            UnregisterClassW(m_className, m_instance);
            m_classRegistered = false;
        }
        m_handler = nullptr;
        return false;
    }

    diagnostics::Logger::info("Hidden message-only window created successfully");
    return true;
}

void Win32MessageWindow::destroy() noexcept {
    if (m_hwnd != nullptr) {
        if (!DestroyWindow(m_hwnd)) {
            diagnostics::Logger::logWin32Error("DestroyWindow failed", GetLastError());
        }
        m_hwnd = nullptr;
    }

    if (m_classRegistered && m_className != nullptr) {
        if (!UnregisterClassW(m_className, m_instance)) {
            diagnostics::Logger::logWin32Error("UnregisterClassW failed", GetLastError());
        }
        m_classRegistered = false;
    }

    m_handler = nullptr;
}

void Win32MessageWindow::requestClose() noexcept {
    if (m_hwnd != nullptr) {
        PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
    }
}

LRESULT Win32MessageWindow::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
    try {
        if (m_handler) {
            LRESULT customResult = 0;
            if (m_handler(msg, wParam, lParam, customResult)) {
                return customResult;
            }
        }
    } catch (...) {
        diagnostics::Logger::error("Unhandled exception suppressed inside WndProc");
    }

    switch (msg) {
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            m_hwnd = nullptr;
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace shakecursor::platform::windows
