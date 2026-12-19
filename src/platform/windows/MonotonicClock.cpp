#include "platform/windows/MonotonicClock.h"

#include <windows.h>

namespace shakecursor::platform::windows {
namespace {

constexpr std::uint64_t kNanosecondsPerSecond = 1'000'000'000ULL;

std::uint64_t queryFrequency() noexcept {
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    return freq.QuadPart > 0 ? static_cast<std::uint64_t>(freq.QuadPart) : 1ULL;
}

}  // namespace

std::uint64_t MonotonicClock::frequencyHz() noexcept {
    static const std::uint64_t freq = queryFrequency();
    return freq;
}

std::uint64_t MonotonicClock::nowNanoseconds() noexcept {
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    const std::uint64_t ticks = counter.QuadPart > 0
                                    ? static_cast<std::uint64_t>(counter.QuadPart)
                                    : 0ULL;
    const std::uint64_t freq = frequencyHz();

    // Split quotient and remainder to prevent uint64 overflow while keeping
    // full nanosecond precision across long uptimes.
    const std::uint64_t wholeSeconds = ticks / freq;
    const std::uint64_t remainderTicks = ticks % freq;
    return wholeSeconds * kNanosecondsPerSecond +
           (remainderTicks * kNanosecondsPerSecond) / freq;
}

}  // namespace shakecursor::platform::windows
