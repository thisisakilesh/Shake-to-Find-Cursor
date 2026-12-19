#include "core/SettingsStore.h"
#include "core/UserSettings.h"
#include "detection/ShakeDetector.h"
#include "platform/CursorVisibilityGuard.h"
#include "rendering/OverlayAnimation.h"
#include "SyntheticMouseGenerator.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

using shakecursor::core::SettingsStore;
using shakecursor::core::UserSettings;
using shakecursor::detection::ShakeDetector;
using shakecursor::platform::CursorVisibilityGuard;
using shakecursor::platform::ICursorVisibilityBackend;
using shakecursor::rendering::computeHotspotAnchoredOrigin;
using shakecursor::rendering::OverlayAnimation;
using shakecursor::rendering::OverlayAnimationState;
using shakecursor::rendering::OverlayConfig;
using shakecursor::rendering::Point2D;
using shakecursor::testing::generateShake;

namespace {

constexpr std::uint64_t kMs = 1'000'000ULL;

class CountingBackend final : public ICursorVisibilityBackend {
public:
    bool setSystemCursorVisible(bool visible) noexcept override {
        isVisible = visible;
        ++calls;
        return true;
    }
    bool isVisible = true;
    int calls = 0;
};

}  // namespace

TEST(Phase7HardeningTest, RapidContinuousShakeRemainsBoundedAndStable) {
    ShakeDetector detector;
    std::uint64_t t = 1'000'000'000ULL;
    int detections = 0;

    // 40 consecutive rapid diagonal bursts (~5,000+ events).
    for (int i = 0; i < 40; ++i) {
        const double angle = (i % 4) * 45.0;
        const auto burst = generateShake(angle, 240.0, 95.0, 5, 7.0, t);
        for (const auto& ev : burst) {
            const auto res = detector.processEvent(ev);
            EXPECT_TRUE(std::isfinite(res.confidence));
            EXPECT_GE(res.confidence, 0.0);
            EXPECT_LE(res.confidence, 1.0);
            if (res.detected) {
                ++detections;
            }
        }
        EXPECT_LE(detector.binCount(), shakecursor::detection::MicroBinBuffer::kCapacity);
        t = burst.back().timestampNs + 20 * kMs;
    }

    EXPECT_GT(detections, 0);
}

TEST(Phase7HardeningTest, LiveSettingsChangeDuringAnimationStaysBounded) {
    OverlayConfig initial;
    initial.enlargedScale = 3.2;
    initial.appearDurationMs = 150.0;
    initial.holdTimeoutMs = 900.0;
    initial.disappearDurationMs = 200.0;

    OverlayAnimation anim(initial);
    anim.trigger(0);
    anim.tick(60 * kMs);  // mid-appearing

    OverlayConfig updated;
    updated.enlargedScale = 5.0;
    updated.appearDurationMs = 80.0;
    updated.holdTimeoutMs = 300.0;
    updated.disappearDurationMs = 120.0;
    anim.updateConfig(updated);

    const auto mid = anim.tick(120 * kMs);
    EXPECT_TRUE(std::isfinite(mid.scale));
    EXPECT_TRUE(std::isfinite(mid.opacity));
    EXPECT_GE(mid.scale, updated.normalScale);
    EXPECT_LE(mid.scale, updated.enlargedScale);

    // Advance cleanly through Visible -> Disappearing -> Hidden even after mid-flight config swap.
    const auto vis = anim.tick(200 * kMs);
    EXPECT_EQ(vis.state, OverlayAnimationState::Visible);
    const auto dis = anim.tick(600 * kMs);
    EXPECT_EQ(dis.state, OverlayAnimationState::Disappearing);
    const auto done = anim.tick(800 * kMs);
    EXPECT_EQ(done.state, OverlayAnimationState::Hidden);
    EXPECT_DOUBLE_EQ(done.opacity, 0.0);
}

TEST(Phase7HardeningTest, FiftyEnableDisableCyclesNeverDriftVisibility) {
    CountingBackend backend;
    CursorVisibilityGuard guard(backend);
    OverlayAnimation anim;
    ShakeDetector detector;

    for (int i = 0; i < 50; ++i) {
        // Simulate trigger -> suppress -> show.
        ASSERT_TRUE(guard.acquireSuppression());
        anim.trigger(static_cast<std::uint64_t>(i) * 100 * kMs);

        // Simulate user toggling Enabled = false mid-animation.
        anim.reset();
        detector.reset();
        ASSERT_TRUE(guard.releaseSuppression());

        EXPECT_FALSE(guard.isSuppressed());
        EXPECT_TRUE(backend.isVisible);
        EXPECT_FALSE(anim.isVisible());
    }

    EXPECT_EQ(guard.stats().suppressFailures, 0u);
    EXPECT_EQ(guard.stats().restoreFailures, 0u);
    EXPECT_EQ(guard.stats().suppressedCount, 50u);
    EXPECT_EQ(guard.stats().restoredCount, 50u);
}

TEST(Phase7HardeningTest, NegativeAndMixedDpiVirtualCoordsPreserveHotspot) {
    const Point2D positions[] = {
        {0.0, 0.0},
        {-1920.0, 0.0},      // left monitor
        {-2560.0, -1440.0},  // upper-left mixed-DPI monitor
        {3840.0, 1080.0},    // right/bottom monitor
    };
    const double scales[] = {1.0, 1.25, 1.5, 2.0, 3.2};

    for (const auto& pos : positions) {
        for (double scale : scales) {
            const Point2D pad{48.0 * scale, 48.0 * scale};
            const Point2D origin = computeHotspotAnchoredOrigin(pos, pad, 1.0);
            EXPECT_DOUBLE_EQ(origin.x + pad.x, pos.x);
            EXPECT_DOUBLE_EQ(origin.y + pad.y, pos.y);
        }
    }
}

TEST(Phase7HardeningTest, PartialAndTruncatedConfigRecoverSafely) {
    const auto tempDir = std::filesystem::temp_directory_path() / "shakecursor_phase7_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);
    const auto path = (tempDir / "config.json").wstring();

    // Partial config keeps valid field and fills missing fields with defaults.
    {
        std::ofstream ofs(tempDir / "config.json", std::ios::binary | std::ios::trunc);
        ofs << R"({ "target_scale": 4.1 })";
    }
    const auto partial = SettingsStore::load(path);
    EXPECT_TRUE(partial.fileExisted);
    EXPECT_NEAR(partial.settings.targetScale, 4.1, 1e-6);
    EXPECT_DOUBLE_EQ(partial.settings.cooldownMs, UserSettings::defaults().cooldownMs);

    // Truncated file falls back safely without crashing.
    {
        std::ofstream ofs(tempDir / "config.json", std::ios::binary | std::ios::trunc);
        ofs << R"({ "target_scale": 4.1, "enabled": tr)";
    }
    const auto truncated = SettingsStore::load(path);
    EXPECT_TRUE(truncated.fileExisted);
    EXPECT_TRUE(truncated.repaired);

    std::filesystem::remove_all(tempDir);
}
