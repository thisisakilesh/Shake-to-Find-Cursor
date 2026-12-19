#pragma once

#include <cstdint>

namespace shakecursor::rendering {

/// Explicit visual states of the cursor overlay animation state machine.
enum class OverlayAnimationState : std::uint8_t {
    Hidden = 0,
    Appearing = 1,
    Visible = 2,
    Disappearing = 3,
};

constexpr const char* toString(OverlayAnimationState state) noexcept {
    switch (state) {
        case OverlayAnimationState::Hidden:       return "Hidden";
        case OverlayAnimationState::Appearing:    return "Appearing";
        case OverlayAnimationState::Visible:      return "Visible";
        case OverlayAnimationState::Disappearing: return "Disappearing";
    }
    return "Unknown";
}

/// Pure 2D point used for hotspot-anchored placement math.
struct Point2D {
    double x = 0.0;
    double y = 0.0;
};

/// Computes the top-left origin so that a scaled cursor hotspot remains locked
/// exactly on `cursorPos`.
constexpr Point2D computeHotspotAnchoredOrigin(
    Point2D cursorPos,
    Point2D localHotspot,
    double scale) noexcept {
    return Point2D{
        cursorPos.x - localHotspot.x * scale,
        cursorPos.y - localHotspot.y * scale,
    };
}

/// Diagnostic snapshot emitted by overlay renderers (no Win32 leakage).
struct OverlayDiagnostics {
    bool initialized = false;
    bool d3d11Ready = false;
    bool dxgiReady = false;
    bool direct2DReady = false;
    bool directCompositionReady = false;
    bool warpFallback = false;
    std::int32_t virtualX = 0;
    std::int32_t virtualY = 0;
    std::int32_t virtualWidth = 0;
    std::int32_t virtualHeight = 0;
    OverlayAnimationState state = OverlayAnimationState::Hidden;
    double scale = 1.0;
    double opacity = 0.0;
    std::int32_t cursorX = 0;
    std::int32_t cursorY = 0;
    std::uint64_t framesRendered = 0;
    std::uint64_t deviceRecoveries = 0;
};

/// Platform-independent interface for the cursor overlay renderer.
class IOverlayRenderer {
public:
    virtual ~IOverlayRenderer() = default;

    /// Initializes window and graphics resources. Returns false on failure.
    virtual bool initialize() = 0;

    /// Called when ShakeDetector triggers. Starts the overlay if hidden, or
    /// extends/refreshes the hold timeout if already enlarged.
    virtual void showOrRefresh(std::uint64_t timestampNs) = 0;

    /// Advances animation and renders a frame if visible/animating.
    /// Returns true if more animation frames are needed immediately.
    virtual bool update(std::uint64_t timestampNs) = 0;

    /// Hides the overlay immediately and stops animation.
    virtual void hide() noexcept = 0;

    /// Updates overlay animation/visual configuration live.
    virtual void updateConfig(const struct OverlayConfig& config) noexcept = 0;

    /// Releases all window and GPU resources safely.
    virtual void shutdown() noexcept = 0;

    virtual bool isInitialized() const noexcept = 0;
    virtual bool isVisible() const noexcept = 0;
    virtual OverlayAnimationState animationState() const noexcept = 0;
    virtual double currentScale() const noexcept = 0;
    virtual double currentOpacity() const noexcept = 0;
    virtual std::uint64_t recommendedFrameIntervalNs() const noexcept = 0;
    virtual OverlayDiagnostics diagnostics() const noexcept = 0;
};

}  // namespace shakecursor::rendering
