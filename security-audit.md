# Security, License & Architecture Audit — `Darius-Varnelis/shake-to-find-cursor`

> **Audit-only notice:** No source code, identifiers, assets, or logic were copied into the project repository, and no production files in Phases 2–4 were modified. No prebuilt binaries were downloaded or executed.

---

## 1. Executive Summary

`Darius-Varnelis/shake-to-find-cursor` is a small, clean, MIT-licensed single-file Windhawk tool mod (`cursor-shake.wh.cpp`, 1,119 lines). Static inspection of the **entire repository and full Git history** found **no malware, no network access, no credential access, no persistence mechanisms, no PowerShell/shell execution, and no third-party library dependencies**.

However, it is **not** a suitable replacement base for our standalone C++20 project because:
1. It is tightly coupled to the **Windhawk runtime host** (using undocumented `CreateProcessInternalW` + entry-point hooking boilerplate for Windhawk tool-mod process isolation).
2. Its shake detector is **inferior** to our Phase 3 engine (relies on `GetCursorPos` instead of raw relative deltas, uses fixed pixel thresholds, lacks rotation-invariant principal-axis stroke/reversal/velocity analysis, and clips at screen edges).
3. Its `SetSystemCursor` strategy cleanly solves the **double-cursor problem**, *but* mutates global OS state (hard kill leaves the user stuck with a giant cursor until restored).

**Final Decision: OPTION C — USE AS REFERENCE ONLY** (keep our superior Phase 2–4 standalone architecture, and evaluate safe double-cursor mitigation ideas separately during Phase 5).

---

## 2. Repository Snapshot

| Field | Observed Value |
|---|---|
| Repository URL | `https://github.com/Darius-Varnelis/shake-to-find-cursor` |
| Owner | `Darius Varnelis` |
| Default branch | `main` |
| Latest commit | `7b77ffb` (`Add AI Disclosure section to README`) |
| Commit count | `6` |
| Tags / Releases | None (`0` tags, no prebuilt release binaries) |
| Contributors | `1` (`Darius Varnelis` — all 6 commits) |
| License | MIT (`LICENSE`, 21 lines) |
| Tracked files | `LICENSE` (1,093 B), `README.md` (3,783 B), `cursor-shake.wh.cpp` (38,217 B), `shake-to-find.gif` (118,398 B) |
| Languages | C++ (Windhawk mod format `.wh.cpp`) |
| Build system | None standalone (compiled inside Windhawk using `@compilerOptions -luser32 -lgdi32 -lshell32 -ladvapi32`) |
| Dependencies | Windows system DLLs + Windhawk host API (`Wh_*`) |
| GitHub Actions | None (`.github/` absent) |
| Installer / Updater | None (distributed via Windhawk Explore mod browser) |
| External downloads | None |
| Submodules | None |

---

## 3. License Audit

```text
LICENSE STATUS
---------------
License:                  MIT License (Copyright (c) 2026 Darius Varnelis)
Commercial use:           Allowed
Modification:             Allowed
Fork:                     Allowed
Redistribution:           Allowed
Attribution:              Required (retain copyright & permission notice)
Binary distribution:      Allowed (include MIT notice in distribution/docs)
Source distribution:      Not required (permissive license)
Third-party obligations:  Lines 943–1119 follow Windhawk's tool-mod template
                          (RAMEN Software wiki pattern); no bundled third-party
                          libraries or fonts.
Risk:                     LOW
```

> **Note:** README explicitly discloses AI-assisted authorship (`Claude` with author oversight). No license conflict blocks reuse if proper MIT notice is retained.

---

## 4. Security Audit

### Static Pattern Scan Summary (`cursor-shake.wh.cpp`)

| Category | Matches | Classification | File:Line | Explanation |
|---|---|---|---|---|
| Credentials / secrets / tokens / cookies / browser data | `0` | Clean | — | None present. |
| Network (`WinHTTP`, `WinINet`, `WinSock`, `curl`, `wget`, URLs) | `2` (comments only) | `FALSE POSITIVE` | `7`, `945` | Author GitHub URL and Windhawk wiki doc URL in comments. Zero runtime network calls. |
| Persistence (`HKCU\Run`, `HKLM\Run`, Startup, `schtasks`, Services) | `0` | Clean | — | None present. |
| Shell / script execution (`powershell`, `cmd.exe`, `.bat`, `.ps1`, `system`, `ShellExecute`, `WinExec`) | `0` | Clean | — | None present. |
| Registry access | `1` | `EXPECTED` | `180` | Read-only `RegGetValueW` on `HKCU\Control Panel\Cursors` to locate current scheme `.cur`/`.ani` files. |
| Dynamic lookup | `3` | `EXPECTED` / `LOW` | `209`, `780`, `1063–1082` | `GetModuleHandleW("user32.dll")` for built-in cursor resources; `GetProcAddress("CreateProcessInternalW")` in Windhawk tool-mod launcher. |
| Process creation | `1` | `MEDIUM` (if standalone) / `EXPECTED` (Windhawk) | `1072–1096` | Calls undocumented `CreateProcessInternalW` to launch `windhawk.exe -tool-mod "shake-to-find-cursor"`. |
| Function hooking | `1` | `EXPECTED` (Windhawk) | `1031` | `Wh_SetFunctionHook(entryPoint, EntryPoint_Hook, nullptr)` suppresses default `windhawk.exe` entry point inside its own child process. No cross-process injection. |
| Single-instance mutex | `1` | `EXPECTED` | `1008` | `CreateMutex(..., L"windhawk-tool-mod_shake-to-find-cursor")` (session-local). |
| Global cursor mutation | `3` | `MEDIUM` (reliability) | `231`, `429`, `873` | `SetSystemCursor` modifies global OS cursors; `SystemParametersInfoW(SPI_SETCURSORS)` restores them. |
| Crash-handler API safety | `1` | `LOW` | `873`, `891` | Calls `SystemParametersInfoW` inside `SetUnhandledExceptionFilter` (unsafe if crashing under loader lock / `user32` / heap corruption). |
| Process termination | `4` | `EXPECTED` (Windhawk) | `1011`, `1016`, `1020`, `1118` | `ExitProcess` inside Windhawk tool-mod wrapper. |

---

## 5. Dependency / Supply-Chain Audit

| Name | Version | Source | License | Runtime | Build-Only | Known CVEs | Pinned | Risk |
|---|---|---|---|---|---|---|---|---|
| Win32 System APIs (`user32`, `gdi32`, `shell32`, `advapi32`) | OS | Microsoft Windows | OS EULA | Yes | No | Managed by Windows Update | OS | LOW |
| Windhawk Runtime Host (`Wh_*`) | External | `windhawk.net` | GPL-3.0 (host) | Yes | Yes | Not audited here | No | MEDIUM |

No npm, NuGet, vcpkg, Conan, Python, Git submodules, or vendored binaries exist.

---

## 6. Build-System & GitHub Actions Audit

- **Build system:** No `CMakeLists.txt`, `.sln`, `.vcxproj`, or shell build scripts. Compilation depends completely on Windhawk's internal compiler wrapper.
- **GitHub Actions:** None present (no workflows, no CI secrets, no `pull_request_target`, no automated release publishing).
- **Reproducibility:** Clean standalone compilation is **not possible** without removing Windhawk hooks and replacing `Wh_*` settings/logging/storage APIs.

---

## 7. Release / Installer Audit

- No GitHub Releases, tags, installers, or downloadable executables exist in this repository.
- **Source code trust:** High (fully readable single C++ file).
- **Prebuilt binary trust:** Not applicable in-repo (users compile via Windhawk, which introduces Windhawk itself as a separate trust boundary).

---

## 8. Cursor Architecture Analysis

The reference project enlarges the pointer by **replacing Windows' actual system cursors**:
1. Registers `RIDEV_INPUTSINK` raw mouse input on `HWND_MESSAGE` (uses `WM_INPUT` only as a wakeup, reads `GetCursorPos()`).
2. Reads current cursor scheme file paths from `HKCU\Control Panel\Cursors`.
3. Loads larger frames using `LoadImageW(..., IMAGE_CURSOR, size, size, LR_LOADFROMFILE)` (falling back to built-in `user32.dll` resources, then `CopyImage`).
4. Calls `SetSystemCursor(hCursor, ocrId)` for the currently visible cursor type during grow/shrink frames, and all 17 `OCR_*` types when fully enlarged.
5. Restores originals via `SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0)`.

No overlay window, Direct2D, Direct3D, or DirectComposition is used.

---

## 9. Comparison With Our Phase 2–4 Architecture

| Area | Reference (`shake-to-find-cursor`) | Our Implementation (Phases 2–4) | Better |
|---|---|---|---|
| Input | `WM_INPUT` wakeup + `GetCursorPos()` (clips at screen edges) | `WM_INPUT` + `GetRawInputData` relative hardware deltas + button state | **Ours** |
| Detection | Path length ÷ bounding-box diagonal (`800 px`, `350%`, `1000 ms`) | 4 ms micro-binning + PCA rotation-invariant strokes + reversals + velocity + amplitude + hysteresis + cooldown + drag guard | **Ours** |
| Cursor rendering | `SetSystemCursor` (max 256 px `.cur` frames, per-frame disk I/O) | D3D11 + DXGI + Direct2D 1.1 + DirectComposition vector geometry (infinite sharpness, zero I/O) | **Ours** |
| Double-cursor hiding | **Naturally solved** (there is only 1 real OS cursor) | **Currently visible** (real cursor + overlay cursor both show) | **Reference** |
| Animation | `EaseOutCubic`, high-res waitable timer, logarithmic continued growth | `EaseOutCubic` / `EaseInOutCubic`, high-res waitable timer, seamless retrigger/reversal | Tie |
| DPI | `PerMonitorV2` | `PerMonitorV2` + `GetDpiForMonitor` dynamic surface sizing | Tie / **Ours** |
| Multi-monitor | Works, but `GetCursorPos` clips near edges | Raw Input immune to edges + signed virtual coords + compact floating overlay | **Ours** |
| Click-through | Implicit (real cursor) | Explicit (`WS_EX_TRANSPARENT | WS_EX_LAYERED` + `HTTRANSPARENT`) | Tie (Reference simpler) |
| Crash safety | **Risky** (hard kill leaves giant OS cursor until restored) | **100% safe** (OS cursor never modified) | **Ours** |
| Elevated apps (UIPI) | Works over elevated windows (OS draws system cursor) | Overlay falls behind elevated windows at Medium Integrity | **Reference** |
| Security / standalone | Tied to Windhawk + undocumented `CreateProcessInternalW` | Standalone C++20 `asInvoker`, zero hooks, zero undocumented APIs | **Ours** |
| Performance (active) | Per-frame `LoadImageW` + `SetSystemCursor` kernel calls | Cached GPU vector geometry, zero per-frame allocation/I/O | **Ours** |
| Performance (idle) | ~0% CPU | 0.0000 s CPU delta (`42.96 MB` incl. GPU driver pages) | Tie |
| Dependencies | Windhawk host + Win32 | Pure Windows SDK (+ GoogleTest for tests) | **Ours** |
| Maintainability | Single 1,119-line file, no unit tests | Modular CMake libraries + 32/32 GoogleTest unit tests | **Ours** |

---

## 10. Double-Cursor Analysis

```text
Our Phase 4 overlay:  Real Windows cursor + Enlarged overlay cursor = DOUBLE CURSOR
Reference mod:        SetSystemCursor replaces real Windows cursor  = SINGLE CURSOR
```

**How the reference prevents it:** It never creates an overlay; it swaps the OS cursor bitmap directly with `SetSystemCursor`.

**Evaluation of `SetSystemCursor`:**
- **Single-cursor look:** Excellent — no double pointer, keeps user's theme/color, works above elevated windows (UIPI) and on multi-monitor/RDP seamlessly.
- **Reversibility:** Good under normal exit (`SPI_SETCURSORS`).
- **Crash safety:** **Poor** — `TerminateProcess`, Task Manager End Task, or power loss leaves the enlarged cursor stuck globally until the app restarts or the user manually resets their pointer scheme in Mouse Properties.
- **Accessibility / custom cursor caveat:** Global mutation affects every application and fails to enlarge app-drawn custom cursors.
- **Phase 5 options to evaluate separately (do NOT implement yet):**
  1. **System-cursor transparency / hide while overlay active** (`SetSystemCursor` with blank cursor + crash-safety sentinel + startup restore) — eliminates double cursor while keeping our crisp GPU Direct2D vector animation, *with* the same crash-recovery caveat.
  2. **Pure native `SetSystemCursor` optional backend** behind our existing `IOverlayRenderer` interface (with pre-cached `HCURSOR` handles — no per-frame disk I/O!).
  3. **Keep overlay + design as an intentional halo/highlight ring** around the real cursor (100% crash-safe, zero double-arrow visual conflict!).

---

## 11. Git History Analysis

All 6 commits on `main` were inspected (`48e0607` → `7b77ffb`), authored solely by `Darius Varnelis`:
- `48e0607` — Added `LICENSE` (MIT) and stub `README.md`.
- `c0f029b` — Added `cursor-shake.wh.cpp` (1,119 lines).
- `37e71df` — Expanded `README.md` with settings and usage docs.
- `78e2551` — Added `shake-to-find.gif` (118 KB demo GIF).
- `8435dab` — Linked demo GIF in `README.md`.
- `7b77ffb` — Added AI disclosure section to `README.md`.

No suspicious binary additions, no removed security checks, no obfuscated blobs, no credentials, no external download URLs.

---

## 12. Findings by Severity

### F-01 — Undocumented `CreateProcessInternalW` launcher
- **Evidence:** `GetProcAddress(kernelModule, "CreateProcessInternalW")` + invocation.
- **File:** `cursor-shake.wh.cpp`
- **Line:** `1072–1096`
- **Impact:** Relies on an undocumented Windows API (standard Windhawk boilerplate). Unnecessary and brittle in a standalone utility.
- **Severity:** `MEDIUM`
- **Recommendation:** Do not carry over; keep our standalone process model.

### F-02 — Global OS cursor mutation not crash-proof
- **Evidence:** `SetSystemCursor(cursor, kCursorTypes[index].id)`.
- **File:** `cursor-shake.wh.cpp`
- **Line:** `429`
- **Impact:** Hard kill (`TerminateProcess`, power loss, crash) leaves all system cursors permanently enlarged until next launch or manual Mouse Properties reset.
- **Severity:** `MEDIUM`
- **Recommendation:** Keep non-mutating overlay as default; only offer `SetSystemCursor` as an explicit opt-in backend with crash recovery.

### F-03 — Non-async-safe API call inside unhandled exception filter
- **Evidence:** `SystemParametersInfoW(SPI_SETCURSORS, ...)` inside `RestoreCursorsOnCrash`.
- **File:** `cursor-shake.wh.cpp`
- **Line:** `873`, `891`
- **Impact:** Could deadlock or double-fault if crashing while holding loader lock or inside `user32`/heap.
- **Severity:** `LOW`
- **Recommendation:** Use out-of-process watchdog or startup sentinel recovery instead of calling `user32` from an exception filter.

### F-04 — Windhawk host dependency & missing standalone build
- **Evidence:** `@include windhawk.exe`, `Wh_*` API calls, no CMake/MSBuild files.
- **File:** `cursor-shake.wh.cpp`
- **Line:** `1–10`, `121`, `232`, `662`, `879–1119`
- **Impact:** Cannot build or ship standalone without stripping Windhawk integration.
- **Severity:** `INFO`
- **Recommendation:** Keep our existing CMake C++20 codebase.

### F-05 — Missing `GetRawInputData` relative delta parsing
- **Evidence:** `WM_INPUT` calls `GetCursorPos(&pt)` instead of parsing `RAWINPUT`.
- **File:** `cursor-shake.wh.cpp`
- **Line:** `703–707`, `742–744`
- **Impact:** Screen-edge clipping breaks shake detection near monitor bezels and fails under `ClipCursor`.
- **Severity:** `INFO`
- **Recommendation:** Retain our Phase 2 `GetRawInputData` pipeline.

---

## 13. Security Score

| Dimension | Grade | Notes |
|---|---|---|
| Security | **A** | Zero network, zero creds, zero persistence, zero cross-process injection. |
| License | **A** | Clean MIT license, commercial & fork friendly. |
| Supply Chain | **B** | Zero bundled deps, but depends on external Windhawk host. |
| Build | **C** | No standalone CMake/MSBuild; Windhawk-only. |
| Installer | **N/A** | No installer or prebuilt binaries in repository. |
| Runtime | **B** | Clean event-driven idle; `SetSystemCursor` crash-safety caveat. |
| Privacy | **A** | 100% local, zero telemetry, zero logging of sensitive data. |
| Maintainability | **C** | Single 1,119-line file, no unit tests, undocumented API in template. |
| Architecture | **C** | Good cursor-replacement concept; weaker input/detection than ours. |
| **Overall** | **B** | Safe, clean reference — not stronger than our Phase 2–4 base. |

---

## 14. Final Recommendation

### **OPTION C — USE AS REFERENCE ONLY**

Do **not** fork or replace our Phase 2–4 codebase. Our standalone C++20 implementation already beats the reference in input fidelity (`GetRawInputData`), shake detection (rotation-invariant PCA + hysteresis + drag guard), rendering sharpness (DirectComposition GPU vector geometry), crash safety, modularity, and automated test coverage (32/32 GoogleTest).

The **one real advantage** of the reference is how it avoids the **double-cursor problem** (and works over elevated windows via UIPI). In **Phase 5**, we should evaluate solving double-cursor cleanly inside our own architecture (e.g., highlight halo/ring mode, or an optional crash-recovered `IOverlayRenderer` backend using pre-cached cursor handles).
