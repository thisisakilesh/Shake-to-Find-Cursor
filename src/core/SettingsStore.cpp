#include "core/SettingsStore.h"

#include "diagnostics/Logger.h"

#include <windows.h>

#include <vector>

namespace shakecursor::core {
namespace {

bool ensureParentDirectory(const std::wstring& filePath) noexcept {
    const std::size_t slash = filePath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return true;
    }
    const std::wstring dir = filePath.substr(0, slash);
    if (CreateDirectoryW(dir.c_str(), nullptr)) {
        return true;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool readFileUtf8(const std::wstring& path, std::string& out, bool& existed) {
    existed = false;
    HANDLE hFile = CreateFileW(
        path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        const DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return false;
        }
        existed = true;
        diagnostics::Logger::logWin32Error("Failed to open config file", err);
        return false;
    }

    existed = true;
    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart < 0 ||
        fileSize.QuadPart > 64 * 1024) {
        CloseHandle(hFile);
        diagnostics::Logger::warn("Config file size invalid or exceeds 64 KB; using defaults");
        return false;
    }

    out.resize(static_cast<std::size_t>(fileSize.QuadPart));
    if (!out.empty()) {
        DWORD bytesRead = 0;
        if (!ReadFile(hFile, out.data(), static_cast<DWORD>(out.size()), &bytesRead, nullptr) ||
            bytesRead != static_cast<DWORD>(out.size())) {
            CloseHandle(hFile);
            diagnostics::Logger::warn("Config file read incomplete; using defaults");
            return false;
        }
    }

    CloseHandle(hFile);
    return true;
}

}  // namespace

std::wstring SettingsStore::defaultConfigPath() {
    wchar_t localAppData[MAX_PATH]{};
    const DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return L"config.json";
    }
    return std::wstring(localAppData, len) + L"\\ShakeToFindCursor\\config.json";
}

SettingsLoadResult SettingsStore::load(const std::wstring& path) {
    SettingsLoadResult result;
    result.path = path;
    result.settings = UserSettings::defaults();

    std::string raw;
    if (!readFileUtf8(path, raw, result.fileExisted)) {
        if (!result.fileExisted) {
            diagnostics::Logger::info("Configuration file missing; using defaults");
        } else {
            diagnostics::Logger::warn("Configuration unreadable; recovering with defaults");
            result.repaired = true;
        }
        return result;
    }

    std::vector<std::string> warnings;
    const bool parsedOk = UserSettings::parseJson(raw, result.settings, warnings);
    for (const auto& w : warnings) {
        diagnostics::Logger::warn(w);
    }

    if (!parsedOk || !warnings.empty()) {
        result.repaired = true;
        diagnostics::Logger::warn("Configuration repaired with safe defaults");
    } else {
        diagnostics::Logger::info("Configuration loaded successfully");
    }

    return result;
}

bool SettingsStore::saveAtomic(const UserSettings& settings, const std::wstring& path) {
    if (path.empty()) {
        return false;
    }
    if (!ensureParentDirectory(path)) {
        diagnostics::Logger::logWin32Error("Failed to create config directory", GetLastError());
        return false;
    }

    UserSettings validated = settings;
    std::vector<std::string> warnings;
    UserSettings::validateAndRepair(validated, warnings);
    for (const auto& w : warnings) {
        diagnostics::Logger::warn(w);
    }

    const std::string payload = UserSettings::serializeJson(validated);
    const std::wstring tempPath = path + L".tmp";

    HANDLE hTemp = CreateFileW(
        tempPath.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hTemp == INVALID_HANDLE_VALUE) {
        diagnostics::Logger::logWin32Error("Failed to create temporary config file", GetLastError());
        return false;
    }

    DWORD bytesWritten = 0;
    const BOOL writeOk = WriteFile(
        hTemp, payload.data(), static_cast<DWORD>(payload.size()), &bytesWritten, nullptr);
    const BOOL flushOk = writeOk && FlushFileBuffers(hTemp);
    CloseHandle(hTemp);

    if (!writeOk || !flushOk || bytesWritten != static_cast<DWORD>(payload.size())) {
        DeleteFileW(tempPath.c_str());
        diagnostics::Logger::error("Failed writing/flushing temporary config file; existing config preserved");
        return false;
    }

    if (!MoveFileExW(tempPath.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const DWORD err = GetLastError();
        DeleteFileW(tempPath.c_str());
        diagnostics::Logger::logWin32Error("Atomic config replace failed; existing config preserved", err);
        return false;
    }

    diagnostics::Logger::info("Configuration saved atomically");
    return true;
}

}  // namespace shakecursor::core
