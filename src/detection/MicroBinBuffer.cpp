#include "detection/MicroBinBuffer.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace shakecursor::detection {

void MicroBinBuffer::push(std::uint64_t timestampNs, double dx, double dy,
                          double distance, std::uint64_t binDurationNs) noexcept {
    const std::uint64_t effectiveBinNs = binDurationNs > 0 ? binDurationNs : 1ULL;

    if (m_count > 0) {
        MicroBin& newest = m_bins[physicalIndex(m_count - 1)];
        const std::uint64_t elapsedFromBinStart =
            timestampNs >= newest.startTimestampNs ? (timestampNs - newest.startTimestampNs) : 0ULL;

        if (elapsedFromBinStart < effectiveBinNs) {
            newest.sumDx += dx;
            newest.sumDy += dy;
            newest.sumDistance += distance;
            newest.endTimestampNs = timestampNs;
            ++newest.eventCount;
            return;
        }
    }

    MicroBin next{};
    next.startTimestampNs = timestampNs;
    next.endTimestampNs = timestampNs;
    next.sumDx = dx;
    next.sumDy = dy;
    next.sumDistance = distance;
    next.eventCount = 1;

    if (m_count < kCapacity) {
        m_bins[physicalIndex(m_count)] = next;
        ++m_count;
    } else {
        // Overwrite oldest bin when ring buffer is full (bounded memory).
        m_bins[m_head] = next;
        m_head = (m_head + 1) % kCapacity;
    }
}

void MicroBinBuffer::evictOlderThan(std::uint64_t cutoffTimestampNs) noexcept {
    while (m_count > 0) {
        if (m_bins[m_head].endTimestampNs < cutoffTimestampNs) {
            m_head = (m_head + 1) % kCapacity;
            --m_count;
        } else {
            break;
        }
    }
}

void MicroBinBuffer::clear() noexcept {
    m_head = 0;
    m_count = 0;
}

const MicroBin& MicroBinBuffer::at(std::size_t index) const noexcept {
    return m_bins[physicalIndex(index)];
}

double MicroBinBuffer::totalPathDistance() const noexcept {
    double total = 0.0;
    for (std::size_t i = 0; i < m_count; ++i) {
        total += at(i).sumDistance;
    }
    return total;
}

double MicroBinBuffer::netDisplacement() const noexcept {
    double sumX = 0.0;
    double sumY = 0.0;
    for (std::size_t i = 0; i < m_count; ++i) {
        const MicroBin& b = at(i);
        sumX += b.sumDx;
        sumY += b.sumDy;
    }
    return std::hypot(sumX, sumY);
}

PrincipalAxisResult MicroBinBuffer::computePrincipalAxis() const noexcept {
    PrincipalAxisResult result{};
    if (m_count == 0) {
        return result;
    }

    double sxx = 0.0;
    double syy = 0.0;
    double sxy = 0.0;

    for (std::size_t i = 0; i < m_count; ++i) {
        const MicroBin& b = at(i);
        sxx += b.sumDx * b.sumDx;
        syy += b.sumDy * b.sumDy;
        sxy += b.sumDx * b.sumDy;
    }

    const double trace = sxx + syy;
    result.totalEnergy = trace;
    if (trace <= 1e-12) {
        return result;
    }

    // Eigenvalues of 2x2 symmetric scatter matrix [[sxx, sxy], [sxy, syy]]
    const double diff = sxx - syy;
    const double rad = std::hypot(diff, 2.0 * sxy);
    const double lambda1 = 0.5 * (trace + rad);
    const double lambda2 = std::max(0.0, 0.5 * (trace - rad));

    // Principal eigenvector angle normalized to [0, pi)
    double theta = 0.5 * std::atan2(2.0 * sxy, diff);
    if (theta < 0.0) {
        theta += std::numbers::pi;
    }

    result.axis.x = std::cos(theta);
    result.axis.y = std::sin(theta);
    result.angleDeg = theta * (180.0 / std::numbers::pi);
    result.consistency = std::clamp((lambda1 - lambda2) / (lambda1 + lambda2), 0.0, 1.0);
    return result;
}

}  // namespace shakecursor::detection
