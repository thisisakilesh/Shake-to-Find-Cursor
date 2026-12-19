# Phase 3 — Performance Characteristics

## Zero Hot-Path Heap Allocation

- `MicroBinBuffer` uses a fixed `std::array<MicroBin, 256>` (~12 KB total, inline inside `ShakeDetector`).
- Stroke segmentation uses a stack-allocated `std::array<StrokeSummary, 64>` per evaluation.
- No `std::vector` resizing, no string formatting, no file I/O, no logging inside `processEvent()`.
- No polling timer, no sleep, and no extra worker thread introduced.

## Time Complexity per Event

- `MicroBinBuffer::push` & `evictOlderThan`: amortized **O(1)**.
- Principal-axis scatter matrix + stroke segmentation over at most `kCapacity = 256` active bins (typically ~100–160 bins for a 650 ms window): **O(B)** with a tiny constant factor (< 1 microsecond per event in Release).

## Memory Footprint

- `MicroBinBuffer`: `256 × 48 B ≈ 12 KB` bounded constant memory.
- Entire Phase 2 + Phase 3 test suite (26 tests including 12-angle rotation sweeps and real hardware replay) finishes in **0.61 s** total.
- Idle CPU remains **0%** (unchanged kernel-blocking `GetMessageW` loop from Phase 2).
