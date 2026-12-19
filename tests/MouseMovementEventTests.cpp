#include "input/MouseMovementEvent.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

using shakecursor::input::hasButton;
using shakecursor::input::MouseButton;
using shakecursor::input::MouseMovementEvent;

TEST(MouseMovementEventTest, DefaultIsZeroRelativeWithNoButtons) {
    MouseMovementEvent event{};
    EXPECT_EQ(event.deltaX, 0);
    EXPECT_EQ(event.deltaY, 0);
    EXPECT_EQ(event.timestampNs, 0u);
    EXPECT_FALSE(event.absolute);
    EXPECT_FALSE(event.virtualDesktop);
    EXPECT_EQ(event.buttonState, MouseButton::None);
    EXPECT_TRUE(event.isZeroMovement());
    EXPECT_FALSE(event.isAnyButtonDown());
}

TEST(MouseMovementEventTest, ValidRelativeMovement) {
    MouseMovementEvent event{};
    event.deltaX = 12;
    event.deltaY = 7;
    event.timestampNs = 1'000'000ULL;

    EXPECT_FALSE(event.isZeroMovement());
    EXPECT_FALSE(event.absolute);
    EXPECT_FALSE(event.virtualDesktop);
    EXPECT_EQ(event.deltaX, 12);
    EXPECT_EQ(event.deltaY, 7);
}

TEST(MouseMovementEventTest, NegativeMovement) {
    MouseMovementEvent event{};
    event.deltaX = -34;
    event.deltaY = -128;

    EXPECT_FALSE(event.isZeroMovement());
    EXPECT_EQ(event.deltaX, -34);
    EXPECT_EQ(event.deltaY, -128);
}

TEST(MouseMovementEventTest, LargeMovementBounds) {
    MouseMovementEvent event{};
    event.deltaX = std::numeric_limits<std::int32_t>::max();
    event.deltaY = std::numeric_limits<std::int32_t>::min();

    EXPECT_FALSE(event.isZeroMovement());
    EXPECT_EQ(event.deltaX, std::numeric_limits<std::int32_t>::max());
    EXPECT_EQ(event.deltaY, std::numeric_limits<std::int32_t>::min());
}

TEST(MouseMovementEventTest, AbsoluteAndVirtualDesktopFlags) {
    MouseMovementEvent event{};
    event.deltaX = 32768;
    event.deltaY = 16384;
    event.absolute = true;
    event.virtualDesktop = true;

    EXPECT_TRUE(event.absolute);
    EXPECT_TRUE(event.virtualDesktop);
    EXPECT_FALSE(event.isZeroMovement());
}

TEST(MouseMovementEventTest, TimestampOrdering) {
    MouseMovementEvent first{};
    first.timestampNs = 10'000'000ULL;

    MouseMovementEvent second{};
    second.timestampNs = 11'250'000ULL;

    EXPECT_LT(first.timestampNs, second.timestampNs);
    EXPECT_EQ(second.timestampNs - first.timestampNs, 1'250'000ULL);
}

TEST(MouseMovementEventTest, ButtonBitmaskOperations) {
    MouseButton state = MouseButton::None;
    EXPECT_FALSE(hasButton(state, MouseButton::Left));

    state |= MouseButton::Left;
    state |= MouseButton::X2;
    EXPECT_TRUE(hasButton(state, MouseButton::Left));
    EXPECT_TRUE(hasButton(state, MouseButton::X2));
    EXPECT_FALSE(hasButton(state, MouseButton::Right));
    EXPECT_FALSE(hasButton(state, MouseButton::Middle));
    EXPECT_FALSE(hasButton(state, MouseButton::X1));

    MouseMovementEvent event{};
    event.buttonState = state;
    EXPECT_TRUE(event.isAnyButtonDown());

    state &= ~MouseButton::Left;
    EXPECT_FALSE(hasButton(state, MouseButton::Left));
    EXPECT_TRUE(hasButton(state, MouseButton::X2));

    state &= ~MouseButton::X2;
    EXPECT_EQ(state, MouseButton::None);
}
