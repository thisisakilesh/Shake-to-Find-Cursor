#include "detection/ShakeDetector.h"
#include "SyntheticMouseGenerator.h"

#include <gtest/gtest.h>

#include <limits>
#include <vector>

using shakecursor::detection::DetectionResult;
using shakecursor::detection::DetectorState;
using shakecursor::detection::ShakeDetector;
using shakecursor::detection::ShakeDetectorConfig;
using shakecursor::input::MouseButton;
using shakecursor::input::MouseMovementEvent;
using shakecursor::testing::generateCircle;
using shakecursor::testing::generateJitter;
using shakecursor::testing::generateShake;
using shakecursor::testing::generateStraightMovement;

namespace {

int runStream(ShakeDetector& detector,
              const std::vector<MouseMovementEvent>& events,
              DetectionResult* lastDetection = nullptr) {
    int count = 0;
    for (const auto& ev : events) {
        const DetectionResult res = detector.processEvent(ev);
        if (res.detected) {
            ++count;
            if (lastDetection != nullptr) {
                *lastDetection = res;
            }
        }
    }
    return count;
}

}  // namespace

TEST(ShakeDetectorTest, NoMovementAndSingleMovementDoNotTrigger) {
    ShakeDetector detector;
    EXPECT_EQ(detector.state(), DetectorState::Idle);

    MouseMovementEvent ev{};
    ev.deltaX = 50;
    ev.deltaY = 0;
    ev.timestampNs = 1'000'000'000ULL;

    const auto res = detector.processEvent(ev);
    EXPECT_FALSE(res.detected);
    EXPECT_EQ(res.state, DetectorState::Tracking);
}

TEST(ShakeDetectorTest, NormalStraightMovementsDoNotTrigger) {
    const double angles[] = {0.0, 30.0, 45.0, 90.0, 135.0, 180.0};
    for (double angle : angles) {
        ShakeDetector detector;
        const auto events = generateStraightMovement(angle, 1200.0, 250.0);
        EXPECT_EQ(runStream(detector, events), 0) << "angle=" << angle;
    }
}

TEST(ShakeDetectorTest, SmallJitterDoesNotTrigger) {
    ShakeDetector detector;
    const auto jitter = generateJitter(80, 2, 7.0);
    EXPECT_EQ(runStream(detector, jitter), 0);
}

TEST(ShakeDetectorTest, SlowWanderingCircleDoesNotTrigger) {
    ShakeDetector detector;
    const auto slowCircle = generateCircle(80.0, 1800.0, 2.0, 7.0);
    EXPECT_EQ(runStream(detector, slowCircle), 0);
}

TEST(ShakeDetectorTest, WeakLowAmplitudeAndSlowShakesDoNotTrigger) {
    {
        ShakeDetector detector;
        const auto lowAmp = generateShake(0.0, 25.0, 100.0, 5);
        EXPECT_EQ(runStream(detector, lowAmp), 0);
    }
    {
        ShakeDetector detector;
        const auto slowShake = generateShake(0.0, 180.0, 420.0, 5);
        EXPECT_EQ(runStream(detector, slowShake), 0);
    }
    {
        ShakeDetector detector;
        const auto tooFewStrokes = generateShake(0.0, 220.0, 100.0, 2);
        EXPECT_EQ(runStream(detector, tooFewStrokes), 0);
    }
}

TEST(ShakeDetectorTest, RotationInvariantAcrossAllAngles) {
    const double angles[] = {
        0.0, 15.0, 30.0, 45.0, 60.0, 90.0,
        120.0, 135.0, 180.0, 225.0, 270.0, 315.0
    };

    for (double angle : angles) {
        ShakeDetector detector;
        DetectionResult hit{};
        const auto events = generateShake(angle, 240.0, 100.0, 5);
        const int detections = runStream(detector, events, &hit);
        EXPECT_EQ(detections, 1) << "Expected single detection at angle=" << angle;
        EXPECT_GE(hit.confidence, detector.config().activationThreshold);
        EXPECT_GE(hit.reversalCount, detector.config().minimumReversalCount);
    }
}

TEST(ShakeDetectorTest, RealPhase2DiagonalCaptureTriggers) {
    // Replays the actual diagonal shake pattern captured in Phase 2 hardware testing
    // (~140 Hz, ~7 ms nominal interval, alternating +23/-13 and -31/+19 bursts).
    struct Sample { std::int32_t dx; std::int32_t dy; double tMs; };
    const Sample realSamples[] = {
        {17,-13,751.9}, {23,-13,759.1}, {22,-11,766.6}, {22,-9,774.9},
        {22,-8,780.3},  {22,-7,787.6},  {18,-4,795.1},  {17,-2,801.5},
        {14,-2,809.3},  {11,0,816.0},   {8,0,823.4},    {4,0,830.0},
        {3,0,838.0},    {1,0,844.4},    {0,1,853.0},    {-1,2,859.2},
        {-7,7,866.6},   {-23,19,873.2}, {-27,19,880.3}, {-31,18,888.2},
        {-31,17,894.6}, {-31,17,901.9}, {-31,16,909.0}, {-27,14,916.5},
        {-26,12,923.4}, {-17,9,930.3},  {-16,5,937.5},  {-9,2,944.7},
        {-7,2,951.9},   {-3,0,959.1},   {-2,-3,966.5},  {0,-14,973.4},
        {9,-27,981.1},  {13,-24,987.8}, {21,-27,994.8}, {22,-22,1002.2},
        {31,-26,1009.2},{31,-17,1016.8},{29,-15,1023.4},{22,-9,1030.9},
        {14,-5,1038.2}, {9,-2,1044.9},  {4,-2,1052.3},  {3,-1,1059.2},
        {1,0,1066.7},   {0,1,1073.6},   {-4,5,1081.1},  {-17,13,1088.7},
        {-27,18,1095.2},{-25,15,1103.0}
    };

    ShakeDetector detector;
    DetectionResult hit{};
    int detections = 0;

    for (const auto& s : realSamples) {
        MouseMovementEvent ev{};
        ev.deltaX = s.dx;
        ev.deltaY = s.dy;
        ev.timestampNs = static_cast<std::uint64_t>(s.tMs * 1e6);
        const auto res = detector.processEvent(ev);
        if (res.detected) {
            ++detections;
            hit = res;
        }
    }

    EXPECT_EQ(detections, 1);
    EXPECT_GE(hit.confidence, detector.config().activationThreshold);
}

TEST(ShakeDetectorTest, StateMachineTransitionsAndCooldownPreventDoubleTrigger) {
    ShakeDetector detector;
    std::vector<DetectorState> states;
    detector.setStateTransitionCallback([&](DetectorState /*from*/, DetectorState to, std::uint64_t) {
        states.push_back(to);
    });

    const auto firstShake = generateShake(0.0, 240.0, 100.0, 5, 7.0, 1'000'000'000ULL);
    DetectionResult firstHit{};
    EXPECT_EQ(runStream(detector, firstShake, &firstHit), 1);
    EXPECT_EQ(detector.state(), DetectorState::Cooldown);

    // Immediate second shake starting right after the first trigger and
    // finishing well inside the 350 ms cooldown window must NOT trigger.
    const std::uint64_t insideCooldownStartNs = firstHit.timestampNs + 20'000'000ULL;
    const auto secondShake = generateShake(0.0, 240.0, 80.0, 3, 7.0, insideCooldownStartNs);
    ASSERT_LT(secondShake.back().timestampNs - firstHit.timestampNs,
              detector.config().cooldownDurationNs);
    EXPECT_EQ(runStream(detector, secondShake), 0);

    // Verify expected state progression happened at least once.
    ASSERT_GE(states.size(), 3u);
    EXPECT_EQ(states[0], DetectorState::Tracking);
    EXPECT_EQ(states[1], DetectorState::Triggered);
    EXPECT_EQ(states[2], DetectorState::Cooldown);

    // After cooldown expires and idle gap passes, a fresh shake must trigger again.
    const std::uint64_t laterNs = firstHit.timestampNs + 1'500'000'000ULL;
    const auto thirdShake = generateShake(90.0, 240.0, 100.0, 5, 7.0, laterNs);
    EXPECT_EQ(runStream(detector, thirdShake), 1);
}

TEST(ShakeDetectorTest, ButtonDownGuardSuppressesDragShake) {
    ShakeDetectorConfig cfg;
    cfg.ignoreWhileMouseButtonDown = true;
    ShakeDetector detector(cfg);

    const auto dragShake = generateShake(0.0, 260.0, 100.0, 5, 7.0,
                                         1'000'000'000ULL, MouseButton::Left);
    EXPECT_EQ(runStream(detector, dragShake), 0);
    EXPECT_GT(detector.stats().eventsIgnoredButtonDown, 0u);
}

TEST(ShakeDetectorTest, EdgeCasesHandledSafely) {
    ShakeDetector detector;

    // dt = 0 burst
    MouseMovementEvent e1{};
    e1.deltaX = 20;
    e1.timestampNs = 1'000'000'000ULL;
    EXPECT_FALSE(detector.processEvent(e1).detected);
    EXPECT_FALSE(detector.processEvent(e1).detected);

    // Backward timestamp rejected safely
    MouseMovementEvent backward{};
    backward.deltaX = -20;
    backward.timestampNs = 900'000'000ULL;
    EXPECT_FALSE(detector.processEvent(backward).detected);
    EXPECT_EQ(detector.stats().eventsIgnoredInvalidTime, 1u);

    // Absolute input ignored safely
    MouseMovementEvent absEvent{};
    absEvent.deltaX = 32768;
    absEvent.deltaY = 32768;
    absEvent.absolute = true;
    absEvent.timestampNs = 1'010'000'000ULL;
    EXPECT_FALSE(detector.processEvent(absEvent).detected);
    EXPECT_EQ(detector.stats().eventsIgnoredAbsolute, 1u);

    // Extreme integer bounds must not overflow or crash
    MouseMovementEvent huge{};
    huge.deltaX = std::numeric_limits<std::int32_t>::max();
    huge.deltaY = std::numeric_limits<std::int32_t>::min();
    huge.timestampNs = 1'020'000'000ULL;
    EXPECT_NO_THROW((void)detector.processEvent(huge));
}
