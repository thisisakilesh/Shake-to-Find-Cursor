#include "core/Application.h"
#include "detection/ShakeDetector.h"
#include "diagnostics/Logger.h"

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

struct CliOptions {
    int durationSeconds = 0;  // 0 = until Ctrl+C
    bool verbose = false;
};

CliOptions parseArgs(int argc, char* argv[]) {
    CliOptions opts;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--duration") == 0 && i + 1 < argc) {
            opts.durationSeconds = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--verbose") == 0) {
            opts.verbose = true;
        } else if (std::strcmp(argv[i], "--help") == 0) {
            std::printf("Usage: shake_detector_diag [--duration <sec>] [--verbose]\n");
            std::exit(0);
        }
    }
    return opts;
}

}  // namespace

int main(int argc, char* argv[]) {
    const CliOptions opts = parseArgs(argc, argv);

    shakecursor::core::ApplicationConfig appConfig;
    appConfig.messageWindowClassName = L"ShakeCursor_DetectorDiagWindow";
    appConfig.logLevel = shakecursor::diagnostics::LogLevel::Info;
    appConfig.enableConsoleLogging = true;

    shakecursor::core::Application app(appConfig);
    g_app = &app;
    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    if (!app.initialize()) {
        std::fprintf(stderr, "Failed to initialize Shake Detector diagnostic.\n");
        return 1;
    }

    shakecursor::detection::ShakeDetectorConfig detectorConfig;
    shakecursor::detection::ShakeDetector detector(detectorConfig);

    detector.setShakeCallback([](const shakecursor::detection::DetectionResult& res) {
        std::printf(
            "\n>>> SHAKE DETECTED! confidence=%.3f axis=%.1f deg strokes=%u reversals=%u "
            "peakVel=%.0f cnt/s maxAmp=%.0f cnt pathEff=%.2f bins=%u\n"
            "    breakdown: rev=%.2f vel=%.2f amp=%.2f axis=%.2f eff=%.2f temp=%.2f\n",
            res.confidence,
            res.axisAngleDeg,
            res.strokeCount,
            res.reversalCount,
            res.peakVelocity,
            res.maxStrokeAmplitude,
            res.pathEfficiency,
            res.binCount,
            res.breakdown.reversalScore,
            res.breakdown.velocityScore,
            res.breakdown.amplitudeScore,
            res.breakdown.axisConsistencyScore,
            res.breakdown.pathEfficiencyScore,
            res.breakdown.temporalScore);
        std::fflush(stdout);
    });

    if (opts.verbose) {
        detector.setStateTransitionCallback(
            [](shakecursor::detection::DetectorState from,
               shakecursor::detection::DetectorState to,
               std::uint64_t ts) {
                std::printf("[state] %s -> %s (t=%.3f s)\n",
                            shakecursor::detection::toString(from),
                            shakecursor::detection::toString(to),
                            static_cast<double>(ts) / 1e9);
                std::fflush(stdout);
            });
    }

    app.mouseInput().addObserver(&detector);

    std::printf("Shake Detector diagnostic ready.\n");
    std::printf("Config: bin=%.1fms window=%.0fms minAmp=%.0f minVel=%.0f "
                "minStrokes=%u minRev=%u thresh=%.2f cooldown=%.0fms btnGuard=%s\n",
                static_cast<double>(detectorConfig.microBinDurationNs) / 1e6,
                static_cast<double>(detectorConfig.analysisWindowDurationNs) / 1e6,
                detectorConfig.minimumStrokeAmplitude,
                detectorConfig.minimumVelocity,
                detectorConfig.minimumStrokeCount,
                detectorConfig.minimumReversalCount,
                detectorConfig.activationThreshold,
                static_cast<double>(detectorConfig.cooldownDurationNs) / 1e6,
                detectorConfig.ignoreWhileMouseButtonDown ? "true" : "false");
    if (opts.durationSeconds > 0) {
        std::printf("Listening for %d second(s)... Shake the mouse to test!\n", opts.durationSeconds);
    } else {
        std::printf("Listening... Shake the mouse to test! Press Ctrl+C to exit.\n");
    }
    std::fflush(stdout);

    HANDLE stopThread = nullptr;
    if (opts.durationSeconds > 0) {
        const auto ms = static_cast<std::uintptr_t>(opts.durationSeconds) * 1000u;
        stopThread = CreateThread(nullptr, 0, autoStopThreadProc, reinterpret_cast<LPVOID>(ms), 0, nullptr);
    }

    const int exitCode = app.run();

    if (stopThread != nullptr) {
        WaitForSingleObject(stopThread, 2000);
        CloseHandle(stopThread);
    }

    const auto& ds = detector.stats();
    const auto& rs = app.trackerStats();
    std::printf("\n--- Shake Detector Diagnostic Summary ---\n");
    std::printf("WM_INPUT messages        : %llu\n", static_cast<unsigned long long>(rs.wmInputMessages));
    std::printf("Events processed         : %llu\n", static_cast<unsigned long long>(ds.eventsProcessed));
    std::printf("Ignored (button down)    : %llu\n", static_cast<unsigned long long>(ds.eventsIgnoredButtonDown));
    std::printf("Ignored (absolute)       : %llu\n", static_cast<unsigned long long>(ds.eventsIgnoredAbsolute));
    std::printf("Ignored (invalid time)   : %llu\n", static_cast<unsigned long long>(ds.eventsIgnoredInvalidTime));
    std::printf("State transitions        : %llu\n", static_cast<unsigned long long>(ds.stateTransitions));
    std::printf("Max confidence observed  : %.3f\n", ds.maxConfidenceObserved);
    std::printf("Peak velocity observed   : %.0f cnt/s\n", ds.peakVelocityObserved);
    std::printf("Total shakes detected    : %llu\n", static_cast<unsigned long long>(ds.totalDetections));

    SetConsoleCtrlHandler(consoleCtrlHandler, FALSE);
    g_app = nullptr;
    return exitCode;
}
