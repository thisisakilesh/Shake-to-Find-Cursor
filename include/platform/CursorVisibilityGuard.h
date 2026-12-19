#pragma once

#include "platform/ICursorVisibilityController.h"

namespace shakecursor::platform {

/// Pure C++20 ownership & state-machine wrapper around any
/// ICursorVisibilityBackend.
///
/// Guarantees:
/// - Idempotent acquireSuppression() / releaseSuppression()
/// - No cursor-state counter drift across repeated shakes
/// - Safe fallback to Visible on backend hide failure
/// - Explicit retry path via recoverIfNecessary() on restore failure
class CursorVisibilityGuard {
public:
    explicit CursorVisibilityGuard(ICursorVisibilityBackend& backend) noexcept
        : m_backend(backend) {}

    bool acquireSuppression() noexcept {
        ++m_stats.acquireCalls;
        if (m_state == CursorVisibilityState::Suppressed) {
            return true;
        }

        m_state = CursorVisibilityState::SuppressionRequested;
        if (m_backend.setSystemCursorVisible(false)) {
            m_state = CursorVisibilityState::Suppressed;
            ++m_stats.suppressedCount;
            return true;
        }

        // Fail safe: never claim suppressed when backend rejected the call.
        m_state = CursorVisibilityState::Visible;
        ++m_stats.suppressFailures;
        return false;
    }

    bool releaseSuppression() noexcept {
        ++m_stats.releaseCalls;
        if (m_state == CursorVisibilityState::Visible) {
            return true;
        }

        m_state = CursorVisibilityState::ReleaseRequested;
        if (m_backend.setSystemCursorVisible(true)) {
            m_state = CursorVisibilityState::Visible;
            ++m_stats.restoredCount;
            return true;
        }

        // Keep suppressed state so recoverIfNecessary() knows restoration is pending.
        m_state = CursorVisibilityState::Suppressed;
        ++m_stats.restoreFailures;
        return false;
    }

    bool recoverIfNecessary() noexcept {
        if (m_state == CursorVisibilityState::Visible) {
            return true;
        }
        ++m_stats.recoveryAttempts;
        return releaseSuppression();
    }

    void reset() noexcept {
        m_state = CursorVisibilityState::Visible;
    }

    bool isSuppressed() const noexcept {
        return m_state == CursorVisibilityState::Suppressed;
    }

    CursorVisibilityState state() const noexcept { return m_state; }
    const CursorVisibilityStats& stats() const noexcept { return m_stats; }

private:
    ICursorVisibilityBackend& m_backend;
    CursorVisibilityState m_state = CursorVisibilityState::Visible;
    CursorVisibilityStats m_stats{};
};

/// RAII scope helper that acquires suppression on construction and guarantees
/// releaseSuppression() on scope exit.
class ScopedCursorSuppression {
public:
    explicit ScopedCursorSuppression(ICursorVisibilityController& controller) noexcept
        : m_controller(controller),
          m_acquired(controller.acquireSuppression()) {}

    ~ScopedCursorSuppression() {
        if (m_acquired) {
            m_controller.releaseSuppression();
        }
    }

    ScopedCursorSuppression(const ScopedCursorSuppression&) = delete;
    ScopedCursorSuppression& operator=(const ScopedCursorSuppression&) = delete;

    bool isAcquired() const noexcept { return m_acquired; }

private:
    ICursorVisibilityController& m_controller;
    bool m_acquired = false;
};

}  // namespace shakecursor::platform
