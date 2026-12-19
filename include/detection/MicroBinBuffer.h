#pragma once

#include "detection/DetectionTypes.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace shakecursor::detection {

/// Principal axis estimate derived from the 2x2 displacement covariance matrix.
struct PrincipalAxisResult {
    Vec2 axis{1.0, 0.0};
    double angleDeg = 0.0;       // Normalized to [0, 180)
    double consistency = 0.0;    // (lambda1 - lambda2) / (lambda1 + lambda2) in [0, 1]
    double totalEnergy = 0.0;    // Sxx + Syy
};

/// Fixed-capacity ring buffer aggregating movement deltas into temporal
/// micro-bins (~4 ms) with zero heap allocations.
class MicroBinBuffer {
public:
    static constexpr std::size_t kCapacity = 256;

    /// Appends a movement sample to the current micro-bin or starts a new bin.
    void push(std::uint64_t timestampNs, double dx, double dy,
              double distance, std::uint64_t binDurationNs) noexcept;

    /// Removes bins strictly older than `cutoffTimestampNs`.
    void evictOlderThan(std::uint64_t cutoffTimestampNs) noexcept;

    /// Clears all buffered bins.
    void clear() noexcept;

    /// Number of valid bins currently stored.
    std::size_t size() const noexcept { return m_count; }

    /// True if no bins are stored.
    bool empty() const noexcept { return m_count == 0; }

    /// Random access ordered from oldest (index 0) to newest (size() - 1).
    const MicroBin& at(std::size_t index) const noexcept;

    /// Total Euclidean path distance accumulated across all active bins.
    double totalPathDistance() const noexcept;

    /// Net start-to-end vector displacement magnitude across all active bins.
    double netDisplacement() const noexcept;

    /// Computes the rotation-invariant principal movement axis across active bins.
    PrincipalAxisResult computePrincipalAxis() const noexcept;

private:
    std::size_t physicalIndex(std::size_t logicalIndex) const noexcept {
        return (m_head + logicalIndex) % kCapacity;
    }

    std::array<MicroBin, kCapacity> m_bins{};
    std::size_t m_head = 0;
    std::size_t m_count = 0;
};

}  // namespace shakecursor::detection
