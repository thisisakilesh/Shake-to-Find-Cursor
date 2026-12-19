#pragma once

#include "core/ApplicationConfig.h"
#include "input/MouseTracker.h"
#include "platform/ICursorVisibilityController.h"
#include "platform/windows/Win32MessageWindow.h"
#include "rendering/IOverlayRenderer.h"

#include <atomic>

namespace shakecursor::core {

/// Orchestrates the Phase 2 native Windows foundation:
/// hidden message-only window -> Raw Input registration -> MouseTracker ->
/// event-driven message loop -> clean shutdown.
class Application {
public:
    explicit Application(ApplicationConfig config = {});
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    /// Initializes the message window and registers Raw Input.
    /// Returns false if any initialization step fails.
    bool initialize();

    /// Runs the event-driven Win32 message loop until quit is requested.
    /// Returns the process exit code (0 on clean shutdown).
    int run();

    /// Requests graceful shutdown of the message loop (safe from signal handlers
    /// or another thread).
    void requestShutdown() noexcept;

    /// Attaches an optional overlay renderer driven on the message thread
    /// via a high-resolution waitable timer active ONLY when visible.
    void setOverlayRenderer(rendering::IOverlayRenderer* overlay) noexcept {
        m_overlay = overlay;
    }

    /// Attaches an optional cursor-visibility controller that suppresses the
    /// real OS cursor strictly while the GPU overlay is active.
    void setCursorVisibilityController(platform::ICursorVisibilityController* controller) noexcept {
        m_cursorVisibility = controller;
    }

    /// Notifies the message loop that the overlay became active and needs
    /// frame updates. Safe to call from a ShakeDetector callback on this thread.
    void notifyOverlayTriggered(std::uint64_t timestampNs) noexcept;

    /// Exposes the hidden message-only window handle for tray icon ownership.
    HWND messageWindowHandle() const noexcept { return m_window.handle(); }

    /// Installs an optional custom message handler invoked for non-WM_INPUT
    /// messages (e.g. tray icon callbacks, WM_COMMAND, TaskbarCreated).
    void setCustomMessageHandler(platform::windows::MessageHandler handler) {
        m_customMessageHandler = std::move(handler);
    }

    /// Exposes the mouse input interface so consumers/tests can subscribe.
    input::IMouseInput& mouseInput() noexcept { return m_mouseTracker; }

    /// Exposes diagnostic Raw Input counters.
    const input::MouseTrackerStats& trackerStats() const noexcept {
        return m_mouseTracker.stats();
    }

private:
    void scheduleFrameTimer(std::uint64_t delayNs) noexcept;
    void cancelFrameTimer() noexcept;
    void shutdown() noexcept;

    ApplicationConfig m_config;
    platform::windows::Win32MessageWindow m_window;
    input::MouseTracker m_mouseTracker;
    rendering::IOverlayRenderer* m_overlay = nullptr;
    platform::ICursorVisibilityController* m_cursorVisibility = nullptr;
    platform::windows::MessageHandler m_customMessageHandler;
    void* m_frameTimer = nullptr;
    std::atomic<bool> m_initialized{false};
    std::atomic<bool> m_shutdownRequested{false};
};

}  // namespace shakecursor::core
