#include "ui/SettingsWindow.h"

#include "diagnostics/Logger.h"

#include <windows.h>
#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace shakecursor::ui {
namespace {

constexpr const wchar_t* kSettingsClassName = L"ShakeCursor_SettingsWindow";

constexpr int kIdApply = 1001;
constexpr int kIdReset = 1002;
constexpr int kIdClose = 1003;

// Sensitivity slider maps [0..100] -> activationThreshold [0.95..0.50]
int thresholdToSensitivity(double threshold) noexcept {
    const double t = (0.95 - threshold) / (0.95 - 0.50);
    return std::clamp(static_cast<int>(std::lround(t * 100.0)), 0, 100);
}

double sensitivityToThreshold(int slider) noexcept {
    const double s = std::clamp(slider, 0, 100) / 100.0;
    return 0.95 - s * (0.95 - 0.50);
}

int readEditInt(HWND edit, int fallback) noexcept {
    wchar_t buf[32]{};
    GetWindowTextW(edit, buf, 32);
    wchar_t* end = nullptr;
    const long val = wcstol(buf, &end, 10);
    if (end == buf) {
        return fallback;
    }
    return static_cast<int>(val);
}

void setEditInt(HWND edit, double value) noexcept {
    wchar_t buf[32]{};
    swprintf_s(buf, L"%d", static_cast<int>(std::lround(value)));
    SetWindowTextW(edit, buf);
}

LRESULT CALLBACK settingsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
    SettingsWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        if (cs != nullptr) {
            self = static_cast<SettingsWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
    } else {
        self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self != nullptr) {
        return static_cast<LRESULT>(
            self->handleMessage(hwnd, msg, static_cast<unsigned long long>(wParam),
                                static_cast<long long>(lParam)));
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

SettingsWindow::~SettingsWindow() {
    destroy();
}

void SettingsWindow::show(const core::UserSettings& current, SettingsChangedCallback onChanged) {
    m_current = current;
    m_onChanged = std::move(onChanged);

    if (m_hwnd != nullptr) {
        applyToControls(m_current);
        ShowWindow(m_hwnd, SW_SHOW);
        SetForegroundWindow(m_hwnd);
        return;
    }

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &settingsWndProc;
    wc.hInstance = hInst;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kSettingsClassName;

    if (!RegisterClassExW(&wc)) {
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            diagnostics::Logger::logWin32Error("Settings RegisterClassExW failed", GetLastError());
            return;
        }
    } else {
        m_classRegistered = true;
    }

    const int width = 420;
    const int height = 470;
    m_hwnd = CreateWindowExW(
        0,
        kSettingsClassName,
        L"Shake to Find Cursor — Settings",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, width, height,
        nullptr, nullptr, hInst, this);

    if (m_hwnd == nullptr) {
        diagnostics::Logger::logWin32Error("Settings CreateWindowExW failed", GetLastError());
        return;
    }

    applyToControls(m_current);
    ShowWindow(m_hwnd, SW_SHOW);
    SetForegroundWindow(m_hwnd);
}

void SettingsWindow::sync(const core::UserSettings& current) noexcept {
    m_current = current;
    if (m_hwnd != nullptr) {
        applyToControls(m_current);
    }
}

void SettingsWindow::destroy() noexcept {
    if (m_hwnd != nullptr) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    if (m_font != nullptr) {
        DeleteObject(static_cast<HGDIOBJ>(m_font));
        m_font = nullptr;
    }
    if (m_classRegistered) {
        UnregisterClassW(kSettingsClassName, GetModuleHandleW(nullptr));
        m_classRegistered = false;
    }
}

void SettingsWindow::createControls(HWND hwnd) noexcept {
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    HFONT font = CreateFontW(
        -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    m_font = font;

    auto setFont = [font](HWND h) {
        if (h != nullptr && font != nullptr) {
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
    };

    auto makeLabel = [&](const wchar_t* text, int x, int y, int w, int h) -> HWND {
        HWND lbl = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
                                   x, y, w, h, hwnd, nullptr, hInst, nullptr);
        setFont(lbl);
        return lbl;
    };

    auto makeCheck = [&](const wchar_t* text, int x, int y, int w, int h) -> HWND {
        HWND chk = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                   x, y, w, h, hwnd, nullptr, hInst, nullptr);
        setFont(chk);
        return chk;
    };

    auto makeTrack = [&](int x, int y, int w, int h, int minV, int maxV) -> HWND {
        HWND trk = CreateWindowExW(0, TRACKBAR_CLASSW, L"", WS_CHILD | WS_VISIBLE | TBS_HORZ,
                                   x, y, w, h, hwnd, nullptr, hInst, nullptr);
        SendMessageW(trk, TBM_SETRANGE, TRUE, MAKELPARAM(minV, maxV));
        return trk;
    };

    auto makeEdit = [&](int x, int y, int w, int h) -> HWND {
        HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                  WS_CHILD | WS_VISIBLE | ES_NUMBER,
                                  x, y, w, h, hwnd, nullptr, hInst, nullptr);
        setFont(ed);
        return ed;
    };

    auto makeBtn = [&](const wchar_t* text, int id, int x, int y, int w, int h) -> HWND {
        HWND btn = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                   x, y, w, h, hwnd,
                                   reinterpret_cast<HMENU>(static_cast<std::intptr_t>(id)),
                                   hInst, nullptr);
        setFont(btn);
        return btn;
    };

    int y = 16;
    makeLabel(L"General", 20, y, 200, 20);
    y += 24;
    m_chkEnabled = makeCheck(L"Enable Shake to Find Cursor", 24, y, 280, 22);
    y += 26;
    m_chkStartup = makeCheck(L"Launch at Windows startup", 24, y, 280, 22);

    y += 38;
    makeLabel(L"Detection", 20, y, 200, 20);
    y += 24;
    makeLabel(L"Sensitivity:", 24, y, 100, 20);
    m_lblSensitivity = makeLabel(L"", 310, y, 80, 20);
    m_trkSensitivity = makeTrack(125, y - 2, 180, 26, 0, 100);

    y += 34;
    makeLabel(L"Cooldown (ms):", 24, y, 100, 20);
    m_lblCooldown = makeLabel(L"", 310, y, 80, 20);
    m_trkCooldown = makeTrack(125, y - 2, 180, 26, 100, 1500);

    y += 34;
    m_chkButtonGuard = makeCheck(L"Ignore while mouse button is held", 24, y, 300, 22);

    y += 38;
    makeLabel(L"Animation", 20, y, 200, 20);
    y += 24;
    makeLabel(L"Cursor Size:", 24, y, 100, 20);
    m_lblScale = makeLabel(L"", 310, y, 80, 20);
    m_trkScale = makeTrack(125, y - 2, 180, 26, 15, 60);  // 1.5x .. 6.0x

    y += 36;
    makeLabel(L"Appear (ms):", 24, y + 3, 100, 20);
    m_editAppear = makeEdit(130, y, 70, 24);
    makeLabel(L"Hold (ms):", 215, y + 3, 80, 20);
    m_editHold = makeEdit(300, y, 70, 24);

    y += 32;
    makeLabel(L"Disappear (ms):", 24, y + 3, 105, 20);
    m_editDisappear = makeEdit(130, y, 70, 24);

    y += 46;
    makeBtn(L"Apply", kIdApply, 120, y, 85, 28);
    makeBtn(L"Reset", kIdReset, 212, y, 85, 28);
    makeBtn(L"Close", kIdClose, 304, y, 85, 28);
}

void SettingsWindow::applyToControls(const core::UserSettings& s) noexcept {
    if (m_hwnd == nullptr) {
        return;
    }
    SendMessageW(m_chkEnabled, BM_SETCHECK, s.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(m_chkStartup, BM_SETCHECK, s.launchAtStartup ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(m_chkButtonGuard, BM_SETCHECK,
                 s.ignoreWhileMouseButtonDown ? BST_CHECKED : BST_UNCHECKED, 0);

    SendMessageW(m_trkSensitivity, TBM_SETPOS, TRUE, thresholdToSensitivity(s.activationThreshold));
    SendMessageW(m_trkCooldown, TBM_SETPOS, TRUE, static_cast<LPARAM>(std::lround(s.cooldownMs)));
    SendMessageW(m_trkScale, TBM_SETPOS, TRUE, static_cast<LPARAM>(std::lround(s.targetScale * 10.0)));

    setEditInt(m_editAppear, s.appearDurationMs);
    setEditInt(m_editHold, s.holdDurationMs);
    setEditInt(m_editDisappear, s.disappearDurationMs);
    updateLabels();
}

void SettingsWindow::updateLabels() noexcept {
    wchar_t buf[32]{};
    const int sens = static_cast<int>(SendMessageW(m_trkSensitivity, TBM_GETPOS, 0, 0));
    swprintf_s(buf, L"%d%%", sens);
    SetWindowTextW(m_lblSensitivity, buf);

    const int cd = static_cast<int>(SendMessageW(m_trkCooldown, TBM_GETPOS, 0, 0));
    swprintf_s(buf, L"%d ms", cd);
    SetWindowTextW(m_lblCooldown, buf);

    const int sc = static_cast<int>(SendMessageW(m_trkScale, TBM_GETPOS, 0, 0));
    swprintf_s(buf, L"%.1fx", static_cast<double>(sc) / 10.0);
    SetWindowTextW(m_lblScale, buf);
}

core::UserSettings SettingsWindow::readFromControls() const noexcept {
    core::UserSettings s = m_current;
    s.enabled = (SendMessageW(m_chkEnabled, BM_GETCHECK, 0, 0) == BST_CHECKED);
    s.launchAtStartup = (SendMessageW(m_chkStartup, BM_GETCHECK, 0, 0) == BST_CHECKED);
    s.ignoreWhileMouseButtonDown =
        (SendMessageW(m_chkButtonGuard, BM_GETCHECK, 0, 0) == BST_CHECKED);

    const int sens = static_cast<int>(SendMessageW(m_trkSensitivity, TBM_GETPOS, 0, 0));
    s.activationThreshold = sensitivityToThreshold(sens);
    s.deactivationThreshold = std::min(0.40, s.activationThreshold - 0.10);
    s.cooldownMs = static_cast<double>(SendMessageW(m_trkCooldown, TBM_GETPOS, 0, 0));
    s.targetScale = static_cast<double>(SendMessageW(m_trkScale, TBM_GETPOS, 0, 0)) / 10.0;

    s.appearDurationMs = static_cast<double>(readEditInt(m_editAppear, static_cast<int>(s.appearDurationMs)));
    s.holdDurationMs = static_cast<double>(readEditInt(m_editHold, static_cast<int>(s.holdDurationMs)));
    s.disappearDurationMs = static_cast<double>(readEditInt(m_editDisappear, static_cast<int>(s.disappearDurationMs)));

    std::vector<std::string> warnings;
    core::UserSettings::validateAndRepair(s, warnings);
    return s;
}

long long SettingsWindow::handleMessage(HWND hwnd, unsigned int msg,
                                        unsigned long long wParam, long long lParam) noexcept {
    try {
        switch (msg) {
            case WM_CREATE:
                createControls(hwnd);
                return 0;

            case WM_HSCROLL:
                updateLabels();
                return 0;

            case WM_COMMAND: {
                const int id = LOWORD(wParam);
                if (id == kIdApply) {
                    m_current = readFromControls();
                    applyToControls(m_current);
                    if (m_onChanged) {
                        m_onChanged(m_current);
                    }
                    return 0;
                }
                if (id == kIdReset) {
                    m_current = core::UserSettings::defaults();
                    applyToControls(m_current);
                    if (m_onChanged) {
                        m_onChanged(m_current);
                    }
                    return 0;
                }
                if (id == kIdClose) {
                    ShowWindow(hwnd, SW_HIDE);
                    return 0;
                }
                break;
            }

            case WM_CLOSE:
                // Hide instead of destroying/exiting the background tray utility.
                ShowWindow(hwnd, SW_HIDE);
                return 0;

            case WM_DESTROY:
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                m_hwnd = nullptr;
                return 0;

            default:
                break;
        }
    } catch (...) {
        diagnostics::Logger::error("Exception suppressed inside SettingsWindow");
    }

    return static_cast<long long>(DefWindowProcW(hwnd, msg, static_cast<WPARAM>(wParam),
                                                 static_cast<LPARAM>(lParam)));
}

}  // namespace shakecursor::ui
