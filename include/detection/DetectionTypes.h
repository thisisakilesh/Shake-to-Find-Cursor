#pragma once

#include <cstdint>

namespace shakecursor::detection {

/// Explicit states of the shake detection state machine.
enum class DetectorState : std::uint8_t {
    Idle = 0,
    Tracking = 1,
    Triggered = 2,
    Cooldown = 3,
};

constexpr const char* toString(DetectorState state) noexcept {
    switch (state) {
        case DetectorState::Idle:      return "Idle";
        case DetectorState::Tracking:  return "Tracking";
        case DetectorState::Triggered: return "Triggered";
        case DetectorState::Cooldown:  return "Cooldown";
    }
    return "Unknown";
}

/// Platform-independent 2D unit direction vector.
struct Vec2 {
    double x = 0.0;
    double y = 0.0;
};

/// A single temporal aggregation bin (~4 ms) of Raw Input movement.
struct MicroBin {
    std::uint64_t startTimestampNs = 0;
    std::uint64_t endTimestampNs = 0;
    double sumDx = 0.0;
    double sumDy = 0.0;
    double sumDistance = 0.0;
    std::uint32_t eventCount = 0;
};

/// Summary of a segmented projected movement stroke along the principal axis.
struct StrokeSummary {
    std::uint64_t startTimestampNs = 0;
    std::uint64_t endTimestampNs = 0;
    double projectedDisplacement = 0.0;
    double absAmplitude = 0.0;
    double durationSec = 0.0;
    double meanVelocity = 0.0;
    int sign = 0;  // +1 or -1 along principal axis
};

/// Individual normalized contributions making up the composite confidence score.
struct ConfidenceBreakdown {
    double reversalScore = 0.0;
    double velocityScore = 0.0;
    double amplitudeScore = 0.0;
    double axisConsistencyScore = 0.0;
    double pathEfficiencyScore = 0.0;
    double temporalScore = 0.0;
    double total = 0.0;
};

/// Platform-independent output of processing one MouseMovementEvent.
struct DetectionResult {
    bool detected = false;
    DetectorState state = DetectorState::Idle;
    double confidence = 0.0;
    std::uint64_t timestampNs = 0;
    Vec2 axis{};
    double axisAngleDeg = 0.0;
    std::uint32_t strokeCount = 0;
    std::uint32_t reversalCount = 0;
    double peakVelocity = 0.0;
    double maxStrokeAmplitude = 0.0;
    double pathEfficiency = 0.0;  // directDisplacement / totalPathLength
    std::uint32_t binCount = 0;
    ConfidenceBreakdown breakdown{};
};

/// Lightweight cumulative diagnostics for ShakeDetector verification.
struct ShakeDetectorStats {
    std::uint64_t eventsProcessed = 0;
    std::uint64_t eventsIgnoredButtonDown = 0;
    std::uint64_t eventsIgnoredAbsolute = 0;
    std::uint64_t eventsIgnoredInvalidTime = 0;
    std::uint64_t totalDetections = 0;
    std::uint64_t stateTransitions = 0;
    double maxConfidenceObserved = 0.0;
    double peakVelocityObserved = 0.0;
};

}  // namespace shakecursor::detection
