#include "detection/MicroBinBuffer.h"

#include <gtest/gtest.h>

#include <cmath>

using shakecursor::detection::MicroBinBuffer;

namespace {
constexpr std::uint64_t kBinNs = 4'000'000ULL;  // 4 ms
}

TEST(MicroBinBufferTest, MergesEventsWithinSameFourMsBin) {
    MicroBinBuffer buf;
    buf.push(1'000'000ULL, 10.0, 0.0, 10.0, kBinNs);
    buf.push(2'000'000ULL, 5.0, -3.0, std::hypot(5.0, -3.0), kBinNs);
    buf.push(4'999'999ULL, 2.0, 1.0, std::hypot(2.0, 1.0), kBinNs);

    ASSERT_EQ(buf.size(), 1u);
    const auto& bin = buf.at(0);
    EXPECT_DOUBLE_EQ(bin.sumDx, 17.0);
    EXPECT_DOUBLE_EQ(bin.sumDy, -2.0);
    EXPECT_EQ(bin.eventCount, 3u);
    EXPECT_EQ(bin.startTimestampNs, 1'000'000ULL);
    EXPECT_EQ(bin.endTimestampNs, 4'999'999ULL);
}

TEST(MicroBinBufferTest, StartsNewBinExactlyAtBoundary) {
    MicroBinBuffer buf;
    buf.push(0ULL, 10.0, 0.0, 10.0, kBinNs);
    buf.push(kBinNs, 20.0, 0.0, 20.0, kBinNs);  // exactly on boundary

    ASSERT_EQ(buf.size(), 2u);
    EXPECT_DOUBLE_EQ(buf.at(0).sumDx, 10.0);
    EXPECT_DOUBLE_EQ(buf.at(1).sumDx, 20.0);
}

TEST(MicroBinBufferTest, EvictsStaleBins) {
    MicroBinBuffer buf;
    buf.push(10'000'000ULL, 5.0, 0.0, 5.0, kBinNs);
    buf.push(20'000'000ULL, 10.0, 0.0, 10.0, kBinNs);
    buf.push(30'000'000ULL, 15.0, 0.0, 15.0, kBinNs);

    buf.evictOlderThan(20'000'000ULL);
    ASSERT_EQ(buf.size(), 2u);
    EXPECT_DOUBLE_EQ(buf.at(0).sumDx, 10.0);
    EXPECT_DOUBLE_EQ(buf.at(1).sumDx, 15.0);
}

TEST(MicroBinBufferTest, RingBufferRemainsBoundedAtCapacity) {
    MicroBinBuffer buf;
    for (std::size_t i = 0; i < MicroBinBuffer::kCapacity + 25; ++i) {
        buf.push(static_cast<std::uint64_t>(i) * kBinNs, 1.0, 0.0, 1.0, kBinNs);
    }

    EXPECT_EQ(buf.size(), MicroBinBuffer::kCapacity);
    EXPECT_EQ(buf.at(0).startTimestampNs, 25ULL * kBinNs);
}

TEST(MicroBinBufferTest, PrincipalAxisMatchesHorizontalVerticalAndDiagonal) {
    MicroBinBuffer horiz;
    horiz.push(0ULL, 50.0, 0.0, 50.0, kBinNs);
    horiz.push(kBinNs, -50.0, 0.0, 50.0, kBinNs);
    const auto hAxis = horiz.computePrincipalAxis();
    EXPECT_NEAR(hAxis.angleDeg, 0.0, 0.5);
    EXPECT_NEAR(hAxis.consistency, 1.0, 0.01);

    MicroBinBuffer vert;
    vert.push(0ULL, 0.0, 50.0, 50.0, kBinNs);
    vert.push(kBinNs, 0.0, -50.0, 50.0, kBinNs);
    const auto vAxis = vert.computePrincipalAxis();
    EXPECT_NEAR(vAxis.angleDeg, 90.0, 0.5);
    EXPECT_NEAR(vAxis.consistency, 1.0, 0.01);

    MicroBinBuffer diag;
    diag.push(0ULL, 40.0, 40.0, std::hypot(40.0, 40.0), kBinNs);
    diag.push(kBinNs, -40.0, -40.0, std::hypot(40.0, 40.0), kBinNs);
    const auto dAxis = diag.computePrincipalAxis();
    EXPECT_NEAR(dAxis.angleDeg, 45.0, 0.5);
    EXPECT_NEAR(dAxis.consistency, 1.0, 0.01);
}
