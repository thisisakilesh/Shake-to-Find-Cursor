# Phase 4 — Renderer Architecture

```text
Application (MsgWaitForMultipleObjectsEx loop)
   ├── MouseTracker (Phase 2: Raw Input)
   ├── ShakeDetector (Phase 3: DetectionResult)
   └── IOverlayRenderer (interface)
          └── CursorOverlayRenderer (pImpl)
                 ├── Win32 Overlay Window (compact floating, click-through, topmost)
                 ├── D3D11 Device / Context (hardware with WARP fallback)
                 ├── DXGI Composition Swap Chain (premultiplied BGRA)
                 ├── Direct2D 1.1 DeviceContext (cached vector geometry & brushes)
                 ├── DirectComposition Target / Visual
                 └── OverlayAnimation (pure C++20 state machine)
```

## Key Separation Guarantees

- `ShakeDetector`, `MouseTracker`, and `OverlayAnimation` have **zero** knowledge of D3D11, DXGI, Direct2D, DirectComposition, or `HWND`.
- `CursorOverlayRenderer.h` uses the **pImpl idiom** so callers never pull in DirectX/COM headers.
- All COM/DirectX resources are managed via `Microsoft::WRL::ComPtr`.
- `SetSystemCursor`, `SystemParametersInfo(SPI_SETCURSORS)`, `SetCursor`, and `ClipCursor` are **never** called.
