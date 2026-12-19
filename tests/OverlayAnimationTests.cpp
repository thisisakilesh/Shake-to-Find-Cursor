#include "rendering/OverlayAnimation.h"

#include <gtest/gtest.h>

using shakecursor::rendering::computeHotspotAnchoredOrigin;
using shakecursor::rendering::OverlayAnimation;
using shakecursor::rendering::OverlayAnimationState;
using shakecursor::rendering::OverlayConfig;
using shakecursor::rendering::Point2D;

namespace {
constexpr std::uint64_t kMs = 1'000'000ULL;
}

TEST(OverlayAnimationTest, FullLifecycleTransitionsCleanly) {
    OverlayConfig cfg;
    cfg.normalScale = 1.0;
    cfg.enlargedScale = 3.2;
    cfg.appearDurationMs = 150.0;
    cfg.holdTimeoutMs = 900.0;
    cfg.disappearDurationMs = 200.0;

    OverlayAnimation anim(cfg);
    EXPECT_EQ(anim.state(), OverlayAnimationState::Hidden);
    EXPECT_FALSE(anim.isVisible());
    EXPECT_DOUBLE_EQ(anim.currentScale(), 1.0);
    EXPECT_DOUBLE_EQ(anim.currentOpacity(), 0.0);

    // Hidden -> Appearing
    const auto s0 = anim.trigger(1000 * kMs);
    EXPECT_EQ(s0.state, OverlayAnimationState::Appearing);
    EXPECT_TRUE(s0.visible);
    EXPECT_TRUE(s0.needsMoreFrames);

    // Mid-appear interpolation
    const auto sMid = anim.tick((1000 + 75) * kMs);
    EXPECT_EQ(sMid.state, OverlayAnimationState::Appearing);
    EXPECT_GT(sMid.scale, 1.0);
    EXPECT_LT(sMid.scale, 3.2);
    EXPECT_GT(sMid.opacity, 0.0);
    EXPECT_LT(sMid.opacity, 1.0);

    // Appearing -> Visible
    const auto sVis = anim.tick((1000 + 160) * kMs);
    EXPECT_EQ(sVis.state, OverlayAnimationState::Visible);
    EXPECT_DOUBLE_EQ(sVis.scale, 3.2);
    EXPECT_DOUBLE_EQ(sVis.opacity, 1.0);

    // Still Visible inside hold timeout
    const auto sHold = anim.tick((1000 + 800) * kMs);
    EXPECT_EQ(sHold.state, OverlayAnimationState::Visible);

    // Visible -> Disappearing after hold expires
    const auto sDis = anim.tick((1000 + 910) * kMs);
    EXPECT_EQ(sDis.state, OverlayAnimationState::Disappearing);

    // Mid-disappear
    const auto sDisMid = anim.tick((1000 + 1010) * kMs);
    EXPECT_EQ(sDisMid.state, OverlayAnimationState::Disappearing);
    EXPECT_GT(sDisMid.scale, 1.0);
    EXPECT_LT(sDisMid.scale, 3.2);

    // Disappearing -> Hidden
    const auto sDone = anim.tick((1000 + 1150) * kMs);
    EXPECT_EQ(sDone.state, OverlayAnimationState::Hidden);
    EXPECT_FALSE(sDone.visible);
    EXPECT_FALSE(sDone.needsMoreFrames);
    EXPECT_DOUBLE_EQ(sDone.scale, 1.0);
    EXPECT_DOUBLE_EQ(sDone.opacity, 0.0);
}

TEST(OverlayAnimationTest, RetriggerExtendsHoldWithoutRestartingScale) {
    OverlayAnimation anim;

    anim.trigger(0);
    anim.tick(200 * kMs);  // now Visible at enlarged scale
    ASSERT_EQ(anim.state(), OverlayAnimationState::Visible);
    const double enlarged = anim.currentScale();

    // Continuous shaking triggers again every 350 ms
    const auto r1 = anim.trigger(350 * kMs);
    EXPECT_EQ(r1.state, OverlayAnimationState::Visible);
    EXPECT_DOUBLE_EQ(r1.scale, enlarged);

    const auto r2 = anim.trigger(700 * kMs);
    EXPECT_EQ(r2.state, OverlayAnimationState::Visible);
    EXPECT_DOUBLE_EQ(r2.scale, enlarged);

    // Should remain Visible past the original 900 ms hold timeout
    const auto stillVis = anim.tick(1200 * kMs);
    EXPECT_EQ(stillVis.state, OverlayAnimationState::Visible);

    // Only after 900 ms past the LAST trigger (700 + 900 = 1600 ms) should it disappear
    const auto dis = anim.tick(1650 * kMs);
    EXPECT_EQ(dis.state, OverlayAnimationState::Disappearing);
}

TEST(OverlayAnimationTest, RetriggerDuringDisappearSmoothlyReverses) {
    OverlayAnimation anim;
    anim.trigger(0);
    anim.tick(200 * kMs);    // Visible
    anim.tick(950 * kMs);    // Disappearing
    const auto mid = anim.tick(1050 * kMs);
    ASSERT_EQ(mid.state, OverlayAnimationState::Disappearing);
    ASSERT_GT(mid.scale, 1.0);
    ASSERT_LT(mid.scale, anim.config().enlargedScale);

    // Retrigger reverses cleanly from current scale without jumping down to 1.0
    const auto reversed = anim.trigger(1060 * kMs);
    EXPECT_EQ(reversed.state, OverlayAnimationState::Appearing);
    EXPECT_DOUBLE_EQ(reversed.scale, mid.scale);
}

TEST(OverlayAnimationTest, ZeroAndLargeElapsedTimesHandledSafely) {
    OverlayConfig cfg;
    cfg.appearDurationMs = 150.0;
    cfg.holdTimeoutMs = 500.0;
    cfg.disappearDurationMs = 200.0;

    OverlayAnimation anim(cfg);
    anim.trigger(1000 * kMs);

    // Zero elapsed time stays valid
    const auto sZero = anim.tick(1000 * kMs);
    EXPECT_GE(sZero.scale, cfg.normalScale);
    EXPECT_LE(sZero.scale, cfg.enlargedScale);

    // Huge elapsed time clamps cleanly without negative scale/opacity
    const auto sHuge = anim.tick(100'000 * kMs);
    EXPECT_EQ(sHuge.state, OverlayAnimationState::Visible);
    EXPECT_DOUBLE_EQ(sHuge.scale, cfg.enlargedScale);
    EXPECT_DOUBLE_EQ(sHuge.opacity, 1.0);
}

TEST(OverlayAnimationTest, HotspotOriginKeepsTipAnchoredAcrossScales) {
    const Point2D cursor{-500.0, 240.0};  // negative virtual X coordinate
    const Point2D tipHotspot{0.0, 0.0};

    for (double scale : {1.0, 2.0, 3.2, 4.0}) {
        const Point2D origin = computeHotspotAnchoredOrigin(cursor, tipHotspot, scale);
        EXPECT_DOUBLE_EQ(origin.x + tipHotspot.x * scale, cursor.x);
        EXPECT_DOUBLE_EQ(origin.y + tipHotspot.y * scale, cursor.y);
    }

    const Point2D offsetHotspot{12.0, 8.0};
    const Point2D origin = computeHotspotAnchoredOrigin(cursor, offsetHotspot, 3.0);
    EXPECT_DOUBLE_EQ(origin.x, -536.0);
    EXPECT_DOUBLE_EQ(origin.y, 216.0);
}

TEST(OverlayAnimationTest, ConfigClampingRejectsInvalidValues) {
    OverlayConfig bad;
    bad.normalScale = -5.0;
    bad.enlargedScale = 0.2;
    bad.baseCursorHeightDip = 500.0;
    bad.appearDurationMs = -100.0;
    bad.holdTimeoutMs = 999999.0;
    bad.disappearDurationMs = -50.0;

    const OverlayConfig safe = OverlayConfig::clamped(bad);
    EXPECT_GE(safe.normalScale, 0.5);
    EXPECT_GT(safe.enlargedScale, safe.normalScale);
    EXPECT_LE(safe.enlargedScale, 8.0);
    EXPECT_LE(safe.baseCursorHeightDip, 96.0);
    EXPECT_DOUBLE_EQ(safe.appearDurationMs, 0.0);
    EXPECT_LE(safe.holdTimeoutMs, 10000.0);
    EXPECT_DOUBLE_EQ(safe.disappearDurationMs, 0.0);
}
