#pragma once

#include "platform/CursorVisibilityGuard.h"
#include "platform/ICursorVisibilityController.h"

#include <memory>

namespace shakecursor::platform::windows {

/// Windows cursor-visibility controller backed by the official documented
/// Magnification API (Magnification.dll -> MagShowSystemCursor).
///
/// Design properties:
/// - Loaded dynamically from System32 only (LOAD_LIBRARY_SEARCH_SYSTEM32).
/// - Suppresses ONLY the DWM-composited cursor sprite; NEVER calls
///   SetSystemCursor(), SPI_SETCURSORS, or modifies HKCU\Control Panel\Cursors.
/// - Works at standard user integrity (asInvoker), zero admin/UIAccess required.
/// - Fails gracefully to Visible if Magnification API is unavailable.
/// - On process exit or TerminateProcess, DWM automatically restores cursor
///   visibility when the process's magnification context closes.
class MagnificationCursorVisibility final : public ICursorVisibilityController {
public:
    MagnificationCursorVisibility();
    ~MagnificationCursorVisibility() override;

    MagnificationCursorVisibility(const MagnificationCursorVisibility&) = delete;
    MagnificationCursorVisibility& operator=(const MagnificationCursorVisibility&) = delete;
    MagnificationCursorVisibility(MagnificationCursorVisibility&&) = delete;
    MagnificationCursorVisibility& operator=(MagnificationCursorVisibility&&) = delete;

    bool initialize() override;
    bool acquireSuppression() noexcept override;
    bool releaseSuppression() noexcept override;
    bool recoverIfNecessary() noexcept override;
    void shutdown() noexcept override;

    bool isInitialized() const noexcept override;
    bool isSuppressed() const noexcept override;
    CursorVisibilityState state() const noexcept override;
    CursorVisibilityStats stats() const noexcept override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}  // namespace shakecursor::platform::windows
