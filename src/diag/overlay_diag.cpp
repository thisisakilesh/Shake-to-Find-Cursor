#include "core/Application.h"
#include "detection/ShakeDetector.h"
#include "diagnostics/Logger.h"
#include "platform/windows/MagnificationCursorVisibility.h"
#include "rendering/CursorOverlayRenderer.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

shakecursor::core::Application* g_app = nullptr;

BOOL WINAPI consoleCtrlHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_BREAK_EVENT ||
        ctrlType == CTRL_CLOSE_EVENT) {
        if (g_app != nullptr) {
            g_app->requestShutdown();
        }
        return TRUE;
    }
    return FALSE;
}

DWORD WINAPI autoStopThreadProc(LPVOID param) {
    const DWORD ms = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(param));
    Sleep(ms);
    if (g_app != nullptr) {
        g_app->requestShutdown();
    }
    return 0;
}

void printDiagnostics(const shakecursor::rendering::OverlayDiagnostics& d) {
    std::printf("Cursor Overlay Diagnostic\n");
    std::printf("-------------------------\n");
    std::printf("Overlay: %s\n", d.initialized ? "initialized" : "failed");
    std::printf("D3D11: %s%s\n", d.d3d11Ready ? "OK" : "FAIL", d.warpFallback ? " (WARP fallback)" : "");
    std::printf("DXGI: %s\n", d.dxgiReady ? "OK" : "FAIL");
    std::printf("Direct2D: %s\n", d.direct2DReady ? "OK" : "FAIL");
    std::printf("DirectComposition: %s\n", d.directCompositionReady ? "OK" : "FAIL");
    std::printf("DPI awareness: PerMonitorV2\n");
    std::printf("Virtual screen:\n");
    std::printf("  X: %d\n", d.virtualX);
    std::printf("  Y: %d\n", d.virtualY);
    std::printf("  Width: %d\n", d.virtualWidth);
    std::printf("  Height: %d\n", d.virtualHeight);
    std::printf("Animation:\n");
    std::printf("  State: %s\n", shakecursor::rendering::toString(d.state));
    std::printf("  Scale: %.2f\n", d.scale);
    std::printf("  Opacity: %.2f\n", d.opacity);
    std::printf("  Cursor X: %d\n", d.cursorX);
    std::printf("  Cursor Y: %d\n", d.cursorY);
    std::printf("  Frames rendered: %llu\n", static_cast<unsigned long long>(d.framesRendered));
    std::printf("  Device recoveries: %llu\n", static_cast<unsigned long long>(d.deviceRecoveries));
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char* argv[]) {
    int durationSeconds = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--duration") == 0 && i + 1 < argc) {
            durationSeconds = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--help") == 0) {
            std::printf("Usage: overlay_diag [--duration <sec>]\n");
            return 0;
        }
    }

    shakecursor::core::ApplicationConfig appConfig;
    appConfig.messageWindowClassName = L"ShakeCursor_OverlayDiagWindow";
    appConfig.logLevel = shakecursor::diagnostics::LogLevel::Info;
    appConfig.enableConsoleLogging = true;

    shakecursor::core::Application app(appConfig);
    g_app = &app;
    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    if (!app.initialize()) {
        std::fprintf(stderr, "Failed to initialize Application.\n");
        return 1;
    }

    shakecursor::rendering::CursorOverlayRenderer overlay;
    if (!overlay.initialize()) {
        std::fprintf(stderr, "Failed to initialize CursorOverlayRenderer.\n");
        return 1;
    }
    app.setOverlayRenderer(&overlay);

    shakecursor::platform::windows::MagnificationCursorVisibility cursorVisibility;
    const bool visibilityReady = cursorVisibility.initialize();
    if (visibilityReady) {
        app.setCursorVisibilityController(&cursorVisibility);
    }

    printDiagnostics(overlay.diagnostics());
    std::printf("Cursor visibility suppression: %s\n",
                visibilityReady ? "OK (Magnification API / MagShowSystemCursor)" : "UNAVAILABLE (fallback: visible real cursor)");
    std::fflush(stdout);

    shakecursor::detection::ShakeDetector detector;
    detector.setShakeCallback([&app](const shakecursor::detection::DetectionResult& result) {
        std::printf(">>> SHAKE DETECTED (confidence=%.3f) -> showing/refreshing overlay\n",
                    result.confidence);
        std::fflush(stdout);
        app.notifyOverlayTriggered(result.timestampNs);
    });
    app.mouseInput().addObserver(&detector);

    if (durationSeconds > 0) {
        std::printf("\nListening for %d second(s)... Shake the mouse to see the overlay!\n",
                    durationSeconds);
    } else {
        std::printf("\nListening... Shake the mouse to see the overlay! Press Ctrl+C to exit.\n");
    }
    std::fflush(stdout);

    HANDLE stopThread = nullptr;
    if (durationSeconds > 0) {
        const auto ms = static_cast<std::uintptr_t>(durationSeconds) * 1000u;
        stopThread = CreateThread(nullptr, 0, autoStopThreadProc, reinterpret_cast<LPVOID>(ms), 0, nullptr);
    }

    const int exitCode = app.run();

    if (stopThread != nullptr) {
        WaitForSingleObject(stopThread, 2000);
        CloseHandle(stopThread);
    }

    const auto vs = cursorVisibility.stats();
    std::printf("\n--- Overlay Final Diagnostics ---\n");
    printDiagnostics(overlay.diagnostics());
    std::printf("Cursor visibility state: %s\n",
                shakecursor::platform::toString(cursorVisibility.state()));
    std::printf("Suppression acquired   : %llu (failures: %llu)\n",
                static_cast<unsigned long long>(vs.suppressedCount),
                static_cast<unsigned long long>(vs.suppressFailures));
    std::printf("Suppression restored   : %llu (failures: %llu)\n",
                static_cast<unsigned long long>(vs.restoredCount),
                static_cast<unsigned long long>(vs.restoreFailures));
    std::printf("Total shakes detected  : %llu\n",
                static_cast<unsigned long long>(detector.stats().totalDetections));

    app.mouseInput().removeObserver(&detector);
    cursorVisibility.shutdown();
    overlay.shutdown();
    SetConsoleCtrlHandler(consoleCtrlHandler, FALSE);
    g_app = nullptr;
    return exitCode;
}
