#pragma once

#include <cstdint>

namespace shakecursor::detection {

/// Configuration parameters for the ShakeDetector engine.
///
/// All values are expressed in Raw Input device counts and monotonic
/// nanoseconds so detection remains independent of display resolution,
/// monitor arrangement, and DPI scaling.
struct ShakeDetectorConfig {
    /// Width of each temporal aggregation bin (default: 4 ms).
    std::uint64_t microBinDurationNs = 4'000'000ULL;

    /// Rolling lookback window for stroke & reversal analysis (default: 650 ms).
    std::uint64_t analysisWindowDurationNs = 650'000'000ULL;

    /// Maximum allowed gap between consecutive qualified strokes (default: 240 ms).
    std::uint64_t maxInterStrokeGapNs = 240'000'000ULL;

    /// Cooldown duration after a successful detection (default: 350 ms).
    std::uint64_t cooldownDurationNs = 350'000'000ULL;

    /// Minimum single-sample projected displacement considered non-noise (counts).
    double deadZoneCounts = 8.0;

    /// Minimum projected displacement for a stroke to qualify (counts).
    double minimumStrokeAmplitude = 45.0;

    /// Reference amplitude yielding a 1.0 normalized amplitude score (counts).
    double referenceAmplitude = 180.0;

    /// Minimum mean projected speed for a stroke to qualify (counts/sec).
    double minimumVelocity = 550.0;

    /// Reference speed yielding a 1.0 normalized velocity score (counts/sec).
    double referenceVelocity = 1800.0;

    /// Minimum amplitude ratio min(prev, curr) / max(prev, curr) for a reversal
    /// to qualify as balanced back-and-forth motion.
    double minimumReversalStrength = 0.35;

    /// Minimum qualified strokes required inside the analysis window.
    std::uint32_t minimumStrokeCount = 3;

    /// Hard minimum qualified direction reversals required to trigger.
    std::uint32_t minimumReversalCount = 2;

    /// Reversal count yielding a full 1.0 reversal score.
    std::uint32_t targetReversalCount = 3;

    /// Composite confidence required to transition Tracking -> Triggered.
    double activationThreshold = 0.72;

    /// Hysteresis confidence threshold below which the detector fully resets
    /// after cooldown.
    double deactivationThreshold = 0.40;

    /// Minimum clamped dt for velocity calculations (default: 0.25 ms).
    std::uint64_t minDtNs = 250'000ULL;

    /// Idle gap after which tracking history is cleared (default: 2.0 s).
    std::uint64_t maxIdleGapNs = 2'000'000'000ULL;

    /// Phase 1 decision: ignore movement while any mouse button is held down
    /// to prevent accidental triggers while dragging, painting, or selecting.
    bool ignoreWhileMouseButtonDown = true;
};

}  // namespace shakecursor::detection
