#pragma once

#include <cstdint>

namespace shakecursor::platform {

/// Explicit ownership states for temporary system cursor suppression.
enum class CursorVisibilityState : std::uint8_t {
    Visible = 0,
    SuppressionRequested = 1,
    Suppressed = 2,
    ReleaseRequested = 3,
};

constexpr const char* toString(CursorVisibilityState state) noexcept {
    switch (state) {
        case CursorVisibilityState::Visible:              return "Visible";
        case CursorVisibilityState::SuppressionRequested: return "SuppressionRequested";
        case CursorVisibilityState::Suppressed:           return "Suppressed";
        case CursorVisibilityState::ReleaseRequested:     return "ReleaseRequested";
    }
    return "Unknown";
}

/// Lightweight diagnostic counters for cursor visibility management.
struct CursorVisibilityStats {
    std::uint64_t acquireCalls = 0;
    std::uint64_t releaseCalls = 0;
    std::uint64_t suppressedCount = 0;
    std::uint64_t restoredCount = 0;
    std::uint64_t suppressFailures = 0;
    std::uint64_t restoreFailures = 0;
    std::uint64_t recoveryAttempts = 0;
};

/// Platform-independent interface for temporarily suppressing the real OS
/// cursor while the GPU overlay cursor is visible.
class ICursorVisibilityController {
public:
    virtual ~ICursorVisibilityController() = default;

    /// Initializes the underlying platform backend. Returns false if unavailable.
    virtual bool initialize() = 0;

    /// Requests temporary suppression of the real cursor (idempotent).
    /// Returns true if the cursor is now suppressed.
    virtual bool acquireSuppression() noexcept = 0;

    /// Releases suppression and restores the real cursor (idempotent).
    /// Returns true if the cursor is now visible.
    virtual bool releaseSuppression() noexcept = 0;

    /// Attempts to restore cursor visibility if the controller is in a
    /// suppressed or inconsistent state.
    virtual bool recoverIfNecessary() noexcept = 0;

    /// Releases backend resources cleanly (always attempts restoration first).
    virtual void shutdown() noexcept = 0;

    virtual bool isInitialized() const noexcept = 0;
    virtual bool isSuppressed() const noexcept = 0;
    virtual CursorVisibilityState state() const noexcept = 0;
    virtual CursorVisibilityStats stats() const noexcept = 0;
};

/// Low-level OS backend seam enabling deterministic unit testing of the
/// ownership state machine without calling Win32 APIs.
class ICursorVisibilityBackend {
public:
    virtual ~ICursorVisibilityBackend() = default;
    virtual bool setSystemCursorVisible(bool visible) noexcept = 0;
};

}  // namespace shakecursor::platform
