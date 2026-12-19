#include "core/Application.h"
#include "diagnostics/Logger.h"
#include "input/IMouseInput.h"
#include "platform/windows/MonotonicClock.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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

class DiagnosticObserver final : public shakecursor::input::IMouseInputObserver {
public:
    explicit DiagnosticObserver(std::uint64_t printLimit)
        : m_printLimit(printLimit),
          m_startNs(shakecursor::platform::windows::MonotonicClock::nowNanoseconds()) {}

    void onMouseMovement(const shakecursor::input::MouseMovementEvent& event) override {
        ++m_totalEvents;
        if (event.absolute) {
            ++m_absEvents;
        }
        if (m_prevTimestampNs != 0 && event.timestampNs > m_prevTimestampNs) {
            const std::uint64_t dtNs = event.timestampNs - m_prevTimestampNs;
            if (dtNs < m_minIntervalNs) {
                m_minIntervalNs = dtNs;
            }
        }
        m_prevTimestampNs = event.timestampNs;

        if (m_printLimit == 0 || m_totalEvents <= m_printLimit) {
            const double relMs = static_cast<double>(event.timestampNs - m_startNs) / 1e6;
            std::printf(
                "MouseMovementEvent: dx=%d dy=%d t=%.3fms absolute=%s virtualDesktop=%s buttons=0x%02X\n",
                event.deltaX,
                event.deltaY,
                relMs,
                event.absolute ? "true" : "false",
                event.virtualDesktop ? "true" : "false",
                static_cast<unsigned>(event.buttonState));
            std::fflush(stdout);
        }
    }

    std::uint64_t totalEvents() const noexcept { return m_totalEvents; }
    std::uint64_t absEvents() const noexcept { return m_absEvents; }
    std::uint64_t minIntervalNs() const noexcept {
        return m_minIntervalNs == UINT64_MAX ? 0 : m_minIntervalNs;
    }

private:
    std::uint64_t m_printLimit = 50;
    std::uint64_t m_startNs = 0;
    std::uint64_t m_prevTimestampNs = 0;
    std::uint64_t m_minIntervalNs = UINT64_MAX;
    std::uint64_t m_totalEvents = 0;
    std::uint64_t m_absEvents = 0;
};

struct CliOptions {
    int durationSeconds = 0;         // 0 = run until Ctrl+C
    std::uint64_t printLimit = 50;   // 0 = unlimited
};

CliOptions parseArgs(int argc, char* argv[]) {
    CliOptions opts;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--duration") == 0 && i + 1 < argc) {
            opts.durationSeconds = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--limit") == 0 && i + 1 < argc) {
            opts.printLimit = static_cast<std::uint64_t>(std::strtoull(argv[++i], nullptr, 10));
        } else if (std::strcmp(argv[i], "--help") == 0) {
            std::printf("Usage: raw_input_diag [--duration <sec>] [--limit <events>]\n");
            std::exit(0);
        }
    }
    return opts;
}

DWORD WINAPI autoStopThreadProc(LPVOID param) {
    const DWORD ms = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(param));
    Sleep(ms);
    if (g_app != nullptr) {
        g_app->requestShutdown();
    }
    return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
    const CliOptions opts = parseArgs(argc, argv);

    shakecursor::core::ApplicationConfig config;
    config.messageWindowClassName = L"ShakeCursor_RawInputDiagWindow";
    config.logLevel = shakecursor::diagnostics::LogLevel::Info;
    config.enableConsoleLogging = true;

    shakecursor::core::Application app(config);
    g_app = &app;
    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    if (!app.initialize()) {
        std::fprintf(stderr, "Failed to initialize Raw Input diagnostic application.\n");
        return 1;
    }

    DiagnosticObserver observer(opts.printLimit);
    app.mouseInput().addObserver(&observer);

    std::printf("Raw Input registration succeeded.\n");
    if (opts.durationSeconds > 0) {
        std::printf("Listening for %d second(s)... Move the mouse to verify events.\n",
                    opts.durationSeconds);
    } else {
        std::printf("Listening... Move the mouse to verify events. Press Ctrl+C to exit.\n");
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

    const auto& stats = app.trackerStats();
    std::printf("\n--- Raw Input Diagnostic Summary ---\n");
    std::printf("WM_INPUT messages      : %llu\n", static_cast<unsigned long long>(stats.wmInputMessages));
    std::printf("Parsed mouse events    : %llu\n", static_cast<unsigned long long>(stats.parsedMouseEvents));
    std::printf("Delivered events       : %llu\n", static_cast<unsigned long long>(observer.totalEvents()));
    std::printf("Absolute events        : %llu\n", static_cast<unsigned long long>(stats.absoluteEvents));
    std::printf("Virtual desktop events : %llu\n", static_cast<unsigned long long>(stats.virtualDesktopEvents));
    std::printf("Zero-delta events      : %llu\n", static_cast<unsigned long long>(stats.zeroDeltaEvents));
    std::printf("Parse errors           : %llu\n", static_cast<unsigned long long>(stats.parseErrors));
    std::printf("Non-mouse packets      : %llu\n", static_cast<unsigned long long>(stats.nonMousePackets));
    if (observer.minIntervalNs() > 0) {
        std::printf("Min event interval     : %.3f ms\n",
                    static_cast<double>(observer.minIntervalNs()) / 1e6);
    }

    SetConsoleCtrlHandler(consoleCtrlHandler, FALSE);
    g_app = nullptr;
    return exitCode;
}
