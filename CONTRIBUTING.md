# Contributing

## Development Requirements

- Windows 10/11 (x64)
- C++20 compiler (MSVC / Visual Studio 2022 **or** MinGW-w64 / MSYS2 UCRT64 GCC)
- CMake 3.25+
- Ninja (for `debug` / `release` presets) or Visual Studio generator (`msvc-x64` preset)
- GoogleTest (auto-detected via `find_package(GTest)` or fetched via CMake `FetchContent`)

> **Note:** MSYS2 is strictly an optional development environment — end-user standalone Release builds statically link runtime dependencies and require only Windows 10/11.

## Build & Test

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

## Coding & Architecture Standards

- C++20, RAII, `ComPtr` for COM/DirectX resources, const correctness, zero raw owning pointers.
- No network access, telemetry, global hooks, DLL injection, `SetSystemCursor`, `SPI_SETCURSORS`, or undocumented Win32 APIs.
- Keep core algorithms (`shake_detection`, `shake_overlay_core`, `UserSettings`) free of Win32 headers so they stay deterministically unit-testable.
- All changes must keep `54/54`+ automated tests passing in both Debug and Release.

## Clean-Room Rule

Do not copy source code, identifiers, comments, shaders, assets, or direct line-for-line algorithm translations from external reference repositories. See [docs/reference-policy.md](docs/reference-policy.md).
