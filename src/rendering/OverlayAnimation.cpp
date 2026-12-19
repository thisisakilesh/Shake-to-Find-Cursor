#include "rendering/OverlayAnimation.h"

#include <algorithm>
#include <cmath>

namespace shakecursor::rendering {
namespace {

constexpr double kMsToNs = 1'000'000.0;

constexpr double clamp01(double value) noexcept {
    return std::clamp(value, 0.0, 1.0);
}

}  // namespace

OverlayAnimation::OverlayAnimation(OverlayConfig config)
    : m_config(OverlayConfig::clamped(config)),
      m_currentScale(m_config.normalScale),
      m_fromScale(m_config.normalScale),
      m_toScale(m_config.normalScale) {}

void OverlayAnimation::updateConfig(const OverlayConfig& config) noexcept {
    m_config = OverlayConfig::clamped(config);
    if (m_state == OverlayAnimationState::Hidden) {
        m_currentScale = m_config.normalScale;
        m_currentOpacity = 0.0;
    }
}

double OverlayAnimation::easeOutCubic(double t) noexcept {
    const double u = 1.0 - clamp01(t);
    return 1.0 - u * u * u;
}

double OverlayAnimation::easeInOutCubic(double t) noexcept {
    const double x = clamp01(t);
    if (x < 0.5) {
        return 4.0 * x * x * x;
    }
    const double u = -2.0 * x + 2.0;
    return 1.0 - (u * u * u) * 0.5;
}

void OverlayAnimation::reset() noexcept {
    m_state = OverlayAnimationState::Hidden;
    m_currentScale = m_config.normalScale;
    m_currentOpacity = 0.0;
    m_fromScale = m_config.normalScale;
    m_toScale = m_config.normalScale;
    m_fromOpacity = 0.0;
    m_toOpacity = 0.0;
    m_transitionStartNs = 0;
    m_transitionDurationNs = 0;
    m_lastTriggerNs = 0;
}

void OverlayAnimation::startTransition(OverlayAnimationState nextState,
                                       double targetScale,
                                       double targetOpacity,
                                       double fullDurationMs,
                                       std::uint64_t timestampNs) noexcept {
    m_state = nextState;
    m_fromScale = m_currentScale;
    m_toScale = targetScale;
    m_fromOpacity = m_currentOpacity;
    m_toOpacity = targetOpacity;
    m_transitionStartNs = timestampNs;

    // Scale transition duration proportionally when interrupting mid-animation.
    const double span = std::max(0.01, m_config.enlargedScale - m_config.normalScale);
    const double fraction = clamp01(std::abs(targetScale - m_currentScale) / span);
    const double durationMs = std::max(0.0, fullDurationMs * fraction);
    m_transitionDurationNs = static_cast<std::uint64_t>(std::llround(durationMs * kMsToNs));
}

AnimationSample OverlayAnimation::currentSample() const noexcept {
    AnimationSample sample{};
    sample.state = m_state;
    sample.scale = std::clamp(m_currentScale, m_config.normalScale, m_config.enlargedScale);
    sample.opacity = clamp01(m_currentOpacity);
    sample.visible = (m_state != OverlayAnimationState::Hidden);
    sample.needsMoreFrames = (m_state != OverlayAnimationState::Hidden);
    return sample;
}

AnimationSample OverlayAnimation::trigger(std::uint64_t timestampNs) noexcept {
    m_lastTriggerNs = timestampNs;

    switch (m_state) {
        case OverlayAnimationState::Hidden:
            m_currentScale = m_config.normalScale;
            m_currentOpacity = 0.0;
            startTransition(OverlayAnimationState::Appearing,
                            m_config.enlargedScale,
                            1.0,
                            m_config.appearDurationMs,
                            timestampNs);
            if (m_transitionDurationNs == 0) {
                m_currentScale = m_config.enlargedScale;
                m_currentOpacity = 1.0;
                m_state = OverlayAnimationState::Visible;
            }
            break;

        case OverlayAnimationState::Appearing:
        case OverlayAnimationState::Visible:
            // Continuous shake: extend hold timeout without restarting scale.
            break;

        case OverlayAnimationState::Disappearing:
            // Smoothly reverse back up toward enlarged scale from current size.
            startTransition(OverlayAnimationState::Appearing,
                            m_config.enlargedScale,
                            1.0,
                            m_config.appearDurationMs,
                            timestampNs);
            if (m_transitionDurationNs == 0) {
                m_currentScale = m_config.enlargedScale;
                m_currentOpacity = 1.0;
                m_state = OverlayAnimationState::Visible;
            }
            break;
    }

    return currentSample();
}

AnimationSample OverlayAnimation::tick(std::uint64_t timestampNs) noexcept {
    switch (m_state) {
        case OverlayAnimationState::Hidden:
            return currentSample();

        case OverlayAnimationState::Appearing: {
            const std::uint64_t elapsed =
                timestampNs >= m_transitionStartNs ? (timestampNs - m_transitionStartNs) : 0ULL;
            const double t = m_transitionDurationNs == 0
                                 ? 1.0
                                 : clamp01(static_cast<double>(elapsed) /
                                           static_cast<double>(m_transitionDurationNs));
            const double e = easeOutCubic(t);
            m_currentScale = m_fromScale + (m_toScale - m_fromScale) * e;
            m_currentOpacity = m_fromOpacity + (m_toOpacity - m_fromOpacity) * e;

            if (t >= 1.0) {
                m_currentScale = m_config.enlargedScale;
                m_currentOpacity = 1.0;
                m_state = OverlayAnimationState::Visible;
            }
            break;
        }

        case OverlayAnimationState::Visible: {
            const std::uint64_t holdNs =
                static_cast<std::uint64_t>(std::llround(m_config.holdTimeoutMs * kMsToNs));
            const std::uint64_t elapsed =
                timestampNs >= m_lastTriggerNs ? (timestampNs - m_lastTriggerNs) : 0ULL;
            if (elapsed >= holdNs) {
                startTransition(OverlayAnimationState::Disappearing,
                                m_config.normalScale,
                                0.0,
                                m_config.disappearDurationMs,
                                timestampNs);
                if (m_transitionDurationNs == 0) {
                    reset();
                }
            }
            break;
        }

        case OverlayAnimationState::Disappearing: {
            const std::uint64_t elapsed =
                timestampNs >= m_transitionStartNs ? (timestampNs - m_transitionStartNs) : 0ULL;
            const double t = m_transitionDurationNs == 0
                                 ? 1.0
                                 : clamp01(static_cast<double>(elapsed) /
                                           static_cast<double>(m_transitionDurationNs));
            const double e = easeInOutCubic(t);
            m_currentScale = m_fromScale + (m_toScale - m_fromScale) * e;
            m_currentOpacity = m_fromOpacity + (m_toOpacity - m_fromOpacity) * e;

            if (t >= 1.0) {
                reset();
            }
            break;
        }
    }

    return currentSample();
}

}  // namespace shakecursor::rendering
