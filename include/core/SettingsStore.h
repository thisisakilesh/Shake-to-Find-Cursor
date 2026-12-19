#pragma once

#include "core/UserSettings.h"

#include <string>

namespace shakecursor::core {

/// Result of attempting to load configuration from disk.
struct SettingsLoadResult {
    UserSettings settings;
    bool fileExisted = false;
    bool repaired = false;
    std::wstring path;
};

/// Atomic per-user JSON configuration persistence under
/// %LOCALAPPDATA%\ShakeToFindCursor\config.json.
class SettingsStore {
public:
    /// Returns the default per-user config file path.
    static std::wstring defaultConfigPath();

    /// Loads and validates settings from `path` (defaults to %LOCALAPPDATA%).
    /// Never crashes on missing or corrupted files.
    static SettingsLoadResult load(const std::wstring& path = defaultConfigPath());

    /// Atomically writes settings via temp file + flush + replace.
    /// Existing valid file is preserved if saving fails.
    static bool saveAtomic(const UserSettings& settings,
                           const std::wstring& path = defaultConfigPath());
};

}  // namespace shakecursor::core
