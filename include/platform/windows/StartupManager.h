#pragma once

#include <string>

namespace shakecursor::platform::windows {

/// Manages opt-in per-user Windows startup registration via:
/// HKCU\Software\Microsoft\Windows\CurrentVersion\Run
///
/// Requires zero administrator privileges and creates no scheduled tasks or services.
class StartupManager {
public:
    static constexpr const wchar_t* kValueName = L"ShakeToFindCursor";

    /// Returns a safely quoted command line pointing at `executablePath`.
    static std::wstring buildQuotedCommandLine(const std::wstring& executablePath);

    /// Returns true if the current user's Run entry exists.
    static bool isEnabled() noexcept;

    /// Adds or removes the current user's Run entry cleanly.
    static bool setEnabled(bool enabled) noexcept;
};

}  // namespace shakecursor::platform::windows
