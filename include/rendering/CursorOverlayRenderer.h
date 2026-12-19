#pragma once

#include "rendering/IOverlayRenderer.h"
#include "rendering/OverlayAnimation.h"
#include "rendering/OverlayConfig.h"

#include <memory>

namespace shakecursor::rendering {

/// GPU-accelerated, transparent, click-through, topmost cursor overlay renderer
/// built on Direct3D 11, DXGI composition swap chain, Direct2D 1.1, and
/// DirectComposition.
///
/// Uses an original vector pointer silhouette anchored strictly at its tip
/// hotspot. Never calls SetSystemCursor or modifies Windows cursor state.
class CursorOverlayRenderer final : public IOverlayRenderer {
public:
    explicit CursorOverlayRenderer(OverlayConfig config = {});
    ~CursorOverlayRenderer() override;

    CursorOverlayRenderer(const CursorOverlayRenderer&) = delete;
    CursorOverlayRenderer& operator=(const CursorOverlayRenderer&) = delete;
    CursorOverlayRenderer(CursorOverlayRenderer&&) = delete;
    CursorOverlayRenderer& operator=(CursorOverlayRenderer&&) = delete;

    // IOverlayRenderer
    bool initialize() override;
    void showOrRefresh(std::uint64_t timestampNs) override;
    bool update(std::uint64_t timestampNs) override;
    void hide() noexcept override;
    void updateConfig(const OverlayConfig& config) noexcept override;
    void shutdown() noexcept override;

    bool isInitialized() const noexcept override;
    bool isVisible() const noexcept override;
    OverlayAnimationState animationState() const noexcept override;
    double currentScale() const noexcept override;
    double currentOpacity() const noexcept override;
    std::uint64_t recommendedFrameIntervalNs() const noexcept override;
    OverlayDiagnostics diagnostics() const noexcept override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}  // namespace shakecursor::rendering
