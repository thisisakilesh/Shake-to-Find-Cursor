#include "rendering/CursorOverlayRenderer.h"

#include "diagnostics/Logger.h"

#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <shellscalingapi.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>

namespace shakecursor::rendering {
namespace {

using Microsoft::WRL::ComPtr;

constexpr const wchar_t* kOverlayWindowClass = L"ShakeCursor_OverlayWindow";
constexpr std::uint64_t kDefaultFrameIntervalNs = 16'666'667ULL;  // 60 Hz

LRESULT CALLBACK overlayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
    switch (msg) {
        case WM_NCHITTEST:
            // Click-through belt-and-suspenders alongside WS_EX_TRANSPARENT.
            return HTTRANSPARENT;

        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_ERASEBKGND:
            return 1;

        case WM_DISPLAYCHANGE:
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

struct MonitorQuery {
    double dpiScale = 1.0;
    int refreshRateHz = 60;
};

MonitorQuery queryMonitorAtPoint(POINT pt) noexcept {
    MonitorQuery info{};
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (hMon == nullptr) {
        return info;
    }

    UINT dpiX = 96;
    UINT dpiY = 96;
    if (SUCCEEDED(GetDpiForMonitor(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY)) && dpiX > 0) {
        info.dpiScale = static_cast<double>(dpiX) / 96.0;
    }

    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) &&
            dm.dmDisplayFrequency > 1) {
            info.refreshRateHz = std::clamp(static_cast<int>(dm.dmDisplayFrequency), 30, 360);
        }
    }

    return info;
}

}  // namespace

struct CursorOverlayRenderer::Impl {
    OverlayConfig config;
    OverlayAnimation animation;
    OverlayDiagnostics diag{};

    HINSTANCE instance = nullptr;
    HWND hwnd = nullptr;
    bool classRegistered = false;
    bool windowVisible = false;

    // Compact floating surface dimensions in physical pixels.
    UINT surfaceWidth = 320;
    UINT surfaceHeight = 320;
    double padPx = 48.0;
    double currentDpiScale = 1.0;
    int currentRefreshRateHz = 60;

    // D3D11 / DXGI
    ComPtr<ID3D11Device> d3dDevice;
    ComPtr<ID3D11DeviceContext> d3dContext;
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGISwapChain1> swapChain;

    // Direct2D 1.1
    ComPtr<ID2D1Factory1> d2dFactory;
    ComPtr<ID2D1Device> d2dDevice;
    ComPtr<ID2D1DeviceContext> d2dContext;
    ComPtr<ID2D1Bitmap1> targetBitmap;

    // Reusable vector resources (created once, not per frame).
    ComPtr<ID2D1PathGeometry> cursorGeometry;
    ComPtr<ID2D1SolidColorBrush> fillBrush;
    ComPtr<ID2D1SolidColorBrush> outlineBrush;
    ComPtr<ID2D1SolidColorBrush> shadowBrush;
    ComPtr<ID2D1StrokeStyle> outlineStrokeStyle;

    // DirectComposition
    ComPtr<IDCompositionDevice> dcompDevice;
    ComPtr<IDCompositionTarget> dcompTarget;
    ComPtr<IDCompositionVisual> dcompVisual;

    explicit Impl(OverlayConfig cfg)
        : config(OverlayConfig::clamped(cfg)),
          animation(config),
          instance(GetModuleHandleW(nullptr)) {}

    ~Impl() {
        shutdownAll();
    }

    void updateVirtualScreenDiagnostics() noexcept {
        diag.virtualX = static_cast<std::int32_t>(GetSystemMetrics(SM_XVIRTUALSCREEN));
        diag.virtualY = static_cast<std::int32_t>(GetSystemMetrics(SM_YVIRTUALSCREEN));
        diag.virtualWidth = static_cast<std::int32_t>(GetSystemMetrics(SM_CXVIRTUALSCREEN));
        diag.virtualHeight = static_cast<std::int32_t>(GetSystemMetrics(SM_CYVIRTUALSCREEN));
    }

    void computeSurfaceMetrics(double dpiScale) noexcept {
        currentDpiScale = std::max(1.0, dpiScale);
        const double maxCursorHeightPx =
            config.baseCursorHeightDip * config.enlargedScale * currentDpiScale;
        padPx = std::ceil(24.0 * currentDpiScale);
        const double dim = std::ceil(maxCursorHeightPx * 1.35 + padPx * 2.0);
        const UINT clampedDim = static_cast<UINT>(std::clamp(dim, 128.0, 1024.0));
        surfaceWidth = clampedDim;
        surfaceHeight = clampedDim;
    }

    bool createOverlayWindow() noexcept {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &overlayWndProc;
        wc.hInstance = instance;
        wc.lpszClassName = kOverlayWindowClass;

        if (!RegisterClassExW(&wc)) {
            const DWORD err = GetLastError();
            if (err != ERROR_CLASS_ALREADY_EXISTS) {
                diagnostics::Logger::logWin32Error("Overlay RegisterClassExW failed", err);
                return false;
            }
        } else {
            classRegistered = true;
        }

        const DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
                              WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
        hwnd = CreateWindowExW(
            exStyle,
            kOverlayWindowClass,
            L"",
            WS_POPUP,
            0, 0,
            static_cast<int>(surfaceWidth),
            static_cast<int>(surfaceHeight),
            nullptr,
            nullptr,
            instance,
            nullptr);

        if (hwnd == nullptr) {
            diagnostics::Logger::logWin32Error("Overlay CreateWindowExW failed", GetLastError());
            return false;
        }

        ShowWindow(hwnd, SW_HIDE);
        windowVisible = false;
        return true;
    }

    bool createCursorGeometry() noexcept {
        ComPtr<ID2D1PathGeometry> geo;
        HRESULT hr = d2dFactory->CreatePathGeometry(&geo);
        if (FAILED(hr)) {
            return false;
        }

        ComPtr<ID2D1GeometrySink> sink;
        hr = geo->Open(&sink);
        if (FAILED(hr)) {
            return false;
        }

        // Original geometric pointer silhouette in normalized unit height [0..1]
        // anchored strictly at the pointer tip hotspot (0.0, 0.0).
        sink->BeginFigure(D2D1::Point2F(0.0f, 0.0f), D2D1_FIGURE_BEGIN_FILLED);
        const D2D1_POINT_2F pts[] = {
            D2D1::Point2F(0.0f, 1.0f),
            D2D1::Point2F(0.24f, 0.77f),
            D2D1::Point2F(0.39f, 1.05f),
            D2D1::Point2F(0.52f, 0.99f),
            D2D1::Point2F(0.37f, 0.71f),
            D2D1::Point2F(0.68f, 0.69f),
        };
        sink->AddLines(pts, static_cast<UINT32>(sizeof(pts) / sizeof(pts[0])));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        hr = sink->Close();
        if (FAILED(hr)) {
            return false;
        }

        cursorGeometry = std::move(geo);

        D2D1_STROKE_STYLE_PROPERTIES strokeProps{};
        strokeProps.lineJoin = D2D1_LINE_JOIN_ROUND;
        strokeProps.startCap = D2D1_CAP_STYLE_ROUND;
        strokeProps.endCap = D2D1_CAP_STYLE_ROUND;
        hr = d2dFactory->CreateStrokeStyle(strokeProps, nullptr, 0, &outlineStrokeStyle);
        return SUCCEEDED(hr);
    }

    bool createRenderTargetBitmap() noexcept {
        if (!swapChain || !d2dContext) {
            return false;
        }

        ComPtr<IDXGISurface> surface;
        HRESULT hr = swapChain->GetBuffer(0, IID_PPV_ARGS(&surface));
        if (FAILED(hr)) {
            return false;
        }

        const D2D1_BITMAP_PROPERTIES1 bitmapProps = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

        targetBitmap.Reset();
        hr = d2dContext->CreateBitmapFromDxgiSurface(surface.Get(), &bitmapProps, &targetBitmap);
        if (FAILED(hr)) {
            return false;
        }

        d2dContext->SetTarget(targetBitmap.Get());
        return true;
    }

    bool createGraphicsResources() noexcept {
        diag.d3d11Ready = false;
        diag.dxgiReady = false;
        diag.direct2DReady = false;
        diag.directCompositionReady = false;
        diag.warpFallback = false;

        UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        const D3D_FEATURE_LEVEL levels[] = {
            D3D_FEATURE_LEVEL_11_1,
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,
            D3D_FEATURE_LEVEL_10_0,
        };
        D3D_FEATURE_LEVEL achieved{};

        HRESULT hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            deviceFlags,
            levels,
            static_cast<UINT>(sizeof(levels) / sizeof(levels[0])),
            D3D11_SDK_VERSION,
            &d3dDevice,
            &achieved,
            &d3dContext);

        if (FAILED(hr)) {
            diagnostics::Logger::warn("Hardware D3D11 unavailable, falling back to WARP");
            hr = D3D11CreateDevice(
                nullptr,
                D3D_DRIVER_TYPE_WARP,
                nullptr,
                deviceFlags,
                levels,
                static_cast<UINT>(sizeof(levels) / sizeof(levels[0])),
                D3D11_SDK_VERSION,
                &d3dDevice,
                &achieved,
                &d3dContext);
            if (FAILED(hr)) {
                diagnostics::Logger::logWin32Error("D3D11CreateDevice failed", static_cast<unsigned long>(hr));
                return false;
            }
            diag.warpFallback = true;
        }
        diag.d3d11Ready = true;

        hr = d3dDevice.As(&dxgiDevice);
        if (FAILED(hr)) {
            return false;
        }

        ComPtr<IDXGIAdapter> adapter;
        hr = dxgiDevice->GetAdapter(&adapter);
        if (FAILED(hr)) {
            return false;
        }

        ComPtr<IDXGIFactory2> dxgiFactory;
        hr = adapter->GetParent(IID_PPV_ARGS(&dxgiFactory));
        if (FAILED(hr)) {
            return false;
        }

        DXGI_SWAP_CHAIN_DESC1 scDesc{};
        scDesc.Width = surfaceWidth;
        scDesc.Height = surfaceHeight;
        scDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        scDesc.SampleDesc.Count = 1;
        scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scDesc.BufferCount = 2;
        scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        scDesc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        scDesc.Scaling = DXGI_SCALING_STRETCH;

        hr = dxgiFactory->CreateSwapChainForComposition(
            dxgiDevice.Get(), &scDesc, nullptr, &swapChain);
        if (FAILED(hr)) {
            diagnostics::Logger::logWin32Error(
                "CreateSwapChainForComposition failed", static_cast<unsigned long>(hr));
            return false;
        }
        diag.dxgiReady = true;

        D2D1_FACTORY_OPTIONS factoryOpts{};
        hr = D2D1CreateFactory(
            D2D1_FACTORY_TYPE_SINGLE_THREADED,
            __uuidof(ID2D1Factory1),
            &factoryOpts,
            reinterpret_cast<void**>(d2dFactory.ReleaseAndGetAddressOf()));
        if (FAILED(hr)) {
            return false;
        }

        hr = d2dFactory->CreateDevice(dxgiDevice.Get(), &d2dDevice);
        if (FAILED(hr)) {
            return false;
        }

        hr = d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2dContext);
        if (FAILED(hr)) {
            return false;
        }
        d2dContext->SetDpi(96.0f, 96.0f);  // We manage physical-pixel scaling explicitly.
        d2dContext->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        if (!createRenderTargetBitmap() || !createCursorGeometry()) {
            return false;
        }

        hr = d2dContext->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &fillBrush);
        if (FAILED(hr)) { return false; }
        hr = d2dContext->CreateSolidColorBrush(D2D1::ColorF(0.07f, 0.07f, 0.09f, 1.0f), &outlineBrush);
        if (FAILED(hr)) { return false; }
        hr = d2dContext->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.30f), &shadowBrush);
        if (FAILED(hr)) { return false; }
        diag.direct2DReady = true;

        hr = DCompositionCreateDevice(dxgiDevice.Get(), IID_PPV_ARGS(&dcompDevice));
        if (FAILED(hr)) {
            diagnostics::Logger::logWin32Error(
                "DCompositionCreateDevice failed", static_cast<unsigned long>(hr));
            return false;
        }

        hr = dcompDevice->CreateTargetForHwnd(hwnd, TRUE, &dcompTarget);
        if (FAILED(hr)) {
            return false;
        }

        hr = dcompDevice->CreateVisual(&dcompVisual);
        if (FAILED(hr)) {
            return false;
        }

        hr = dcompVisual->SetContent(swapChain.Get());
        if (FAILED(hr)) {
            return false;
        }

        hr = dcompTarget->SetRoot(dcompVisual.Get());
        if (FAILED(hr)) {
            return false;
        }

        hr = dcompDevice->Commit();
        if (FAILED(hr)) {
            return false;
        }

        diag.directCompositionReady = true;
        return true;
    }

    void releaseGraphicsResources() noexcept {
        if (d2dContext) {
            d2dContext->SetTarget(nullptr);
        }
        dcompVisual.Reset();
        dcompTarget.Reset();
        dcompDevice.Reset();
        outlineStrokeStyle.Reset();
        shadowBrush.Reset();
        outlineBrush.Reset();
        fillBrush.Reset();
        cursorGeometry.Reset();
        targetBitmap.Reset();
        d2dContext.Reset();
        d2dDevice.Reset();
        d2dFactory.Reset();
        swapChain.Reset();
        dxgiDevice.Reset();
        d3dContext.Reset();
        d3dDevice.Reset();

        diag.d3d11Ready = false;
        diag.dxgiReady = false;
        diag.direct2DReady = false;
        diag.directCompositionReady = false;
    }

    void shutdownAll() noexcept {
        releaseGraphicsResources();
        if (hwnd != nullptr) {
            DestroyWindow(hwnd);
            hwnd = nullptr;
        }
        if (classRegistered) {
            UnregisterClassW(kOverlayWindowClass, instance);
            classRegistered = false;
        }
        windowVisible = false;
        diag.initialized = false;
    }

    bool resizeSwapChainIfNeeded(double dpiScale) noexcept {
        if (std::abs(dpiScale - currentDpiScale) < 0.05) {
            return true;
        }
        computeSurfaceMetrics(dpiScale);
        if (!swapChain || !d2dContext) {
            return false;
        }

        d2dContext->SetTarget(nullptr);
        targetBitmap.Reset();

        const HRESULT hr = swapChain->ResizeBuffers(
            2, surfaceWidth, surfaceHeight, DXGI_FORMAT_B8G8R8A8_UNORM, 0);
        if (FAILED(hr)) {
            return false;
        }
        return createRenderTargetBitmap();
    }

    void setWindowHidden() noexcept {
        if (hwnd != nullptr && windowVisible) {
            ShowWindow(hwnd, SW_HIDE);
            windowVisible = false;
        }
    }

    bool renderFrame(POINT cursorPos, double scale, double opacity, double dpiScale) noexcept {
        if (!diag.initialized || !d2dContext || !swapChain || !dcompDevice) {
            return false;
        }

        if (!resizeSwapChainIfNeeded(dpiScale)) {
            return false;
        }

        // Anchor the pointer tip hotspot (0, 0) exactly on cursorPos.
        const Point2D origin = computeHotspotAnchoredOrigin(
            Point2D{static_cast<double>(cursorPos.x), static_cast<double>(cursorPos.y)},
            Point2D{padPx, padPx},
            1.0);

        SetWindowPos(
            hwnd,
            HWND_TOPMOST,
            static_cast<int>(std::llround(origin.x)),
            static_cast<int>(std::llround(origin.y)),
            static_cast<int>(surfaceWidth),
            static_cast<int>(surfaceHeight),
            SWP_NOACTIVATE | (windowVisible ? 0u : SWP_SHOWWINDOW));
        windowVisible = true;

        const float pixelHeight =
            static_cast<float>(config.baseCursorHeightDip * scale * currentDpiScale);
        const float originX = static_cast<float>(padPx);
        const float originY = static_cast<float>(padPx);
        const float alpha = static_cast<float>(std::clamp(opacity, 0.0, 1.0));
        const float outlineWidth = std::max(1.5f, static_cast<float>(1.6 * currentDpiScale));

        d2dContext->BeginDraw();
        d2dContext->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));  // fully transparent

        // Subtle soft shadow behind pointer silhouette.
        if (config.shadowEnabled) {
            const float shadowOffset = static_cast<float>(2.5 * currentDpiScale * std::min(scale, 2.0));
            const D2D1::Matrix3x2F shadowXf =
                D2D1::Matrix3x2F::Scale(pixelHeight, pixelHeight) *
                D2D1::Matrix3x2F::Translation(originX + shadowOffset, originY + shadowOffset);
            d2dContext->SetTransform(shadowXf);
            shadowBrush->SetOpacity(0.28f * alpha);
            d2dContext->FillGeometry(cursorGeometry.Get(), shadowBrush.Get());
        }

        // Crisp vector pointer silhouette with dark outline.
        const D2D1::Matrix3x2F cursorXf =
            D2D1::Matrix3x2F::Scale(pixelHeight, pixelHeight) *
            D2D1::Matrix3x2F::Translation(originX, originY);
        d2dContext->SetTransform(cursorXf);

        fillBrush->SetOpacity(alpha);
        outlineBrush->SetOpacity(alpha);
        d2dContext->FillGeometry(cursorGeometry.Get(), fillBrush.Get());
        d2dContext->DrawGeometry(
            cursorGeometry.Get(),
            outlineBrush.Get(),
            outlineWidth / std::max(1.0f, pixelHeight),
            outlineStrokeStyle.Get());

        d2dContext->SetTransform(D2D1::Matrix3x2F::Identity());
        HRESULT hr = d2dContext->EndDraw();
        if (hr == D2DERR_RECREATE_TARGET) {
            return handleDeviceLost();
        }
        if (FAILED(hr)) {
            return false;
        }

        hr = swapChain->Present(0, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            return handleDeviceLost();
        }
        if (FAILED(hr)) {
            return false;
        }

        hr = dcompDevice->Commit();
        if (FAILED(hr)) {
            return false;
        }

        diag.cursorX = static_cast<std::int32_t>(cursorPos.x);
        diag.cursorY = static_cast<std::int32_t>(cursorPos.y);
        diag.scale = scale;
        diag.opacity = opacity;
        ++diag.framesRendered;
        return true;
    }

    bool handleDeviceLost() noexcept {
        diagnostics::Logger::warn("Graphics device lost; attempting recovery");
        ++diag.deviceRecoveries;
        releaseGraphicsResources();
        if (createGraphicsResources()) {
            diagnostics::Logger::info("Graphics device recovered successfully");
            return true;
        }
        diag.initialized = false;
        return false;
    }
};

CursorOverlayRenderer::CursorOverlayRenderer(OverlayConfig config)
    : m_impl(std::make_unique<Impl>(config)) {}

CursorOverlayRenderer::~CursorOverlayRenderer() = default;

bool CursorOverlayRenderer::initialize() {
    if (m_impl->diag.initialized) {
        return true;
    }

    POINT pt{};
    if (GetCursorPos(&pt)) {
        const MonitorQuery mq = queryMonitorAtPoint(pt);
        m_impl->currentRefreshRateHz = mq.refreshRateHz;
        m_impl->computeSurfaceMetrics(mq.dpiScale);
    } else {
        m_impl->computeSurfaceMetrics(1.0);
    }

    m_impl->updateVirtualScreenDiagnostics();

    if (!m_impl->createOverlayWindow()) {
        m_impl->shutdownAll();
        return false;
    }

    if (!m_impl->createGraphicsResources()) {
        m_impl->shutdownAll();
        return false;
    }

    m_impl->diag.initialized = true;
    diagnostics::Logger::info("CursorOverlayRenderer initialized (D3D11 + DXGI + D2D1 + DComp)");
    return true;
}

void CursorOverlayRenderer::showOrRefresh(std::uint64_t timestampNs) {
    if (!m_impl->diag.initialized) {
        return;
    }
    const AnimationSample sample = m_impl->animation.trigger(timestampNs);
    m_impl->diag.state = sample.state;

    POINT pt{};
    if (GetCursorPos(&pt)) {
        const MonitorQuery mq = queryMonitorAtPoint(pt);
        m_impl->currentRefreshRateHz = mq.refreshRateHz;
        m_impl->renderFrame(pt, sample.scale, sample.opacity, mq.dpiScale);
    }
}

bool CursorOverlayRenderer::update(std::uint64_t timestampNs) {
    if (!m_impl->diag.initialized) {
        return false;
    }

    const AnimationSample sample = m_impl->animation.tick(timestampNs);
    m_impl->diag.state = sample.state;
    m_impl->diag.scale = sample.scale;
    m_impl->diag.opacity = sample.opacity;

    if (!sample.visible) {
        m_impl->setWindowHidden();
        return false;
    }

    POINT pt{};
    if (GetCursorPos(&pt)) {
        const MonitorQuery mq = queryMonitorAtPoint(pt);
        m_impl->currentRefreshRateHz = mq.refreshRateHz;
        m_impl->renderFrame(pt, sample.scale, sample.opacity, mq.dpiScale);
    }

    return sample.needsMoreFrames;
}

void CursorOverlayRenderer::hide() noexcept {
    m_impl->animation.reset();
    m_impl->diag.state = OverlayAnimationState::Hidden;
    m_impl->diag.scale = m_impl->config.normalScale;
    m_impl->diag.opacity = 0.0;
    m_impl->setWindowHidden();
}

void CursorOverlayRenderer::updateConfig(const OverlayConfig& config) noexcept {
    const OverlayConfig safe = OverlayConfig::clamped(config);
    m_impl->config = safe;
    m_impl->animation.updateConfig(safe);
    if (m_impl->diag.initialized) {
        m_impl->resizeSwapChainIfNeeded(m_impl->currentDpiScale);
    }
}

void CursorOverlayRenderer::shutdown() noexcept {
    m_impl->shutdownAll();
}

bool CursorOverlayRenderer::isInitialized() const noexcept {
    return m_impl->diag.initialized;
}

bool CursorOverlayRenderer::isVisible() const noexcept {
    return m_impl->animation.isVisible();
}

OverlayAnimationState CursorOverlayRenderer::animationState() const noexcept {
    return m_impl->animation.state();
}

double CursorOverlayRenderer::currentScale() const noexcept {
    return m_impl->animation.currentScale();
}

double CursorOverlayRenderer::currentOpacity() const noexcept {
    return m_impl->animation.currentOpacity();
}

std::uint64_t CursorOverlayRenderer::recommendedFrameIntervalNs() const noexcept {
    const int hz = std::clamp(m_impl->currentRefreshRateHz, 30, 360);
    return hz > 0 ? (1'000'000'000ULL / static_cast<std::uint64_t>(hz)) : kDefaultFrameIntervalNs;
}

OverlayDiagnostics CursorOverlayRenderer::diagnostics() const noexcept {
    OverlayDiagnostics out = m_impl->diag;
    out.state = m_impl->animation.state();
    out.scale = m_impl->animation.currentScale();
    out.opacity = m_impl->animation.currentOpacity();
    return out;
}

}  // namespace shakecursor::rendering
