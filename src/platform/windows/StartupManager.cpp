#include "platform/windows/StartupManager.h"

#include "diagnostics/Logger.h"

#include <windows.h>

namespace shakecursor::platform::windows {
namespace {

constexpr const wchar_t* kRunKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

std::wstring currentExecutablePath() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return {};
    }
    return std::wstring(buffer, len);
}

}  // namespace

std::wstring StartupManager::buildQuotedCommandLine(const std::wstring& executablePath) {
    if (executablePath.empty()) {
        return {};
    }
    if (executablePath.front() == L'"' && executablePath.back() == L'"') {
        return executablePath;
    }
    return L"\"" + executablePath + L"\"";
}

bool StartupManager::isEnabled() noexcept {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
        return false;
    }

    DWORD type = 0;
    DWORD size = 0;
    const LSTATUS status = RegQueryValueExW(hKey, kValueName, nullptr, &type, nullptr, &size);
    RegCloseKey(hKey);
    return status == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > 0;
}

bool StartupManager::setEnabled(bool enabled) noexcept {
    HKEY hKey = nullptr;
    const LSTATUS openStatus = RegOpenKeyExW(
        HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE, &hKey);
    if (openStatus != ERROR_SUCCESS) {
        diagnostics::Logger::logWin32Error("Failed to open HKCU Run key", static_cast<unsigned long>(openStatus));
        return false;
    }

    if (!enabled) {
        const LSTATUS delStatus = RegDeleteValueW(hKey, kValueName);
        RegCloseKey(hKey);
        if (delStatus == ERROR_SUCCESS || delStatus == ERROR_FILE_NOT_FOUND) {
            diagnostics::Logger::info("Startup registration disabled");
            return true;
        }
        diagnostics::Logger::logWin32Error("Failed to remove startup entry", static_cast<unsigned long>(delStatus));
        return false;
    }

    const std::wstring exePath = currentExecutablePath();
    if (exePath.empty()) {
        RegCloseKey(hKey);
        diagnostics::Logger::error("Failed to resolve executable path for startup registration");
        return false;
    }

    const std::wstring cmdLine = buildQuotedCommandLine(exePath);
    const DWORD byteSize = static_cast<DWORD>((cmdLine.size() + 1) * sizeof(wchar_t));
    const LSTATUS setStatus = RegSetValueExW(
        hKey, kValueName, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(cmdLine.c_str()), byteSize);
    RegCloseKey(hKey);

    if (setStatus != ERROR_SUCCESS) {
        diagnostics::Logger::logWin32Error("Failed to write startup entry", static_cast<unsigned long>(setStatus));
        return false;
    }

    diagnostics::Logger::info("Startup registration enabled");
    return true;
}

}  // namespace shakecursor::platform::windows
