# Reference & Clean-Room Policy

During Phase 1 architecture analysis, two public repositories were reviewed strictly to understand observable behavior and Windows design trade-offs:

- `Darius-Varnelis/shake-to-find-cursor` (primary behavioral reference)
- `brideinflame-rgb/Mac-OS-Widgets` (secondary architectural reference for Direct2D composition idioms)

## Development Practices Followed

- This implementation was written independently from scratch as a standalone C++20 CMake project.
- No source code, functions, identifiers, comments, cursor files, icons, or artwork were copied from either repository.
- No direct line-for-line algorithm translation was performed; the shake detector uses an original principal-axis, micro-binned, stroke-reversal, composite-confidence design.
- Cursor visualization uses original vector geometry rendered via Direct3D 11 + DXGI + Direct2D 1.1 + DirectComposition, paired with the documented Windows Magnification API (`MagShowSystemCursor`) rather than `SetSystemCursor`.
- Security audit results are documented in [security-audit.md](../security-audit.md).
