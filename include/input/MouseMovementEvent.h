#pragma once

#include <cstdint>

namespace shakecursor::input {

/// Platform-independent bitmask representing mouse button states.
enum class MouseButton : std::uint8_t {
    None   = 0,
    Left   = 1u << 0,
    Right  = 1u << 1,
    Middle = 1u << 2,
    X1     = 1u << 3,
    X2     = 1u << 4,
};

constexpr MouseButton operator|(MouseButton lhs, MouseButton rhs) noexcept {
    return static_cast<MouseButton>(
        static_cast<std::uint8_t>(lhs) | static_cast<std::uint8_t>(rhs));
}

constexpr MouseButton operator&(MouseButton lhs, MouseButton rhs) noexcept {
    return static_cast<MouseButton>(
        static_cast<std::uint8_t>(lhs) & static_cast<std::uint8_t>(rhs));
}

constexpr MouseButton operator~(MouseButton value) noexcept {
    return static_cast<MouseButton>(~static_cast<std::uint8_t>(value));
}

constexpr MouseButton& operator|=(MouseButton& lhs, MouseButton rhs) noexcept {
    lhs = lhs | rhs;
    return lhs;
}

constexpr MouseButton& operator&=(MouseButton& lhs, MouseButton rhs) noexcept {
    lhs = lhs & rhs;
    return lhs;
}

constexpr bool hasButton(MouseButton mask, MouseButton button) noexcept {
    return static_cast<std::uint8_t>(mask & button) != 0;
}

/// Platform-independent normalized mouse movement event.
///
/// The rest of the application consumes this type without ever depending on
/// Win32 RAWINPUT structures.
struct MouseMovementEvent {
    /// Horizontal movement: device-count delta when `absolute == false`, or
    /// reported absolute X coordinate when `absolute == true`.
    std::int32_t deltaX = 0;

    /// Vertical movement: device-count delta when `absolute == false`, or
    /// reported absolute Y coordinate when `absolute == true`.
    std::int32_t deltaY = 0;

    /// Monotonic timestamp in nanoseconds (never wall-clock time).
    std::uint64_t timestampNs = 0;

    /// True if coordinates represent absolute pointing positions (e.g. RDP,
    /// drawing tablets, or virtual input devices) rather than relative deltas.
    bool absolute = false;

    /// True when `absolute == true` and coordinates map to the entire virtual
    /// desktop rather than only the primary monitor.
    bool virtualDesktop = false;

    /// Current aggregate mouse button state mask at the time of this event.
    MouseButton buttonState = MouseButton::None;

    /// Returns true if both horizontal and vertical values are zero.
    constexpr bool isZeroMovement() const noexcept {
        return deltaX == 0 && deltaY == 0;
    }

    /// Returns true if any tracked mouse button is currently pressed.
    constexpr bool isAnyButtonDown() const noexcept {
        return buttonState != MouseButton::None;
    }
};

}  // namespace shakecursor::input
