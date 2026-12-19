#include "input/MouseTracker.h"

#include "diagnostics/Logger.h"
#include "platform/windows/MonotonicClock.h"

#include <windows.h>

namespace shakecursor::input {
namespace {

// HID Generic Desktop Controls -> Mouse
constexpr USHORT kHidUsagePageGeneric = 0x01;
constexpr USHORT kHidUsageGenericMouse = 0x02;

void updateButtonState(MouseButton& state, USHORT buttonFlags) noexcept {
    if (buttonFlags & RI_MOUSE_LEFT_BUTTON_DOWN)   { state |= MouseButton::Left; }
    if (buttonFlags & RI_MOUSE_LEFT_BUTTON_UP)     { state &= ~MouseButton::Left; }
    if (buttonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN)  { state |= MouseButton::Right; }
    if (buttonFlags & RI_MOUSE_RIGHT_BUTTON_UP)    { state &= ~MouseButton::Right; }
    if (buttonFlags & RI_MOUSE_MIDDLE_BUTTON_DOWN) { state |= MouseButton::Middle; }
    if (buttonFlags & RI_MOUSE_MIDDLE_BUTTON_UP)   { state &= ~MouseButton::Middle; }
    if (buttonFlags & RI_MOUSE_BUTTON_4_DOWN)      { state |= MouseButton::X1; }
    if (buttonFlags & RI_MOUSE_BUTTON_4_UP)        { state &= ~MouseButton::X1; }
    if (buttonFlags & RI_MOUSE_BUTTON_5_DOWN)      { state |= MouseButton::X2; }
    if (buttonFlags & RI_MOUSE_BUTTON_5_UP)        { state &= ~MouseButton::X2; }
}

}  // namespace

MouseTracker::~MouseTracker() {
    shutdown();
}

bool MouseTracker::start(HWND targetWindow) {
    if (m_registered) {
        return true;
    }
    if (targetWindow == nullptr) {
        diagnostics::Logger::error("MouseTracker::start called with null target HWND");
        return false;
    }

    // Pre-allocate buffer for standard RAWINPUT structs to avoid per-packet
    // heap allocations during high-frequency (1000-8000 Hz) mouse input.
    m_rawBuffer.resize(sizeof(RAWINPUT));

    RAWINPUTDEVICE device{};
    device.usUsagePage = kHidUsagePageGeneric;
    device.usUsage = kHidUsageGenericMouse;
    device.dwFlags = RIDEV_INPUTSINK;
    device.hwndTarget = targetWindow;

    if (!RegisterRawInputDevices(&device, 1, sizeof(device))) {
        diagnostics::Logger::logWin32Error("RegisterRawInputDevices (mouse) failed", GetLastError());
        return false;
    }

    m_registered = true;
    m_buttonState = MouseButton::None;
    diagnostics::Logger::info("Raw Input mouse device registered with RIDEV_INPUTSINK");
    return true;
}

bool MouseTracker::handleRawInputMessage(LPARAM lParam) noexcept {
    if (!m_registered) {
        return false;
    }

    ++m_stats.wmInputMessages;

    const auto hRawInput = reinterpret_cast<HRAWINPUT>(lParam);
    if (hRawInput == nullptr) {
        ++m_stats.parseErrors;
        return false;
    }

    try {
        UINT dataSize = 0;
        const UINT sizeResult = GetRawInputData(
            hRawInput, RID_INPUT, nullptr, &dataSize, sizeof(RAWINPUTHEADER));
        if (sizeResult == static_cast<UINT>(-1) || dataSize == 0) {
            ++m_stats.parseErrors;
            diagnostics::Logger::logWin32Error("GetRawInputData (query size) failed", GetLastError());
            return false;
        }

        if (m_rawBuffer.size() < dataSize) {
            m_rawBuffer.resize(dataSize);
        }

        UINT readSize = dataSize;
        const UINT bytesRead = GetRawInputData(
            hRawInput, RID_INPUT, m_rawBuffer.data(), &readSize, sizeof(RAWINPUTHEADER));
        if (bytesRead == static_cast<UINT>(-1) || bytesRead < sizeof(RAWINPUTHEADER)) {
            ++m_stats.parseErrors;
            diagnostics::Logger::logWin32Error("GetRawInputData (read payload) failed", GetLastError());
            return false;
        }

        const auto* raw = reinterpret_cast<const RAWINPUT*>(m_rawBuffer.data());
        if (raw->header.dwType != RIM_TYPEMOUSE) {
            ++m_stats.nonMousePackets;
            return false;
        }

        const RAWMOUSE& mouse = raw->data.mouse;
        const MouseButton previousButtons = m_buttonState;
        updateButtonState(m_buttonState, mouse.usButtonFlags);

        const bool isAbsolute = (mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0;
        const bool isVirtualDesktop = isAbsolute && ((mouse.usFlags & MOUSE_VIRTUAL_DESKTOP) != 0);

        MouseMovementEvent event{};
        event.deltaX = static_cast<std::int32_t>(mouse.lLastX);
        event.deltaY = static_cast<std::int32_t>(mouse.lLastY);
        event.timestampNs = platform::windows::MonotonicClock::nowNanoseconds();
        event.absolute = isAbsolute;
        event.virtualDesktop = isVirtualDesktop;
        event.buttonState = m_buttonState;

        ++m_stats.parsedMouseEvents;
        if (isAbsolute) {
            ++m_stats.absoluteEvents;
        }
        if (isVirtualDesktop) {
            ++m_stats.virtualDesktopEvents;
        }
        if (event.isZeroMovement()) {
            ++m_stats.zeroDeltaEvents;
        }

        // Dispatch movement events and button-state transitions.
        if (!event.isZeroMovement() || m_buttonState != previousButtons) {
            m_dispatcher.dispatch(event);
        }

        return true;
    } catch (...) {
        ++m_stats.parseErrors;
        diagnostics::Logger::error("Exception caught while parsing WM_INPUT");
        return false;
    }
}

bool MouseTracker::addObserver(IMouseInputObserver* observer) {
    return m_dispatcher.addObserver(observer);
}

bool MouseTracker::removeObserver(IMouseInputObserver* observer) {
    return m_dispatcher.removeObserver(observer);
}

void MouseTracker::clearObservers() noexcept {
    m_dispatcher.clear();
}

void MouseTracker::shutdown() noexcept {
    if (m_registered) {
        RAWINPUTDEVICE device{};
        device.usUsagePage = kHidUsagePageGeneric;
        device.usUsage = kHidUsageGenericMouse;
        device.dwFlags = RIDEV_REMOVE;
        device.hwndTarget = nullptr;

        if (!RegisterRawInputDevices(&device, 1, sizeof(device))) {
            diagnostics::Logger::logWin32Error("RegisterRawInputDevices (RIDEV_REMOVE) failed", GetLastError());
        } else {
            diagnostics::Logger::info("Raw Input mouse device unregistered");
        }
        m_registered = false;
    }

    m_buttonState = MouseButton::None;
    m_dispatcher.clear();
}

}  // namespace shakecursor::input
