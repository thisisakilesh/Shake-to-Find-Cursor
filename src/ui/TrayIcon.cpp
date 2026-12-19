#include "ui/TrayIcon.h"

#include "diagnostics/Logger.h"

#include <windows.h>
#include <shellapi.h>

#include <cstring>

namespace shakecursor::ui {
namespace {

constexpr UINT kTrayIconId = 1;
constexpr UINT kCmdToggleEnabled = 40001;
constexpr UINT kCmdOpenSettings  = 40002;
constexpr UINT kCmdToggleStartup = 40003;
constexpr UINT kCmdAbout         = 40004;
constexpr UINT kCmdExit          = 40005;

}  // namespace

TrayIcon::TrayIcon()
    : m_taskbarCreatedMsg(RegisterWindowMessageW(L"TaskbarCreated")) {}

TrayIcon::~TrayIcon() {
    shutdown();
}

void TrayIcon::createOriginalIcon() noexcept {
    // Programmatically create a crisp 32x32 original circular badge + arrow icon
    // (zero external assets copied from reference repositories).
    constexpr int kSize = 32;
    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kSize;
    bmi.bmiHeader.biHeight = -kSize;  // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP colorBmp = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP maskBmp = CreateBitmap(kSize, kSize, 1, 1, nullptr);

    if (colorBmp != nullptr && maskBmp != nullptr && bits != nullptr) {
        auto* pixels = static_cast<std::uint32_t*>(bits);
        std::memset(pixels, 0, kSize * kSize * sizeof(std::uint32_t));

        // Draw circular accent badge (#1E78DC with subtle bright rim).
        const float cx = 15.5f;
        const float cy = 15.5f;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float dx = static_cast<float>(x) - cx;
                const float dy = static_cast<float>(y) - cy;
                const float r2 = dx * dx + dy * dy;
                if (r2 <= 14.0f * 14.0f) {
                    pixels[y * kSize + x] = (r2 >= 12.2f * 12.2f) ? 0xFF4DA3FFu : 0xFF1E78DCu;
                }
            }
        }

        // Paint simple crisp white arrow silhouette onto the badge.
        HGDIOBJ oldBmp = SelectObject(memDc, colorBmp);
        HBRUSH whiteBrush = CreateSolidBrush(RGB(255, 255, 255));
        HPEN darkPen = CreatePen(PS_SOLID, 1, RGB(20, 24, 30));
        HGDIOBJ oldBrush = SelectObject(memDc, whiteBrush);
        HGDIOBJ oldPen = SelectObject(memDc, darkPen);

        POINT arrow[] = {
            {10, 6},
            {10, 24},
            {15, 20},
            {18, 26},
            {21, 25},
            {18, 19},
            {24, 18},
        };
        Polygon(memDc, arrow, static_cast<int>(sizeof(arrow) / sizeof(arrow[0])));

        SelectObject(memDc, oldPen);
        SelectObject(memDc, oldBrush);
        DeleteObject(darkPen);
        DeleteObject(whiteBrush);
        SelectObject(memDc, oldBmp);

        // Ensure opaque alpha on painted arrow pixels.
        for (int i = 0; i < kSize * kSize; ++i) {
            if ((pixels[i] & 0x00FFFFFFu) != 0 && (pixels[i] & 0xFF000000u) == 0) {
                pixels[i] |= 0xFF000000u;
            }
        }

        ICONINFO ii{};
        ii.fIcon = TRUE;
        ii.hbmMask = maskBmp;
        ii.hbmColor = colorBmp;
        m_icon = CreateIconIndirect(&ii);
    }

    if (colorBmp != nullptr) { DeleteObject(colorBmp); }
    if (maskBmp != nullptr) { DeleteObject(maskBmp); }
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);

    if (m_icon == nullptr) {
        m_icon = LoadIconW(nullptr, IDI_APPLICATION);
    }
}

void TrayIcon::destroyIcon() noexcept {
    if (m_icon != nullptr) {
        DestroyIcon(static_cast<HICON>(m_icon));
        m_icon = nullptr;
    }
}

bool TrayIcon::initialize(HWND ownerWindow, TrayCallbacks callbacks,
                          bool enabled, bool startupEnabled) {
    if (m_initialized) {
        return true;
    }
    if (ownerWindow == nullptr) {
        return false;
    }

    m_hwnd = ownerWindow;
    m_callbacks = std::move(callbacks);
    m_enabled = enabled;
    m_startupEnabled = startupEnabled;

    // Prefer embedded application icon resource (ID 101 from app.rc); fall back
    // to programmatic icon creation if running without resources.
    HICON embedded = static_cast<HICON>(LoadImageW(
        GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(101),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR));
    if (embedded != nullptr) {
        m_icon = embedded;
    } else {
        createOriginalIcon();
    }
    if (!addOrModifyIcon(true)) {
        destroyIcon();
        return false;
    }

    m_initialized = true;
    diagnostics::Logger::info("Tray icon initialized");
    return true;
}

bool TrayIcon::addOrModifyIcon(bool add) noexcept {
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_hwnd;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = kTrayCallbackMessage;
    nid.hIcon = static_cast<HICON>(m_icon);

    const wchar_t* tip = m_enabled
                             ? L"Shake to Find Cursor (Enabled)"
                             : L"Shake to Find Cursor (Disabled)";
    wcscpy_s(nid.szTip, tip);

    const BOOL ok = Shell_NotifyIconW(add ? NIM_ADD : NIM_MODIFY, &nid);
    if (!ok) {
        diagnostics::Logger::logWin32Error(
            add ? "Shell_NotifyIconW(NIM_ADD) failed" : "Shell_NotifyIconW(NIM_MODIFY) failed",
            GetLastError());
        return false;
    }
    return true;
}

void TrayIcon::syncState(bool enabled, bool startupEnabled) noexcept {
    m_enabled = enabled;
    m_startupEnabled = startupEnabled;
    if (m_initialized) {
        addOrModifyIcon(false);
    }
}

void TrayIcon::showContextMenu() noexcept {
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }

    AppendMenuW(menu, MF_STRING | MF_DISABLED | MF_GRAYED, 0, L"Shake to Find Cursor");
    AppendMenuW(menu, MF_STRING | (m_enabled ? MF_CHECKED : MF_UNCHECKED),
                kCmdToggleEnabled, L"Enabled");
    AppendMenuW(menu, MF_STRING, kCmdOpenSettings, L"Settings...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (m_startupEnabled ? MF_CHECKED : MF_UNCHECKED),
                kCmdToggleStartup, L"Launch at startup");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdAbout, L"About");
    AppendMenuW(menu, MF_STRING, kCmdExit, L"Exit");

    POINT pt{};
    GetCursorPos(&pt);

    // Required Win32 pattern so the menu dismisses cleanly on outside clicks.
    SetForegroundWindow(m_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                   pt.x, pt.y, 0, m_hwnd, nullptr);
    PostMessageW(m_hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

bool TrayIcon::handleWindowMessage(UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult) noexcept {
    if (!m_initialized) {
        return false;
    }

    if (m_taskbarCreatedMsg != 0 && msg == m_taskbarCreatedMsg) {
        // Explorer restarted: recreate icon cleanly without duplicates.
        NOTIFYICONDATAW del{};
        del.cbSize = sizeof(del);
        del.hWnd = m_hwnd;
        del.uID = kTrayIconId;
        Shell_NotifyIconW(NIM_DELETE, &del);
        addOrModifyIcon(true);
        diagnostics::Logger::info("Explorer restart handled: tray icon recreated");
        outResult = 0;
        return true;
    }

    if (msg == kTrayCallbackMessage) {
        if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
            showContextMenu();
        } else if (lParam == WM_LBUTTONDBLCLK) {
            if (m_callbacks.onOpenSettings) {
                m_callbacks.onOpenSettings();
            }
        }
        outResult = 0;
        return true;
    }

    if (msg == WM_COMMAND) {
        const UINT id = LOWORD(wParam);
        switch (id) {
            case kCmdToggleEnabled:
                if (m_callbacks.onToggleEnabled) { m_callbacks.onToggleEnabled(); }
                outResult = 0;
                return true;
            case kCmdOpenSettings:
                if (m_callbacks.onOpenSettings) { m_callbacks.onOpenSettings(); }
                outResult = 0;
                return true;
            case kCmdToggleStartup:
                if (m_callbacks.onToggleStartup) { m_callbacks.onToggleStartup(); }
                outResult = 0;
                return true;
            case kCmdAbout:
                if (m_callbacks.onAbout) { m_callbacks.onAbout(); }
                outResult = 0;
                return true;
            case kCmdExit:
                if (m_callbacks.onExit) { m_callbacks.onExit(); }
                outResult = 0;
                return true;
            default:
                break;
        }
    }

    return false;
}

void TrayIcon::shutdown() noexcept {
    if (m_initialized && m_hwnd != nullptr) {
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = m_hwnd;
        nid.uID = kTrayIconId;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        diagnostics::Logger::info("Tray icon destroyed");
    }
    destroyIcon();
    m_initialized = false;
    m_hwnd = nullptr;
}

}  // namespace shakecursor::ui
