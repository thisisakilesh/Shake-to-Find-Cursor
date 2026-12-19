#include "core/Application.h"
#include "core/AppVersion.h"
#include "core/SettingsStore.h"
#include "detection/ShakeDetector.h"
#include "diagnostics/Logger.h"
#include "platform/windows/MagnificationCursorVisibility.h"
#include "platform/windows/SingleInstanceGuard.h"
#include "platform/windows/StartupManager.h"
#include "rendering/CursorOverlayRenderer.h"
#include "ui/SettingsWindow.h"
#include "ui/TrayIcon.h"

#include <windows.h>

int WINAPI wWinMain(HINSTANCE /*instance*/, HINSTANCE /*prevInstance*/,
                    PWSTR /*cmdLine*/, int /*showCmd*/) {
    // Enforce single instance per user session before registering Raw Input/tray.
    shakecursor::platform::windows::SingleInstanceGuard singleInstance;
    if (!singleInstance.isPrimaryInstance()) {
        return 0;
    }

    // Load & validate persistent per-user settings (never crashes on malformed file).
    shakecursor::core::SettingsLoadResult loadResult = shakecursor::core::SettingsStore::load();
    shakecursor::core::UserSettings settings = loadResult.settings;
    if (!loadResult.fileExisted || loadResult.repaired) {
        shakecursor::core::SettingsStore::saveAtomic(settings, loadResult.path);
    }

    // Sync startup checkbox state with actual HKCU\...\Run registry entry.
    settings.launchAtStartup = shakecursor::platform::windows::StartupManager::isEnabled();

    shakecursor::core::ApplicationConfig appConfig;
    shakecursor::core::Application app(appConfig);
    if (!app.initialize()) {
        return 1;
    }

    // Initialize Phase 4 GPU overlay renderer with persisted animation settings.
    shakecursor::rendering::CursorOverlayRenderer overlay(settings.toOverlayConfig());
    if (!overlay.initialize()) {
        shakecursor::diagnostics::Logger::error("Failed to initialize CursorOverlayRenderer");
        return 1;
    }
    app.setOverlayRenderer(&overlay);

    // Initialize Phase 5 crash-safe cursor visibility controller.
    shakecursor::platform::windows::MagnificationCursorVisibility cursorVisibility;
    if (cursorVisibility.initialize()) {
        app.setCursorVisibilityController(&cursorVisibility);
    } else {
        shakecursor::diagnostics::Logger::warn(
            "Cursor visibility suppression unavailable; running in overlay-only mode");
    }

    // Initialize Phase 3 ShakeDetector with persisted detection settings.
    shakecursor::detection::ShakeDetector detector(settings.toDetectorConfig());
    detector.setShakeCallback([&](const shakecursor::detection::DetectionResult& result) {
        if (!settings.enabled) {
            return;
        }
        app.notifyOverlayTriggered(result.timestampNs);
    });
    app.mouseInput().addObserver(&detector);

    shakecursor::ui::TrayIcon tray;
    shakecursor::ui::SettingsWindow settingsWindow;

    auto applyLiveSettings = [&](const shakecursor::core::UserSettings& next) {
        const bool startupChanged = (next.launchAtStartup != settings.launchAtStartup);
        const bool enabledChanged = (next.enabled != settings.enabled);
        settings = next;

        if (startupChanged) {
            shakecursor::platform::windows::StartupManager::setEnabled(settings.launchAtStartup);
            settings.launchAtStartup = shakecursor::platform::windows::StartupManager::isEnabled();
        }

        if (enabledChanged && !settings.enabled) {
            overlay.hide();
            cursorVisibility.releaseSuppression();
            detector.reset();
            shakecursor::diagnostics::Logger::info("Application disabled via tray/settings");
        } else if (enabledChanged && settings.enabled) {
            detector.reset();
            shakecursor::diagnostics::Logger::info("Application enabled via tray/settings");
        }

        detector.updateConfig(settings.toDetectorConfig());
        overlay.updateConfig(settings.toOverlayConfig());
        tray.syncState(settings.enabled, settings.launchAtStartup);
        settingsWindow.sync(settings);
        shakecursor::core::SettingsStore::saveAtomic(settings, loadResult.path);
    };

    shakecursor::ui::TrayCallbacks trayCallbacks;
    trayCallbacks.onToggleEnabled = [&]() {
        auto next = settings;
        next.enabled = !next.enabled;
        applyLiveSettings(next);
    };
    trayCallbacks.onOpenSettings = [&]() {
        settingsWindow.show(settings, applyLiveSettings);
    };
    trayCallbacks.onToggleStartup = [&]() {
        auto next = settings;
        next.launchAtStartup = !next.launchAtStartup;
        applyLiveSettings(next);
    };
    trayCallbacks.onAbout = [&]() {
        std::wstring aboutText = std::wstring(shakecursor::core::kAppNameW) + L" (v" +
                                 shakecursor::core::kAppVersionW + L")\n\n"
                                 L"Native Windows C++20 utility.\n"
                                 L"Shake your mouse to temporarily enlarge the pointer.\n\n"
                                 L"Zero network access. Standard user privileges.";
        MessageBoxW(
            nullptr,
            aboutText.c_str(),
            L"About Shake to Find Cursor",
            MB_OK | MB_ICONINFORMATION);
    };
    trayCallbacks.onExit = [&]() {
        app.requestShutdown();
    };

    app.setCustomMessageHandler(
        [&](UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult) -> bool {
            return tray.handleWindowMessage(msg, wParam, lParam, outResult);
        });

    if (!tray.initialize(app.messageWindowHandle(), std::move(trayCallbacks),
                         settings.enabled, settings.launchAtStartup)) {
        shakecursor::diagnostics::Logger::warn("Tray icon failed to initialize; continuing");
    }

    const int exitCode = app.run();

    // Strict Phase 5/6 shutdown order:
    // overlay hidden -> cursor restored -> detector detached -> tray removed -> windows destroyed.
    settingsWindow.destroy();
    app.mouseInput().removeObserver(&detector);
    overlay.hide();
    cursorVisibility.recoverIfNecessary();
    cursorVisibility.shutdown();
    tray.shutdown();
    overlay.shutdown();
    return exitCode;
}
