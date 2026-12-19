#pragma once

#include <cstdint>

namespace shakecursor::platform::windows {

/// High-resolution monotonic clock backed by QueryPerformanceCounter.
///
/// Suitable for movement interval analysis; immune to wall-clock adjustments.
class MonotonicClock {
public:
    /// Returns a monotonic timestamp in nanoseconds.
    static std::uint64_t nowNanoseconds() noexcept;

    /// Returns the underlying counter frequency in ticks per second.
    static std::uint64_t frequencyHz() noexcept;
};

}  // namespace shakecursor::platform::windows
