#pragma once

#include <algorithm>
#include <cstdint>

namespace shakecursor::rendering {

/// Internal configuration for the cursor overlay renderer and animation.
///
/// No settings UI is exposed in Phase 4; values are stored in code for future
/// Phase 6 configurability.
struct OverlayConfig {
    /// Resting scale factor (1.0 = normal cursor size).
    double normalScale = 1.0;

    /// Target enlarged scale factor when a shake is detected (2.5 - 4.0 recommended).
    double enlargedScale = 3.2;

    /// Base logical pointer height in DIPs at 96 DPI (before scale factor).
    double baseCursorHeightDip = 28.0;

    /// Duration of the appear (grow) animation in milliseconds.
    double appearDurationMs = 150.0;

    /// Duration the overlay remains enlarged after the last shake detection.
    double holdTimeoutMs = 900.0;

    /// Duration of the disappear (shrink) animation in milliseconds.
    double disappearDurationMs = 200.0;

    /// Enable subtle drop shadow behind the vector pointer silhouette.
    bool shadowEnabled = true;

    /// Clamps configuration fields into safe, bounded ranges.
    static OverlayConfig clamped(const OverlayConfig& in) noexcept {
        OverlayConfig out = in;
        out.normalScale = std::clamp(in.normalScale, 0.5, 2.0);
        out.enlargedScale = std::clamp(in.enlargedScale, out.normalScale + 0.1, 8.0);
        out.baseCursorHeightDip = std::clamp(in.baseCursorHeightDip, 12.0, 96.0);
        out.appearDurationMs = std::clamp(in.appearDurationMs, 0.0, 2000.0);
        out.holdTimeoutMs = std::clamp(in.holdTimeoutMs, 0.0, 10000.0);
        out.disappearDurationMs = std::clamp(in.disappearDurationMs, 0.0, 2000.0);
        return out;
    }
};

}  // namespace shakecursor::rendering
