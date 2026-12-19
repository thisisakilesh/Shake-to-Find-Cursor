#pragma once

#include "detection/DetectionConfig.h"
#include "detection/DetectionTypes.h"
#include "detection/MicroBinBuffer.h"
#include "input/IMouseInput.h"

#include <cstdint>
#include <functional>

namespace shakecursor::detection {

/// Optional callback invoked when a shake is detected.
using ShakeCallback = std::function<void(const DetectionResult&)>;

/// Optional callback invoked on detector state transitions.
using StateTransitionCallback = std::function<void(DetectorState, DetectorState, std::uint64_t)>;

/// Platform-independent, rotation-invariant Shake Detection Engine.
///
/// Consumes normalized MouseMovementEvent values from Phase 2 without ever
/// touching Win32 APIs, GetCursorPos, RAWINPUT, or rendering subsystems.
class ShakeDetector final : public input::IMouseInputObserver {
public:
    explicit ShakeDetector(ShakeDetectorConfig config = {});

    /// Updates detector configuration and resets transient tracking state.
    void updateConfig(const ShakeDetectorConfig& config) noexcept;

    /// Returns the active configuration.
    const ShakeDetectorConfig& config() const noexcept { return m_config; }

    /// Processes a single normalized movement event and returns the resulting
    /// detection assessment.
    DetectionResult processEvent(const input::MouseMovementEvent& event) noexcept;

    /// IMouseInputObserver adapter forwarding to processEvent().
    void onMouseMovement(const input::MouseMovementEvent& event) override;

    /// Resets the buffer and returns the state machine to Idle.
    void reset() noexcept;

    /// Optional callback invoked only when `result.detected == true`.
    void setShakeCallback(ShakeCallback callback) { m_onShake = std::move(callback); }

    /// Optional callback invoked when the detector transitions states.
    void setStateTransitionCallback(StateTransitionCallback callback) {
        m_onStateTransition = std::move(callback);
    }

    DetectorState state() const noexcept { return m_state; }
    std::uint32_t binCount() const noexcept { return static_cast<std::uint32_t>(m_bins.size()); }
    const ShakeDetectorStats& stats() const noexcept { return m_stats; }
    void resetStats() noexcept { m_stats = {}; }

private:
    void transitionTo(DetectorState nextState, std::uint64_t timestampNs) noexcept;
    DetectionResult makeSnapshot(std::uint64_t timestampNs, bool detected) const noexcept;
    ConfidenceBreakdown computeConfidence(
        const PrincipalAxisResult& axisResult,
        std::uint32_t reversalCount,
        double meanVelocity,
        double meanAmplitude,
        double pathEfficiency,
        double activeSpanSec) const noexcept;

    ShakeDetectorConfig m_config;
    MicroBinBuffer m_bins;
    DetectorState m_state = DetectorState::Idle;

    std::uint64_t m_lastTimestampNs = 0;
    bool m_hasLastTimestamp = false;
    std::uint64_t m_cooldownStartNs = 0;
    double m_lastConfidence = 0.0;

    ShakeDetectorStats m_stats{};
    ShakeCallback m_onShake;
    StateTransitionCallback m_onStateTransition;
};

}  // namespace shakecursor::detection
