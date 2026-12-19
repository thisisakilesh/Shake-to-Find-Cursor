#include "platform/windows/SingleInstanceGuard.h"

#include "diagnostics/Logger.h"

#include <windows.h>

namespace shakecursor::platform::windows {

SingleInstanceGuard::SingleInstanceGuard(const wchar_t* mutexName) {
    if (mutexName == nullptr || mutexName[0] == L'\0') {
        m_isPrimary = true;
        return;
    }

    HANDLE h = CreateMutexW(nullptr, TRUE, mutexName);
    if (h == nullptr) {
        diagnostics::Logger::logWin32Error("CreateMutexW failed", GetLastError());
        m_isPrimary = false;
        return;
    }

    m_handle = h;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        diagnostics::Logger::info("Another instance of Shake to Find Cursor is already running");
        m_isPrimary = false;
        CloseHandle(h);
        m_handle = nullptr;
    } else {
        m_isPrimary = true;
    }
}

SingleInstanceGuard::~SingleInstanceGuard() {
    if (m_handle != nullptr) {
        ReleaseMutex(static_cast<HANDLE>(m_handle));
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
}

}  // namespace shakecursor::platform::windows
