#pragma once

#include "input/MouseMovementEvent.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace shakecursor::testing {

inline std::vector<input::MouseMovementEvent> generateShake(
    double angleDeg,
    double strokeAmplitudeCounts,
    double strokeDurationMs,
    int strokeCount,
    double reportIntervalMs = 7.0,
    std::uint64_t startTimestampNs = 1'000'000'000ULL,
    input::MouseButton buttons = input::MouseButton::None) {
    std::vector<input::MouseMovementEvent> events;
    const double rad = angleDeg * (std::numbers::pi / 180.0);
    const double ux = std::cos(rad);
    const double uy = std::sin(rad);

    const int stepsPerStroke = std::max(1, static_cast<int>(std::lround(strokeDurationMs / reportIntervalMs)));
    const std::uint64_t stepNs = static_cast<std::uint64_t>(std::llround(reportIntervalMs * 1e6));
    std::uint64_t t = startTimestampNs;

    double prevX = 0.0;
    double prevY = 0.0;

    for (int s = 0; s < strokeCount; ++s) {
        const double sign = (s % 2 == 0) ? 1.0 : -1.0;
        const double startX = prevX;
        const double startY = prevY;

        for (int k = 1; k <= stepsPerStroke; ++k) {
            // Smooth sinusoidal half-wave velocity profile approximating natural hand motion.
            const double u = static_cast<double>(k) / static_cast<double>(stepsPerStroke);
            const double frac = 0.5 * (1.0 - std::cos(std::numbers::pi * u));
            const double targetX = startX + sign * ux * strokeAmplitudeCounts * frac;
            const double targetY = startY + sign * uy * strokeAmplitudeCounts * frac;

            const auto dx = static_cast<std::int32_t>(std::llround(targetX - prevX));
            const auto dy = static_cast<std::int32_t>(std::llround(targetY - prevY));
            prevX += dx;
            prevY += dy;

            input::MouseMovementEvent ev{};
            ev.deltaX = dx;
            ev.deltaY = dy;
            ev.timestampNs = t;
            ev.buttonState = buttons;
            events.push_back(ev);

            t += stepNs;
        }
    }
    return events;
}

inline std::vector<input::MouseMovementEvent> generateStraightMovement(
    double angleDeg,
    double totalCounts,
    double durationMs,
    double reportIntervalMs = 7.0,
    std::uint64_t startTimestampNs = 1'000'000'000ULL) {
    std::vector<input::MouseMovementEvent> events;
    const double rad = angleDeg * (std::numbers::pi / 180.0);
    const double ux = std::cos(rad);
    const double uy = std::sin(rad);

    const int steps = std::max(1, static_cast<int>(std::lround(durationMs / reportIntervalMs)));
    const std::uint64_t stepNs = static_cast<std::uint64_t>(std::llround(reportIntervalMs * 1e6));
    std::uint64_t t = startTimestampNs;

    double prevX = 0.0;
    double prevY = 0.0;

    for (int k = 1; k <= steps; ++k) {
        const double frac = static_cast<double>(k) / static_cast<double>(steps);
        const double targetX = ux * totalCounts * frac;
        const double targetY = uy * totalCounts * frac;

        const auto dx = static_cast<std::int32_t>(std::llround(targetX - prevX));
        const auto dy = static_cast<std::int32_t>(std::llround(targetY - prevY));
        prevX += dx;
        prevY += dy;

        input::MouseMovementEvent ev{};
        ev.deltaX = dx;
        ev.deltaY = dy;
        ev.timestampNs = t;
        events.push_back(ev);
        t += stepNs;
    }
    return events;
}

inline std::vector<input::MouseMovementEvent> generateJitter(
    int count,
    std::int32_t amplitudeCounts = 2,
    double intervalMs = 7.0,
    std::uint64_t startTimestampNs = 1'000'000'000ULL) {
    std::vector<input::MouseMovementEvent> events;
    const std::uint64_t stepNs = static_cast<std::uint64_t>(std::llround(intervalMs * 1e6));
    std::uint64_t t = startTimestampNs;
    for (int i = 0; i < count; ++i) {
        const std::int32_t sign = (i % 2 == 0) ? 1 : -1;
        input::MouseMovementEvent ev{};
        ev.deltaX = sign * amplitudeCounts;
        ev.deltaY = -sign * (amplitudeCounts / 2);
        ev.timestampNs = t;
        events.push_back(ev);
        t += stepNs;
    }
    return events;
}

inline std::vector<input::MouseMovementEvent> generateCircle(
    double radiusCounts,
    double totalDurationMs,
    double revolutions = 1.5,
    double reportIntervalMs = 7.0,
    std::uint64_t startTimestampNs = 1'000'000'000ULL) {
    std::vector<input::MouseMovementEvent> events;
    const int steps = std::max(1, static_cast<int>(std::lround(totalDurationMs / reportIntervalMs)));
    const std::uint64_t stepNs = static_cast<std::uint64_t>(std::llround(reportIntervalMs * 1e6));
    std::uint64_t t = startTimestampNs;

    double prevX = radiusCounts;
    double prevY = 0.0;
    for (int k = 1; k <= steps; ++k) {
        const double theta = 2.0 * std::numbers::pi * revolutions *
                             (static_cast<double>(k) / static_cast<double>(steps));
        const double targetX = radiusCounts * std::cos(theta);
        const double targetY = radiusCounts * std::sin(theta);

        const auto dx = static_cast<std::int32_t>(std::llround(targetX - prevX));
        const auto dy = static_cast<std::int32_t>(std::llround(targetY - prevY));
        prevX += dx;
        prevY += dy;

        input::MouseMovementEvent ev{};
        ev.deltaX = dx;
        ev.deltaY = dy;
        ev.timestampNs = t;
        events.push_back(ev);
        t += stepNs;
    }
    return events;
}

}  // namespace shakecursor::testing
