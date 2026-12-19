#include "platform/windows/MagnificationCursorVisibility.h"

#include "diagnostics/Logger.h"

#include <windows.h>

namespace shakecursor::platform::windows {
namespace {

using MagInitializeFn = BOOL(WINAPI*)();
using MagUninitializeFn = BOOL(WINAPI*)();
using MagShowSystemCursorFn = BOOL(WINAPI*)(BOOL fShowCursor);

class MagApiBackend final : public ICursorVisibilityBackend {
public:
    MagShowSystemCursorFn showSystemCursor = nullptr;

    bool setSystemCursorVisible(bool visible) noexcept override {
        if (showSystemCursor == nullptr) {
            return false;
        }
        const BOOL ok = showSystemCursor(visible ? TRUE : FALSE);
        if (!ok) {
            diagnostics::Logger::logWin32Error(
                visible ? "MagShowSystemCursor(TRUE) failed" : "MagShowSystemCursor(FALSE) failed",
                GetLastError());
            return false;
        }
        return true;
    }
};

}  // namespace

struct MagnificationCursorVisibility::Impl {
    HMODULE module = nullptr;
    MagInitializeFn magInitialize = nullptr;
    MagUninitializeFn magUninitialize = nullptr;
    MagApiBackend backend;
    CursorVisibilityGuard guard{backend};
    bool initialized = false;

    ~Impl() {
        shutdownAll();
    }

    void shutdownAll() noexcept {
        if (initialized) {
            // Always restore the real cursor before uninitializing Magnification.
            guard.recoverIfNecessary();
            if (magUninitialize != nullptr) {
                magUninitialize();
            }
            initialized = false;
        }
        backend.showSystemCursor = nullptr;
        magInitialize = nullptr;
        magUninitialize = nullptr;
        if (module != nullptr) {
            FreeLibrary(module);
            module = nullptr;
        }
        guard.reset();
    }
};

MagnificationCursorVisibility::MagnificationCursorVisibility()
    : m_impl(std::make_unique<Impl>()) {}

MagnificationCursorVisibility::~MagnificationCursorVisibility() = default;

bool MagnificationCursorVisibility::initialize() {
    if (m_impl->initialized) {
        return true;
    }

    // Load strictly from System32 to prevent DLL search-order hijacking.
    HMODULE mod = LoadLibraryExW(
        L"Magnification.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (mod == nullptr) {
        diagnostics::Logger::logWin32Error(
            "LoadLibraryExW(Magnification.dll) failed; falling back to visible real cursor",
            GetLastError());
        return false;
    }

    auto pInit = reinterpret_cast<MagInitializeFn>(GetProcAddress(mod, "MagInitialize"));
    auto pUninit = reinterpret_cast<MagUninitializeFn>(GetProcAddress(mod, "MagUninitialize"));
    auto pShow = reinterpret_cast<MagShowSystemCursorFn>(GetProcAddress(mod, "MagShowSystemCursor"));

    if (pInit == nullptr || pUninit == nullptr || pShow == nullptr) {
        diagnostics::Logger::warn(
            "Magnification.dll missing required exports; falling back to visible real cursor");
        FreeLibrary(mod);
        return false;
    }

    if (!pInit()) {
        diagnostics::Logger::logWin32Error(
            "MagInitialize() failed; falling back to visible real cursor",
            GetLastError());
        FreeLibrary(mod);
        return false;
    }

    m_impl->module = mod;
    m_impl->magInitialize = pInit;
    m_impl->magUninitialize = pUninit;
    m_impl->backend.showSystemCursor = pShow;
    m_impl->initialized = true;
    diagnostics::Logger::info(
        "MagnificationCursorVisibility initialized (MagShowSystemCursor ready)");
    return true;
}

bool MagnificationCursorVisibility::acquireSuppression() noexcept {
    if (!m_impl->initialized) {
        return false;
    }
    return m_impl->guard.acquireSuppression();
}

bool MagnificationCursorVisibility::releaseSuppression() noexcept {
    if (!m_impl->initialized) {
        return true;
    }
    return m_impl->guard.releaseSuppression();
}

bool MagnificationCursorVisibility::recoverIfNecessary() noexcept {
    if (!m_impl->initialized) {
        return true;
    }
    return m_impl->guard.recoverIfNecessary();
}

void MagnificationCursorVisibility::shutdown() noexcept {
    m_impl->shutdownAll();
}

bool MagnificationCursorVisibility::isInitialized() const noexcept {
    return m_impl->initialized;
}

bool MagnificationCursorVisibility::isSuppressed() const noexcept {
    return m_impl->guard.isSuppressed();
}

CursorVisibilityState MagnificationCursorVisibility::state() const noexcept {
    return m_impl->guard.state();
}

CursorVisibilityStats MagnificationCursorVisibility::stats() const noexcept {
    return m_impl->guard.stats();
}

}  // namespace shakecursor::platform::windows
