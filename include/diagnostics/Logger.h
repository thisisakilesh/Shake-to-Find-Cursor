#pragma once

#include <string_view>

namespace shakecursor::diagnostics {

enum class LogLevel {
    Error = 0,
    Warn  = 1,
    Info  = 2,
    Debug = 3,
};

/// Lightweight, thread-safe, zero-allocation-friendly diagnostic logger.
///
/// In Release builds, Debug-level messages are compiled out unless explicitly
/// enabled at runtime via `setMinimumLevel(LogLevel::Debug)` for diagnostics.
class Logger {
public:
    static void setMinimumLevel(LogLevel level) noexcept;
    static LogLevel minimumLevel() noexcept;

    static void setConsoleOutputEnabled(bool enabled) noexcept;
    static bool consoleOutputEnabled() noexcept;

    static void log(LogLevel level, std::string_view message) noexcept;

    static void error(std::string_view message) noexcept { log(LogLevel::Error, message); }
    static void warn(std::string_view message) noexcept  { log(LogLevel::Warn, message); }
    static void info(std::string_view message) noexcept  { log(LogLevel::Info, message); }
    static void debug(std::string_view message) noexcept { log(LogLevel::Debug, message); }

    /// Formats a Win32 GetLastError() code alongside context.
    static void logWin32Error(std::string_view context, unsigned long errorCode) noexcept;
};

}  // namespace shakecursor::diagnostics
