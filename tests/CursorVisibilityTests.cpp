#include "platform/CursorVisibilityGuard.h"

#include <gtest/gtest.h>

using shakecursor::platform::CursorVisibilityGuard;
using shakecursor::platform::CursorVisibilityState;
using shakecursor::platform::CursorVisibilityStats;
using shakecursor::platform::ICursorVisibilityBackend;
using shakecursor::platform::ICursorVisibilityController;
using shakecursor::platform::ScopedCursorSuppression;

namespace {

class FakeVisibilityBackend final : public ICursorVisibilityBackend {
public:
    bool setSystemCursorVisible(bool visible) noexcept override {
        if (visible) {
            if (failShow) {
                return false;
            }
            ++showCalls;
            cursorVisible = true;
            return true;
        }
        if (failHide) {
            return false;
        }
        ++hideCalls;
        cursorVisible = false;
        return true;
    }

    bool cursorVisible = true;
    bool failHide = false;
    bool failShow = false;
    int hideCalls = 0;
    int showCalls = 0;
};

class FakeController final : public ICursorVisibilityController {
public:
    bool initialize() override { return true; }
    bool acquireSuppression() noexcept override { return guard.acquireSuppression(); }
    bool releaseSuppression() noexcept override { return guard.releaseSuppression(); }
    bool recoverIfNecessary() noexcept override { return guard.recoverIfNecessary(); }
    void shutdown() noexcept override { guard.recoverIfNecessary(); }
    bool isInitialized() const noexcept override { return true; }
    bool isSuppressed() const noexcept override { return guard.isSuppressed(); }
    CursorVisibilityState state() const noexcept override { return guard.state(); }
    CursorVisibilityStats stats() const noexcept override { return guard.stats(); }

    FakeVisibilityBackend backend;
    CursorVisibilityGuard guard{backend};
};

}  // namespace

TEST(CursorVisibilityTest, InitialStateIsVisible) {
    FakeVisibilityBackend backend;
    CursorVisibilityGuard guard(backend);

    EXPECT_EQ(guard.state(), CursorVisibilityState::Visible);
    EXPECT_FALSE(guard.isSuppressed());
    EXPECT_EQ(backend.hideCalls, 0);
    EXPECT_EQ(backend.showCalls, 0);
}

TEST(CursorVisibilityTest, AcquireAndReleaseTransitionCleanly) {
    FakeVisibilityBackend backend;
    CursorVisibilityGuard guard(backend);

    EXPECT_TRUE(guard.acquireSuppression());
    EXPECT_TRUE(guard.isSuppressed());
    EXPECT_EQ(guard.state(), CursorVisibilityState::Suppressed);
    EXPECT_FALSE(backend.cursorVisible);
    EXPECT_EQ(backend.hideCalls, 1);

    EXPECT_TRUE(guard.releaseSuppression());
    EXPECT_FALSE(guard.isSuppressed());
    EXPECT_EQ(guard.state(), CursorVisibilityState::Visible);
    EXPECT_TRUE(backend.cursorVisible);
    EXPECT_EQ(backend.showCalls, 1);
}

TEST(CursorVisibilityTest, DoubleAcquireAndDoubleReleaseAreIdempotent) {
    FakeVisibilityBackend backend;
    CursorVisibilityGuard guard(backend);

    EXPECT_TRUE(guard.acquireSuppression());
    EXPECT_TRUE(guard.acquireSuppression());
    EXPECT_EQ(backend.hideCalls, 1);

    EXPECT_TRUE(guard.releaseSuppression());
    EXPECT_TRUE(guard.releaseSuppression());
    EXPECT_EQ(backend.showCalls, 1);
}

TEST(CursorVisibilityTest, RepeatedCyclesHaveNoStateDrift) {
    FakeVisibilityBackend backend;
    CursorVisibilityGuard guard(backend);

    for (int i = 0; i < 25; ++i) {
        ASSERT_TRUE(guard.acquireSuppression());
        ASSERT_TRUE(guard.isSuppressed());
        ASSERT_FALSE(backend.cursorVisible);

        ASSERT_TRUE(guard.releaseSuppression());
        ASSERT_FALSE(guard.isSuppressed());
        ASSERT_TRUE(backend.cursorVisible);
    }

    EXPECT_EQ(backend.hideCalls, 25);
    EXPECT_EQ(backend.showCalls, 25);
    EXPECT_EQ(guard.stats().suppressFailures, 0u);
    EXPECT_EQ(guard.stats().restoreFailures, 0u);
}

TEST(CursorVisibilityTest, HideFailureFallsBackSafelyToVisible) {
    FakeVisibilityBackend backend;
    backend.failHide = true;
    CursorVisibilityGuard guard(backend);

    EXPECT_FALSE(guard.acquireSuppression());
    EXPECT_FALSE(guard.isSuppressed());
    EXPECT_EQ(guard.state(), CursorVisibilityState::Visible);
    EXPECT_TRUE(backend.cursorVisible);
    EXPECT_EQ(guard.stats().suppressFailures, 1u);
}

TEST(CursorVisibilityTest, RestoreFailureRetainsSuppressedStateUntilRecoverySucceeds) {
    FakeVisibilityBackend backend;
    CursorVisibilityGuard guard(backend);

    ASSERT_TRUE(guard.acquireSuppression());
    backend.failShow = true;
    EXPECT_FALSE(guard.releaseSuppression());
    EXPECT_TRUE(guard.isSuppressed());
    EXPECT_EQ(guard.stats().restoreFailures, 1u);

    // Recovery retries cleanly once backend succeeds again.
    backend.failShow = false;
    EXPECT_TRUE(guard.recoverIfNecessary());
    EXPECT_FALSE(guard.isSuppressed());
    EXPECT_TRUE(backend.cursorVisible);
    EXPECT_EQ(guard.stats().recoveryAttempts, 1u);
}

TEST(CursorVisibilityTest, ScopedSuppressionRestoresOnExit) {
    FakeController controller;
    {
        ScopedCursorSuppression scope(controller);
        EXPECT_TRUE(scope.isAcquired());
        EXPECT_TRUE(controller.isSuppressed());
        EXPECT_FALSE(controller.backend.cursorVisible);
    }
    EXPECT_FALSE(controller.isSuppressed());
    EXPECT_TRUE(controller.backend.cursorVisible);
}
