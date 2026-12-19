#include "diagnostics/Logger.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>

namespace shakecursor::diagnostics {
namespace {

std::atomic<int> g_minLevel{
#ifdef NDEBUG
    static_cast<int>(LogLevel::Warn)
#else
    static_cast<int>(LogLevel::Info)
#endif
};

std::atomic<bool> g_consoleEnabled{false};

const char* levelLabel(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Error: return "ERROR";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Debug: return "DEBUG";
    }
    return "INFO";
}

}  // namespace

void Logger::setMinimumLevel(LogLevel level) noexcept {
    g_minLevel.store(static_cast<int>(level), std::memory_order_relaxed);
}

LogLevel Logger::minimumLevel() noexcept {
    return static_cast<LogLevel>(g_minLevel.load(std::memory_order_relaxed));
}

void Logger::setConsoleOutputEnabled(bool enabled) noexcept {
    g_consoleEnabled.store(enabled, std::memory_order_relaxed);
}

bool Logger::consoleOutputEnabled() noexcept {
    return g_consoleEnabled.load(std::memory_order_relaxed);
}

void Logger::log(LogLevel level, std::string_view message) noexcept {
    if (static_cast<int>(level) > g_minLevel.load(std::memory_order_relaxed)) {
        return;
    }

    try {
        std::string line;
        line.reserve(message.size() + 32);
        line.append("[ShakeCursor][");
        line.append(levelLabel(level));
        line.append("] ");
        line.append(message);
        line.push_back('\n');

        OutputDebugStringA(line.c_str());

        if (g_consoleEnabled.load(std::memory_order_relaxed)) {
            std::fputs(line.c_str(), stderr);
            std::fflush(stderr);
        }
    } catch (...) {
        // Logging must never propagate exceptions into Win32 callbacks.
    }
}

void Logger::logWin32Error(std::string_view context, unsigned long errorCode) noexcept {
    try {
        char* msgBuf = nullptr;
        const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER |
                            FORMAT_MESSAGE_FROM_SYSTEM |
                            FORMAT_MESSAGE_IGNORE_INSERTS;
        const DWORD len = FormatMessageA(
            flags, nullptr, errorCode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&msgBuf), 0, nullptr);

        std::string text;
        text.reserve(context.size() + 96);
        text.append(context);
        text.append(" (Win32 error ");
        text.append(std::to_string(errorCode));
        text.append(")");

        if (len > 0 && msgBuf != nullptr) {
            std::string_view detail(msgBuf, len);
            while (!detail.empty() &&
                   (detail.back() == '\r' || detail.back() == '\n' || detail.back() == ' ')) {
                detail.remove_suffix(1);
            }
            if (!detail.empty()) {
                text.append(": ");
                text.append(detail);
            }
        }
        if (msgBuf != nullptr) {
            LocalFree(msgBuf);
        }

        log(LogLevel::Error, text);
    } catch (...) {
        // Swallow exceptions in diagnostic path.
    }
}

}  // namespace shakecursor::diagnostics
