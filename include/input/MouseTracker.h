#pragma once

#include "input/IMouseInput.h"

#include <cstdint>
#include <vector>

// Forward-declare Win32 opaque handles so consumers do not inherit <windows.h>
// or RAWINPUT types from this header.
struct HWND__;
using HWND = HWND__*;
using LPARAM = std::intptr_t;

namespace shakecursor::input {

/// Cumulative diagnostic counters for Raw Input verification.
struct MouseTrackerStats {
    std::uint64_t wmInputMessages = 0;
    std::uint64_t parsedMouseEvents = 0;
    std::uint64_t absoluteEvents = 0;
    std::uint64_t virtualDesktopEvents = 0;
    std::uint64_t zeroDeltaEvents = 0;
    std::uint64_t parseErrors = 0;
    std::uint64_t nonMousePackets = 0;
};

/// Platform-specific Raw Input mouse adapter for Windows.
///
/// Registers HID generic mouse input with RIDEV_INPUTSINK, parses WM_INPUT
/// payloads via GetRawInputData, converts them to MouseMovementEvent, and
/// dispatches synchronously to registered observers.
///
/// Threading: Single-threaded affinity. All methods must be called on the
/// thread owning the target HWND.
class MouseTracker final : public IMouseInput {
public:
    MouseTracker() = default;
    ~MouseTracker() override;

    MouseTracker(const MouseTracker&) = delete;
    MouseTracker& operator=(const MouseTracker&) = delete;
    MouseTracker(MouseTracker&&) = delete;
    MouseTracker& operator=(MouseTracker&&) = delete;

    /// Registers mouse Raw Input (RIDEV_INPUTSINK) routed to `targetWindow`.
    /// Returns false and logs a Win32 error if registration fails.
    bool start(HWND targetWindow);

    /// Handles a WM_INPUT message's LPARAM, parsing it with GetRawInputData.
    /// Safe to call with any LPARAM; never throws across WndProc boundaries.
    /// Returns true if a valid mouse packet was parsed.
    bool handleRawInputMessage(LPARAM lParam) noexcept;

    // IMouseInput
    bool addObserver(IMouseInputObserver* observer) override;
    bool removeObserver(IMouseInputObserver* observer) override;
    void clearObservers() noexcept override;
    bool isRunning() const noexcept override { return m_registered; }
    void shutdown() noexcept override;

    /// Returns cumulative diagnostic counters.
    const MouseTrackerStats& stats() const noexcept { return m_stats; }

    /// Returns the currently tracked mouse button mask.
    MouseButton currentButtonState() const noexcept { return m_buttonState; }

private:
    bool m_registered = false;
    MouseButton m_buttonState = MouseButton::None;
    MouseEventDispatcher m_dispatcher;
    MouseTrackerStats m_stats;
    std::vector<std::uint8_t> m_rawBuffer;
};

}  // namespace shakecursor::input
