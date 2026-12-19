#include "core/Application.h"

#include "diagnostics/Logger.h"
#include "platform/windows/MonotonicClock.h"

#include <windows.h>

#include <algorithm>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace shakecursor::core {

Application::Application(ApplicationConfig config)
    : m_config(config),
      m_window(config.messageWindowClassName) {}

Application::~Application() {
    shutdown();
}

bool Application::initialize() {
    if (m_initialized.load(std::memory_order_relaxed)) {
        return true;
    }

    diagnostics::Logger::setMinimumLevel(m_config.logLevel);
    diagnostics::Logger::setConsoleOutputEnabled(m_config.enableConsoleLogging);

    // Ensure Per-Monitor V2 DPI awareness even if launched without manifest.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    auto messageHandler = [this](UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult) -> bool {
        if (msg == WM_INPUT) {
            m_mouseTracker.handleRawInputMessage(lParam);
            // Return false so DefWindowProcW always runs to clean up WM_INPUT.
            return false;
        }
        if (m_customMessageHandler) {
            return m_customMessageHandler(msg, wParam, lParam, outResult);
        }
        return false;
    };

    if (!m_window.create(messageHandler)) {
        diagnostics::Logger::error("Application initialization failed: message window creation");
        return false;
    }

    if (!m_mouseTracker.start(m_window.handle())) {
        diagnostics::Logger::error("Application initialization failed: Raw Input registration");
        m_window.destroy();
        return false;
    }

    // High-resolution waitable timer used ONLY while overlay animation is active.
    HANDLE timer = CreateWaitableTimerExW(
        nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (timer == nullptr) {
        timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    }
    m_frameTimer = timer;

    m_initialized.store(true, std::memory_order_relaxed);
    diagnostics::Logger::info("Application initialized (event-driven Raw Input active)");
    return true;
}

void Application::scheduleFrameTimer(std::uint64_t delayNs) noexcept {
    if (m_frameTimer == nullptr) {
        return;
    }
    LARGE_INTEGER due{};
    const LONGLONG rel100ns = -static_cast<LONGLONG>(std::max<std::uint64_t>(delayNs / 100ULL, 1ULL));
    due.QuadPart = rel100ns;
    SetWaitableTimer(static_cast<HANDLE>(m_frameTimer), &due, 0, nullptr, nullptr, FALSE);
}

void Application::cancelFrameTimer() noexcept {
    if (m_frameTimer != nullptr) {
        CancelWaitableTimer(static_cast<HANDLE>(m_frameTimer));
    }
}

void Application::notifyOverlayTriggered(std::uint64_t timestampNs) noexcept {
    if (m_overlay == nullptr || !m_overlay->isInitialized()) {
        return;
    }
    // Suppress the real OS cursor FIRST so there is no visible double-cursor frame.
    // If suppression fails, fail safe and still display the overlay.
    if (m_cursorVisibility != nullptr && m_cursorVisibility->isInitialized()) {
        m_cursorVisibility->acquireSuppression();
    }
    m_overlay->showOrRefresh(timestampNs);
    scheduleFrameTimer(m_overlay->recommendedFrameIntervalNs());
}

int Application::run() {
    if (!m_initialized.load(std::memory_order_relaxed)) {
        diagnostics::Logger::error("Application::run called before initialize()");
        return 1;
    }

    HANDLE timerHandle = static_cast<HANDLE>(m_frameTimer);
    bool running = true;

    while (running) {
        DWORD waitResult = WAIT_OBJECT_0;
        if (timerHandle != nullptr) {
            waitResult = MsgWaitForMultipleObjectsEx(
                1, &timerHandle, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        } else {
            MSG msg{};
            const BOOL ret = GetMessageW(&msg, nullptr, 0, 0);
            if (ret == 0) {
                shutdown();
                return static_cast<int>(msg.wParam);
            }
            if (ret == -1) {
                diagnostics::Logger::logWin32Error("GetMessageW failed", GetLastError());
                shutdown();
                return 1;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }

        if (waitResult == WAIT_OBJECT_0) {
            // Animation frame timer fired (never fires while overlay is Hidden).
            if (m_overlay != nullptr && m_overlay->isVisible()) {
                const std::uint64_t nowNs = platform::windows::MonotonicClock::nowNanoseconds();
                if (m_overlay->update(nowNs)) {
                    scheduleFrameTimer(m_overlay->recommendedFrameIntervalNs());
                } else {
                    // Overlay is now hidden; restore the real OS cursor cleanly.
                    if (m_cursorVisibility != nullptr) {
                        m_cursorVisibility->releaseSuppression();
                    }
                    cancelFrameTimer();
                }
            } else {
                if (m_cursorVisibility != nullptr && m_cursorVisibility->isSuppressed()) {
                    m_cursorVisibility->releaseSuppression();
                }
                cancelFrameTimer();
            }
            continue;
        }

        if (waitResult != WAIT_OBJECT_0 + 1) {
            diagnostics::Logger::logWin32Error("MsgWaitForMultipleObjectsEx failed", GetLastError());
            shutdown();
            return 1;
        }

        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    shutdown();
    return 0;
}

void Application::requestShutdown() noexcept {
    if (!m_shutdownRequested.exchange(true, std::memory_order_relaxed)) {
        m_window.requestClose();
    }
}

void Application::shutdown() noexcept {
    cancelFrameTimer();
    if (m_overlay != nullptr) {
        m_overlay->hide();
    }
    if (m_cursorVisibility != nullptr) {
        m_cursorVisibility->recoverIfNecessary();
    }
    m_mouseTracker.shutdown();
    m_window.destroy();
    if (m_frameTimer != nullptr) {
        CloseHandle(static_cast<HANDLE>(m_frameTimer));
        m_frameTimer = nullptr;
    }
    m_initialized.store(false, std::memory_order_relaxed);
}

}  // namespace shakecursor::core
