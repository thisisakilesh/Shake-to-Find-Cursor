#pragma once

#include "diagnostics/Logger.h"

namespace shakecursor::core {

/// Configuration for the Phase 2 native Windows foundation.
struct ApplicationConfig {
    /// Window class name for the hidden Raw Input message-only window.
    const wchar_t* messageWindowClassName = L"ShakeCursor_MessageWindow";

    /// Initial logging verbosity. Defaults to Info in Debug, Warn in Release.
#ifdef NDEBUG
    diagnostics::LogLevel logLevel = diagnostics::LogLevel::Warn;
#else
    diagnostics::LogLevel logLevel = diagnostics::LogLevel::Info;
#endif

    /// Mirror logs to stderr (useful for console diagnostic binaries).
    bool enableConsoleLogging = false;
};

}  // namespace shakecursor::core
