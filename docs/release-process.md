# Release Process

## Version & Status

- **Current version:** `0.1.0` (single source of truth: `project(ShakeCursor VERSION 0.1.0 ...)` in `CMakeLists.txt`).
- **Status:** **Private / Beta** (unsigned).

## Building the Release Binary

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

On MinGW-w64, `shake_cursor.exe` links with `-static -static-libgcc -static-libstdc++` so it has **zero** MSYS2 runtime DLL dependencies.

## Generating the NSIS Installer

1. Stage the clean runtime payload into `build\release\stage\`:
   - `build\release\shake_cursor.exe`
   - `release\README.txt`
2. Compile the CMake-configured NSIS script:
   ```powershell
   makensis build\release\generated\ShakeToFindCursor.nsi
   ```
3. Output artifacts appear in `release\`:
   - `ShakeToFindCursor-0.1.0-Setup.exe` (excluded from Git via `.gitignore`; upload to **GitHub Releases**)
   - `SHA256SUMS.txt`
   - `README.txt`

## Generating SHA-256 Checksums

```powershell
$hash = (Get-FileHash -Algorithm SHA256 release\ShakeToFindCursor-0.1.0-Setup.exe).Hash.ToLower()
"$hash  ShakeToFindCursor-0.1.0-Setup.exe" | Set-Content release\SHA256SUMS.txt -Encoding ascii
```

## Code Signing Status

- Current `0.1.0` beta builds are **unsigned**.
- Do not use self-signed certificates disguised as trusted production signing.
- Obtain a real Authenticode certificate before promoting from Private/Beta to Public Release.
