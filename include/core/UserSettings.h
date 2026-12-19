#pragma once

#include "detection/DetectionConfig.h"
#include "rendering/OverlayConfig.h"

#include <string>
#include <string_view>
#include <vector>

namespace shakecursor::core {

/// Canonical user-facing settings model preserving Phase 5 verified defaults.
struct UserSettings {
    // General
    bool enabled = true;
    bool launchAtStartup = false;

    // Detection
    double activationThreshold = 0.72;
    double deactivationThreshold = 0.40;
    double cooldownMs = 350.0;
    double microBinMs = 4.0;
    bool ignoreWhileMouseButtonDown = true;

    // Cursor Animation
    double targetScale = 3.2;
    double appearDurationMs = 150.0;
    double holdDurationMs = 900.0;
    double disappearDurationMs = 200.0;

    // Cursor Visibility
    std::string preferredVisibilityBackend = "magnification";
    bool allowVisibilityFallback = true;

    /// Returns canonical defaults matching verified Phase 5 behavior.
    static UserSettings defaults() { return UserSettings{}; }

    /// Validates every field against safe bounds and repairs invalid values
    /// to their canonical defaults. Appends human-readable repair messages.
    static bool validateAndRepair(UserSettings& settings, std::vector<std::string>& warnings);

    /// Serializes settings into a clean, human-readable JSON object.
    static std::string serializeJson(const UserSettings& settings);

    /// Parses and validates a JSON object string (untrusted input safe).
    /// Returns false only if top-level syntax is malformed; valid fields are
    /// retained and invalid/missing fields fall back to defaults.
    static bool parseJson(std::string_view jsonText,
                          UserSettings& outSettings,
                          std::vector<std::string>& warnings);

    /// Maps detection settings onto Phase 3 ShakeDetectorConfig.
    detection::ShakeDetectorConfig toDetectorConfig() const noexcept;

    /// Maps animation settings onto Phase 4 OverlayConfig.
    rendering::OverlayConfig toOverlayConfig() const noexcept;
};

}  // namespace shakecursor::core
