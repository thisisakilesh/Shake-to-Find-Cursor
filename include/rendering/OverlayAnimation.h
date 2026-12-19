#pragma once

#include "rendering/IOverlayRenderer.h"
#include "rendering/OverlayConfig.h"

#include <cstdint>

namespace shakecursor::rendering {

/// Snapshot produced by advancing OverlayAnimation.
struct AnimationSample {
    OverlayAnimationState state = OverlayAnimationState::Hidden;
    double scale = 1.0;
    double opacity = 0.0;
    bool visible = false;
    bool needsMoreFrames = false;
};

/// Pure C++20 animation state machine for the cursor overlay.
///
/// States: Hidden -> Appearing -> Visible -> Disappearing -> Hidden.
/// Uses monotonic nanosecond timestamps and smooth cubic easing.
/// Retriggering while already Visible/Appearing/Disappearing smoothly extends
/// visibility instead of restarting from normal scale.
class OverlayAnimation {
public:
    explicit OverlayAnimation(OverlayConfig config = {});

    void updateConfig(const OverlayConfig& config) noexcept;
    const OverlayConfig& config() const noexcept { return m_config; }

    /// Handles a new SHAKE DETECTED trigger at `timestampNs`.
    AnimationSample trigger(std::uint64_t timestampNs) noexcept;

    /// Advances the animation state machine to `timestampNs`.
    AnimationSample tick(std::uint64_t timestampNs) noexcept;

    /// Immediately resets to Hidden.
    void reset() noexcept;

    OverlayAnimationState state() const noexcept { return m_state; }
    double currentScale() const noexcept { return m_currentScale; }
    double currentOpacity() const noexcept { return m_currentOpacity; }
    bool isVisible() const noexcept { return m_state != OverlayAnimationState::Hidden; }

private:
    static double easeOutCubic(double t) noexcept;
    static double easeInOutCubic(double t) noexcept;

    AnimationSample currentSample() const noexcept;
    void startTransition(OverlayAnimationState nextState,
                         double targetScale,
                         double targetOpacity,
                         double fullDurationMs,
                         std::uint64_t timestampNs) noexcept;

    OverlayConfig m_config;
    OverlayAnimationState m_state = OverlayAnimationState::Hidden;

    double m_currentScale = 1.0;
    double m_currentOpacity = 0.0;

    double m_fromScale = 1.0;
    double m_toScale = 1.0;
    double m_fromOpacity = 0.0;
    double m_toOpacity = 0.0;

    std::uint64_t m_transitionStartNs = 0;
    std::uint64_t m_transitionDurationNs = 0;
    std::uint64_t m_lastTriggerNs = 0;
};

}  // namespace shakecursor::rendering
