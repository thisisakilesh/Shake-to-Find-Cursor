#include "core/SettingsStore.h"
#include "core/UserSettings.h"
#include "platform/windows/StartupManager.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

using shakecursor::core::SettingsStore;
using shakecursor::core::UserSettings;
using shakecursor::platform::windows::StartupManager;

TEST(UserSettingsTest, DefaultsMatchPhase5Baseline) {
    const UserSettings s = UserSettings::defaults();
    EXPECT_TRUE(s.enabled);
    EXPECT_FALSE(s.launchAtStartup);
    EXPECT_DOUBLE_EQ(s.activationThreshold, 0.72);
    EXPECT_DOUBLE_EQ(s.deactivationThreshold, 0.40);
    EXPECT_DOUBLE_EQ(s.cooldownMs, 350.0);
    EXPECT_DOUBLE_EQ(s.microBinMs, 4.0);
    EXPECT_TRUE(s.ignoreWhileMouseButtonDown);
    EXPECT_DOUBLE_EQ(s.targetScale, 3.2);
    EXPECT_DOUBLE_EQ(s.appearDurationMs, 150.0);
    EXPECT_DOUBLE_EQ(s.holdDurationMs, 900.0);
    EXPECT_DOUBLE_EQ(s.disappearDurationMs, 200.0);
    EXPECT_EQ(s.preferredVisibilityBackend, "magnification");
    EXPECT_TRUE(s.allowVisibilityFallback);
}

TEST(UserSettingsTest, JsonRoundTripPreservesAllFields) {
    UserSettings original;
    original.enabled = false;
    original.launchAtStartup = true;
    original.activationThreshold = 0.65;
    original.deactivationThreshold = 0.35;
    original.cooldownMs = 450.0;
    original.microBinMs = 5.0;
    original.ignoreWhileMouseButtonDown = false;
    original.targetScale = 4.0;
    original.appearDurationMs = 120.0;
    original.holdDurationMs = 1100.0;
    original.disappearDurationMs = 250.0;
    original.preferredVisibilityBackend = "none";
    original.allowVisibilityFallback = false;

    const std::string json = UserSettings::serializeJson(original);
    UserSettings parsed;
    std::vector<std::string> warnings;
    ASSERT_TRUE(UserSettings::parseJson(json, parsed, warnings));
    EXPECT_TRUE(warnings.empty());

    EXPECT_EQ(parsed.enabled, original.enabled);
    EXPECT_EQ(parsed.launchAtStartup, original.launchAtStartup);
    EXPECT_NEAR(parsed.activationThreshold, original.activationThreshold, 1e-6);
    EXPECT_NEAR(parsed.deactivationThreshold, original.deactivationThreshold, 1e-6);
    EXPECT_NEAR(parsed.cooldownMs, original.cooldownMs, 1e-6);
    EXPECT_NEAR(parsed.microBinMs, original.microBinMs, 1e-6);
    EXPECT_EQ(parsed.ignoreWhileMouseButtonDown, original.ignoreWhileMouseButtonDown);
    EXPECT_NEAR(parsed.targetScale, original.targetScale, 1e-6);
    EXPECT_NEAR(parsed.appearDurationMs, original.appearDurationMs, 1e-6);
    EXPECT_NEAR(parsed.holdDurationMs, original.holdDurationMs, 1e-6);
    EXPECT_NEAR(parsed.disappearDurationMs, original.disappearDurationMs, 1e-6);
    EXPECT_EQ(parsed.preferredVisibilityBackend, original.preferredVisibilityBackend);
    EXPECT_EQ(parsed.allowVisibilityFallback, original.allowVisibilityFallback);
}

TEST(UserSettingsTest, MalformedJsonFallsBackSafely) {
    UserSettings parsed;
    std::vector<std::string> warnings;
    EXPECT_FALSE(UserSettings::parseJson("{ not valid json !!!", parsed, warnings));
    EXPECT_FALSE(warnings.empty());
    EXPECT_DOUBLE_EQ(parsed.targetScale, UserSettings::defaults().targetScale);
}

TEST(UserSettingsTest, InvalidValuesNanAndInfinityAreRepaired) {
    UserSettings s = UserSettings::defaults();
    s.activationThreshold = std::numeric_limits<double>::quiet_NaN();
    s.deactivationThreshold = std::numeric_limits<double>::infinity();
    s.cooldownMs = -100.0;
    s.targetScale = 999.0;
    s.appearDurationMs = -50.0;
    s.holdDurationMs = 999999.0;
    s.disappearDurationMs = -1.0;
    s.preferredVisibilityBackend = "invalid_backend";

    std::vector<std::string> warnings;
    EXPECT_FALSE(UserSettings::validateAndRepair(s, warnings));
    EXPECT_GE(warnings.size(), 7u);

    const UserSettings def = UserSettings::defaults();
    EXPECT_DOUBLE_EQ(s.activationThreshold, def.activationThreshold);
    EXPECT_DOUBLE_EQ(s.deactivationThreshold, def.deactivationThreshold);
    EXPECT_DOUBLE_EQ(s.cooldownMs, def.cooldownMs);
    EXPECT_DOUBLE_EQ(s.targetScale, def.targetScale);
    EXPECT_DOUBLE_EQ(s.appearDurationMs, def.appearDurationMs);
    EXPECT_DOUBLE_EQ(s.holdDurationMs, def.holdDurationMs);
    EXPECT_DOUBLE_EQ(s.disappearDurationMs, def.disappearDurationMs);
    EXPECT_EQ(s.preferredVisibilityBackend, def.preferredVisibilityBackend);
}

TEST(UserSettingsTest, DeactivationMustStayBelowActivationThreshold) {
    UserSettings s = UserSettings::defaults();
    s.activationThreshold = 0.50;
    s.deactivationThreshold = 0.70;
    std::vector<std::string> warnings;
    EXPECT_FALSE(UserSettings::validateAndRepair(s, warnings));
    EXPECT_LT(s.deactivationThreshold, s.activationThreshold);
}

TEST(UserSettingsTest, UnknownKeysAreIgnoredWithWarning) {
    const std::string json = R"({
        "enabled": true,
        "future_key": 123,
        "nested_unknown": { "a": [1, 2, 3] },
        "target_scale": 3.5
    })";
    UserSettings parsed;
    std::vector<std::string> warnings;
    ASSERT_TRUE(UserSettings::parseJson(json, parsed, warnings));
    EXPECT_EQ(warnings.size(), 2u);
    EXPECT_TRUE(parsed.enabled);
    EXPECT_NEAR(parsed.targetScale, 3.5, 1e-6);
}

TEST(UserSettingsTest, OversizedConfigRejectedSafely) {
    const std::string huge(70 * 1024, ' ');
    UserSettings parsed;
    std::vector<std::string> warnings;
    EXPECT_FALSE(UserSettings::parseJson(huge, parsed, warnings));
    EXPECT_FALSE(warnings.empty());
}

TEST(UserSettingsTest, MapsCleanlyToDetectorAndOverlayConfigs) {
    UserSettings s;
    s.activationThreshold = 0.68;
    s.cooldownMs = 400.0;
    s.targetScale = 3.8;
    s.holdDurationMs = 1000.0;

    const auto det = s.toDetectorConfig();
    EXPECT_DOUBLE_EQ(det.activationThreshold, 0.68);
    EXPECT_EQ(det.cooldownDurationNs, 400'000'000ULL);

    const auto ov = s.toOverlayConfig();
    EXPECT_DOUBLE_EQ(ov.enlargedScale, 3.8);
    EXPECT_DOUBLE_EQ(ov.holdTimeoutMs, 1000.0);
}

TEST(UserSettingsTest, AtomicStoreSaveLoadAndMissingRecovery) {
    const auto tempDir = std::filesystem::temp_directory_path() / "shakecursor_phase6_test";
    std::filesystem::remove_all(tempDir);
    const auto cfgPath = (tempDir / "config.json").wstring();

    // Missing file returns defaults safely.
    const auto missing = SettingsStore::load(cfgPath);
    EXPECT_FALSE(missing.fileExisted);
    EXPECT_DOUBLE_EQ(missing.settings.targetScale, 3.2);

    // Atomic save + reload round trip.
    UserSettings custom;
    custom.targetScale = 4.2;
    custom.cooldownMs = 500.0;
    ASSERT_TRUE(SettingsStore::saveAtomic(custom, cfgPath));

    const auto loaded = SettingsStore::load(cfgPath);
    EXPECT_TRUE(loaded.fileExisted);
    EXPECT_FALSE(loaded.repaired);
    EXPECT_NEAR(loaded.settings.targetScale, 4.2, 1e-6);
    EXPECT_NEAR(loaded.settings.cooldownMs, 500.0, 1e-6);

    // Corrupt file recovers gracefully.
    {
        std::ofstream ofs(tempDir / "config.json", std::ios::binary | std::ios::trunc);
        ofs << "{{corrupt";
    }
    const auto recovered = SettingsStore::load(cfgPath);
    EXPECT_TRUE(recovered.fileExisted);
    EXPECT_TRUE(recovered.repaired);
    EXPECT_DOUBLE_EQ(recovered.settings.targetScale, 3.2);

    std::filesystem::remove_all(tempDir);
}

TEST(UserSettingsTest, StartupCommandLineQuotesPathsWithSpaces) {
    const std::wstring quoted =
        StartupManager::buildQuotedCommandLine(L"D:\\Shake to Find Cursor\\shake_cursor.exe");
    EXPECT_EQ(quoted, L"\"D:\\Shake to Find Cursor\\shake_cursor.exe\"");
    EXPECT_EQ(StartupManager::buildQuotedCommandLine(quoted), quoted);
    EXPECT_TRUE(StartupManager::buildQuotedCommandLine(L"").empty());
}
