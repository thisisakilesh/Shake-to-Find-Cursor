#pragma once

namespace shakecursor::platform::windows {

/// Session-local single-instance mutex guard.
///
/// Uses `Local\` namespace so independent user sessions do not collide.
class SingleInstanceGuard {
public:
    explicit SingleInstanceGuard(const wchar_t* mutexName = L"Local\\ShakeToFindCursor_SingleInstance");
    ~SingleInstanceGuard();

    SingleInstanceGuard(const SingleInstanceGuard&) = delete;
    SingleInstanceGuard& operator=(const SingleInstanceGuard&) = delete;

    /// Returns true if this process owns the session mutex (primary instance).
    bool isPrimaryInstance() const noexcept { return m_isPrimary; }

private:
    void* m_handle = nullptr;
    bool m_isPrimary = false;
};

}  // namespace shakecursor::platform::windows
