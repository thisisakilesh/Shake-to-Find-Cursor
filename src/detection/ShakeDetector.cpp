#include "detection/ShakeDetector.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace shakecursor::detection {
namespace {

constexpr double kNanosecondsToSeconds = 1.0e-9;
constexpr std::size_t kMaxStrokes = 64;

constexpr double clamp01(double value) noexcept {
    return std::clamp(value, 0.0, 1.0);
}

bool qualifiesStroke(const StrokeSummary& stroke, const ShakeDetectorConfig& cfg) noexcept {
    return stroke.sign != 0 &&
           stroke.absAmplitude >= cfg.minimumStrokeAmplitude &&
           stroke.meanVelocity >= cfg.minimumVelocity;
}

}  // namespace

ShakeDetector::ShakeDetector(ShakeDetectorConfig config)
    : m_config(config) {}

void ShakeDetector::updateConfig(const ShakeDetectorConfig& config) noexcept {
    m_config = config;
    reset();
}

void ShakeDetector::reset() noexcept {
    m_bins.clear();
    m_hasLastTimestamp = false;
    m_lastTimestampNs = 0;
    m_cooldownStartNs = 0;
    m_lastConfidence = 0.0;
    transitionTo(DetectorState::Idle, 0);
}

void ShakeDetector::transitionTo(DetectorState nextState, std::uint64_t timestampNs) noexcept {
    if (m_state == nextState) {
        return;
    }
    const DetectorState previous = m_state;
    m_state = nextState;
    ++m_stats.stateTransitions;

    if (m_onStateTransition) {
        try {
            m_onStateTransition(previous, nextState, timestampNs);
        } catch (...) {
            // Never propagate callback exceptions into the input path.
        }
    }
}

DetectionResult ShakeDetector::makeSnapshot(std::uint64_t timestampNs, bool detected) const noexcept {
    DetectionResult result{};
    result.detected = detected;
    result.state = m_state;
    result.confidence = m_lastConfidence;
    result.timestampNs = timestampNs;
    result.binCount = static_cast<std::uint32_t>(m_bins.size());
    return result;
}

ConfidenceBreakdown ShakeDetector::computeConfidence(
    const PrincipalAxisResult& axisResult,
    std::uint32_t reversalCount,
    double meanVelocity,
    double meanAmplitude,
    double pathEfficiency,
    double activeSpanSec) const noexcept {
    ConfidenceBreakdown b{};

    const double targetRev = static_cast<double>(std::max<std::uint32_t>(1, m_config.targetReversalCount));
    b.reversalScore = clamp01(static_cast<double>(reversalCount) / targetRev);

    const double velSpan = std::max(1.0, m_config.referenceVelocity - m_config.minimumVelocity * 0.5);
    b.velocityScore = clamp01((meanVelocity - m_config.minimumVelocity * 0.5) / velSpan);

    const double ampSpan = std::max(1.0, m_config.referenceAmplitude - m_config.minimumStrokeAmplitude * 0.5);
    b.amplitudeScore = clamp01((meanAmplitude - m_config.minimumStrokeAmplitude * 0.5) / ampSpan);

    b.axisConsistencyScore = clamp01(axisResult.consistency);

    // Back-and-forth motion has LOW direct/total ratio (pathEfficiency near 0).
    // Straight swipes have pathEfficiency near 1.0 -> score near 0.0.
    b.pathEfficiencyScore = clamp01(1.0 - pathEfficiency);

    // Temporal compactness: reward bursts spanning comfortably inside window.
    const double windowSec = std::max(1.0e-3, static_cast<double>(m_config.analysisWindowDurationNs) * kNanosecondsToSeconds);
    b.temporalScore = clamp01(1.15 - (activeSpanSec / windowSec) * 0.75);

    b.total = clamp01(
        0.30 * b.reversalScore +
        0.20 * b.velocityScore +
        0.15 * b.amplitudeScore +
        0.15 * b.axisConsistencyScore +
        0.10 * b.pathEfficiencyScore +
        0.10 * b.temporalScore);

    return b;
}

void ShakeDetector::onMouseMovement(const input::MouseMovementEvent& event) {
    (void)processEvent(event);
}

DetectionResult ShakeDetector::processEvent(const input::MouseMovementEvent& event) noexcept {
    ++m_stats.eventsProcessed;

    // Guard 1: ignore absolute positioning devices in relative shake detector.
    if (event.absolute) {
        ++m_stats.eventsIgnoredAbsolute;
        return makeSnapshot(event.timestampNs, false);
    }

    // Guard 2: timestamp validation (reject backward / zero timestamp jumps).
    if (m_hasLastTimestamp && event.timestampNs < m_lastTimestampNs) {
        ++m_stats.eventsIgnoredInvalidTime;
        return makeSnapshot(m_lastTimestampNs, false);
    }

    const std::uint64_t dtNs = m_hasLastTimestamp ? (event.timestampNs - m_lastTimestampNs) : 0ULL;
    m_lastTimestampNs = event.timestampNs;
    m_hasLastTimestamp = true;

    // Long idle gap clears history and returns cleanly to Idle.
    if (dtNs > m_config.maxIdleGapNs) {
        m_bins.clear();
        m_lastConfidence = 0.0;
        if (m_state != DetectorState::Cooldown ||
            (event.timestampNs - m_cooldownStartNs) >= m_config.cooldownDurationNs) {
            transitionTo(DetectorState::Idle, event.timestampNs);
        }
    }

    // Guard 3: drag / paint / text-selection button guard.
    if (m_config.ignoreWhileMouseButtonDown && event.isAnyButtonDown()) {
        ++m_stats.eventsIgnoredButtonDown;
        m_bins.clear();
        m_lastConfidence = 0.0;
        if (m_state == DetectorState::Tracking) {
            transitionTo(DetectorState::Idle, event.timestampNs);
        }
        return makeSnapshot(event.timestampNs, false);
    }

    // Advance Triggered -> Cooldown automatically on subsequent event.
    if (m_state == DetectorState::Triggered) {
        transitionTo(DetectorState::Cooldown, event.timestampNs);
    }

    // Append relative displacement (using double avoids int32 overflow).
    const double dx = static_cast<double>(event.deltaX);
    const double dy = static_cast<double>(event.deltaY);
    const double distance = std::hypot(dx, dy);

    if (distance > 0.0) {
        m_bins.push(event.timestampNs, dx, dy, distance, m_config.microBinDurationNs);
    }

    // Evict stale bins outside the rolling analysis window.
    if (event.timestampNs > m_config.analysisWindowDurationNs) {
        m_bins.evictOlderThan(event.timestampNs - m_config.analysisWindowDurationNs);
    }

    // Exit cooldown once elapsed (and hysteresis satisfied or buffer cleared).
    if (m_state == DetectorState::Cooldown) {
        const std::uint64_t cooldownElapsed =
            event.timestampNs >= m_cooldownStartNs ? (event.timestampNs - m_cooldownStartNs) : 0ULL;
        if (cooldownElapsed >= m_config.cooldownDurationNs) {
            transitionTo(DetectorState::Idle, event.timestampNs);
        }
    }

    if (m_bins.empty()) {
        m_lastConfidence = 0.0;
        if (m_state == DetectorState::Tracking) {
            transitionTo(DetectorState::Idle, event.timestampNs);
        }
        return makeSnapshot(event.timestampNs, false);
    }

    if (m_state == DetectorState::Idle) {
        transitionTo(DetectorState::Tracking, event.timestampNs);
    }

    // Principal-axis estimation (rotation-invariant).
    const PrincipalAxisResult axisResult = m_bins.computePrincipalAxis();
    const double minDtSec = static_cast<double>(std::max<std::uint64_t>(1ULL, m_config.minDtNs)) * kNanosecondsToSeconds;

    // Stroke segmentation along the principal axis using dead-zone hysteresis.
    std::array<StrokeSummary, kMaxStrokes> qualifiedStrokes{};
    std::size_t qualifiedCount = 0;

    auto commitStroke = [&](const StrokeSummary& s) noexcept {
        if (!qualifiesStroke(s, m_config) || qualifiedCount >= kMaxStrokes) {
            return;
        }
        if (qualifiedCount > 0) {
            const StrokeSummary& prev = qualifiedStrokes[qualifiedCount - 1];
            const std::uint64_t gapNs =
                s.startTimestampNs > prev.endTimestampNs ? (s.startTimestampNs - prev.endTimestampNs) : 0ULL;
            if (gapNs > m_config.maxInterStrokeGapNs) {
                // Sequence broken by a pause; restart stroke sequence from here.
                qualifiedCount = 0;
            }
        }
        qualifiedStrokes[qualifiedCount++] = s;
    };

    StrokeSummary current{};
    double oppositeAccum = 0.0;
    std::uint64_t oppositeStartNs = 0;

    const std::size_t binCount = m_bins.size();
    for (std::size_t i = 0; i < binCount; ++i) {
        const MicroBin& bin = m_bins.at(i);
        const double proj = bin.sumDx * axisResult.axis.x + bin.sumDy * axisResult.axis.y;
        if (proj == 0.0) {
            continue;
        }
        const int sign = proj > 0.0 ? 1 : -1;

        if (current.sign == 0) {
            current.startTimestampNs = bin.startTimestampNs;
            current.endTimestampNs = bin.endTimestampNs;
            current.projectedDisplacement += proj;
            if (std::abs(current.projectedDisplacement) >= m_config.deadZoneCounts) {
                current.sign = current.projectedDisplacement > 0.0 ? 1 : -1;
            }
            continue;
        }

        if (sign == current.sign) {
            current.projectedDisplacement += proj;
            current.endTimestampNs = bin.endTimestampNs;
            oppositeAccum = 0.0;
            oppositeStartNs = 0;
        } else {
            if (oppositeAccum == 0.0) {
                oppositeStartNs = bin.startTimestampNs;
            }
            oppositeAccum += proj;
            if (std::abs(oppositeAccum) >= m_config.deadZoneCounts) {
                // Finalize current stroke and begin a new opposite-sign stroke.
                current.absAmplitude = std::abs(current.projectedDisplacement);
                const std::uint64_t durNs =
                    current.endTimestampNs >= current.startTimestampNs
                        ? (current.endTimestampNs - current.startTimestampNs)
                        : 0ULL;
                current.durationSec = std::max(minDtSec, static_cast<double>(durNs) * kNanosecondsToSeconds);
                current.meanVelocity = current.absAmplitude / current.durationSec;
                commitStroke(current);

                current = StrokeSummary{};
                current.sign = sign;
                current.startTimestampNs = oppositeStartNs;
                current.endTimestampNs = bin.endTimestampNs;
                current.projectedDisplacement = oppositeAccum;
                oppositeAccum = 0.0;
                oppositeStartNs = 0;
            }
        }
    }

    // Finalize trailing stroke (in-progress) so valid shakes trigger promptly.
    if (current.sign != 0) {
        current.absAmplitude = std::abs(current.projectedDisplacement);
        const std::uint64_t durNs =
            current.endTimestampNs >= current.startTimestampNs
                ? (current.endTimestampNs - current.startTimestampNs)
                : 0ULL;
        current.durationSec = std::max(minDtSec, static_cast<double>(durNs) * kNanosecondsToSeconds);
        current.meanVelocity = current.absAmplitude / current.durationSec;
        commitStroke(current);
    }

    // Count qualified balanced direction reversals + gather velocity/amplitude stats.
    std::uint32_t reversalCount = 0;
    double sumVelocity = 0.0;
    double peakVelocity = 0.0;
    double sumAmplitude = 0.0;
    double maxAmplitude = 0.0;

    for (std::size_t i = 0; i < qualifiedCount; ++i) {
        const StrokeSummary& s = qualifiedStrokes[i];
        sumVelocity += s.meanVelocity;
        peakVelocity = std::max(peakVelocity, s.meanVelocity);
        sumAmplitude += s.absAmplitude;
        maxAmplitude = std::max(maxAmplitude, s.absAmplitude);

        if (i > 0) {
            const StrokeSummary& prev = qualifiedStrokes[i - 1];
            if (s.sign != prev.sign) {
                const double smaller = std::min(prev.absAmplitude, s.absAmplitude);
                const double larger = std::max(prev.absAmplitude, s.absAmplitude);
                const double balance = larger > 1e-6 ? (smaller / larger) : 0.0;
                if (balance >= m_config.minimumReversalStrength) {
                    ++reversalCount;
                }
            }
        }
    }

    const double meanVelocity = qualifiedCount > 0 ? (sumVelocity / static_cast<double>(qualifiedCount)) : 0.0;
    const double meanAmplitude = qualifiedCount > 0 ? (sumAmplitude / static_cast<double>(qualifiedCount)) : 0.0;

    const double totalPath = m_bins.totalPathDistance();
    const double netDisp = m_bins.netDisplacement();
    const double pathEfficiency = totalPath > 1e-6 ? clamp01(netDisp / totalPath) : 1.0;

    double activeSpanSec = 0.0;
    if (qualifiedCount >= 2) {
        const std::uint64_t spanNs =
            qualifiedStrokes[qualifiedCount - 1].endTimestampNs >= qualifiedStrokes[0].startTimestampNs
                ? (qualifiedStrokes[qualifiedCount - 1].endTimestampNs - qualifiedStrokes[0].startTimestampNs)
                : 0ULL;
        activeSpanSec = static_cast<double>(spanNs) * kNanosecondsToSeconds;
    }

    const ConfidenceBreakdown breakdown = computeConfidence(
        axisResult, reversalCount, meanVelocity, meanAmplitude, pathEfficiency, activeSpanSec);

    m_lastConfidence = breakdown.total;
    m_stats.maxConfidenceObserved = std::max(m_stats.maxConfidenceObserved, breakdown.total);
    m_stats.peakVelocityObserved = std::max(m_stats.peakVelocityObserved, peakVelocity);

    DetectionResult result{};
    result.state = m_state;
    result.confidence = breakdown.total;
    result.timestampNs = event.timestampNs;
    result.axis = axisResult.axis;
    result.axisAngleDeg = axisResult.angleDeg;
    result.strokeCount = static_cast<std::uint32_t>(qualifiedCount);
    result.reversalCount = reversalCount;
    result.peakVelocity = peakVelocity;
    result.maxStrokeAmplitude = maxAmplitude;
    result.pathEfficiency = pathEfficiency;
    result.binCount = static_cast<std::uint32_t>(binCount);
    result.breakdown = breakdown;

    const bool meetsHardMinimums =
        qualifiedCount >= m_config.minimumStrokeCount &&
        reversalCount >= m_config.minimumReversalCount;

    if (m_state == DetectorState::Tracking &&
        meetsHardMinimums &&
        breakdown.total >= m_config.activationThreshold) {
        result.detected = true;
        ++m_stats.totalDetections;
        m_cooldownStartNs = event.timestampNs;
        transitionTo(DetectorState::Triggered, event.timestampNs);
        result.state = m_state;

        // Immediately enter Cooldown after reporting this detection so the next
        // event cannot re-emit while confidence remains high (hysteresis).
        transitionTo(DetectorState::Cooldown, event.timestampNs);

        if (m_onShake) {
            try {
                m_onShake(result);
            } catch (...) {
                // Never propagate callback exceptions into the input path.
            }
        }
    } else if (m_state == DetectorState::Cooldown &&
               breakdown.total < m_config.deactivationThreshold &&
               event.timestampNs >= m_cooldownStartNs &&
               (event.timestampNs - m_cooldownStartNs) >= m_config.cooldownDurationNs) {
        transitionTo(DetectorState::Idle, event.timestampNs);
        result.state = m_state;
    }

    return result;
}

}  // namespace shakecursor::detection
