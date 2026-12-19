# Phase 4 — Graphics Pipeline

## Stack

1. **Direct3D 11 (`D3D11CreateDevice`):** `D3D11_CREATE_DEVICE_BGRA_SUPPORT`, feature levels `11.1` → `10.0`. Tries `D3D_DRIVER_TYPE_HARDWARE` first and automatically falls back to `D3D_DRIVER_TYPE_WARP` for VMs/RDP.
2. **DXGI 1.2 (`CreateSwapChainForComposition`):** `DXGI_FORMAT_B8G8R8A8_UNORM`, `DXGI_ALPHA_MODE_PREMULTIPLIED`, `DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL`, double-buffered (`BufferCount = 2`).
3. **Direct2D 1.1 (`ID2D1Factory1` → `ID2D1Device` → `ID2D1DeviceContext`):** Renders into the swap-chain back buffer wrapped with `D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW`.
4. **DirectComposition (`DCompositionCreateDevice`):** `IDCompositionTarget` attached to the overlay `HWND`, root `IDCompositionVisual` displaying the composition swap chain.

## Reusable Vector Resources (Created Once)

- `ID2D1PathGeometry`: Original geometric arrow silhouette normalized to unit height `[0..1]`, tip hotspot at `(0.0, 0.0)`.
- `ID2D1SolidColorBrush`: Fill (white), outline (dark slate), soft shadow (translucent black).
- `ID2D1StrokeStyle`: Rounded joins and caps for crisp scaling at any magnification.

## Device-Lost Recovery

If `EndDraw()` returns `D2DERR_RECREATE_TARGET` or `Present()` returns `DXGI_ERROR_DEVICE_REMOVED` / `DXGI_ERROR_DEVICE_RESET`, `handleDeviceLost()` releases all COM interfaces, recreates the pipeline, and increments `deviceRecoveries`.
