#include "input/IMouseInput.h"

#include <gtest/gtest.h>

#include <vector>

using shakecursor::input::IMouseInputObserver;
using shakecursor::input::MouseButton;
using shakecursor::input::MouseEventDispatcher;
using shakecursor::input::MouseMovementEvent;

namespace {

class RecordingObserver final : public IMouseInputObserver {
public:
    void onMouseMovement(const MouseMovementEvent& event) override {
        events.push_back(event);
    }

    std::vector<MouseMovementEvent> events;
};

class SelfRemovingObserver final : public IMouseInputObserver {
public:
    explicit SelfRemovingObserver(MouseEventDispatcher& dispatcher)
        : m_dispatcher(dispatcher) {}

    void onMouseMovement(const MouseMovementEvent& /*event*/) override {
        ++calls;
        m_dispatcher.removeObserver(this);
    }

    int calls = 0;

private:
    MouseEventDispatcher& m_dispatcher;
};

}  // namespace

TEST(InputAbstractionTest, DeliversEventsToRegisteredObserver) {
    MouseEventDispatcher dispatcher;
    RecordingObserver observer;

    EXPECT_TRUE(dispatcher.addObserver(&observer));
    EXPECT_FALSE(dispatcher.addObserver(&observer));  // duplicate rejected
    EXPECT_FALSE(dispatcher.addObserver(nullptr));    // null rejected
    EXPECT_EQ(dispatcher.observerCount(), 1u);

    MouseMovementEvent ev{};
    ev.deltaX = 5;
    ev.deltaY = -3;
    ev.timestampNs = 42'000ULL;
    ev.buttonState = MouseButton::Right;

    dispatcher.dispatch(ev);

    ASSERT_EQ(observer.events.size(), 1u);
    EXPECT_EQ(observer.events[0].deltaX, 5);
    EXPECT_EQ(observer.events[0].deltaY, -3);
    EXPECT_EQ(observer.events[0].timestampNs, 42'000ULL);
    EXPECT_EQ(observer.events[0].buttonState, MouseButton::Right);
}

TEST(InputAbstractionTest, DeliversToMultipleObserversAndStopsAfterRemoval) {
    MouseEventDispatcher dispatcher;
    RecordingObserver obs1;
    RecordingObserver obs2;

    dispatcher.addObserver(&obs1);
    dispatcher.addObserver(&obs2);
    EXPECT_EQ(dispatcher.observerCount(), 2u);

    MouseMovementEvent ev1{};
    ev1.deltaX = 1;
    dispatcher.dispatch(ev1);

    EXPECT_TRUE(dispatcher.removeObserver(&obs1));
    EXPECT_FALSE(dispatcher.removeObserver(&obs1));  // already removed
    EXPECT_EQ(dispatcher.observerCount(), 1u);

    MouseMovementEvent ev2{};
    ev2.deltaX = 2;
    dispatcher.dispatch(ev2);

    ASSERT_EQ(obs1.events.size(), 1u);
    ASSERT_EQ(obs2.events.size(), 2u);
    EXPECT_EQ(obs2.events[1].deltaX, 2);
}

TEST(InputAbstractionTest, SafeRemovalDuringDispatch) {
    MouseEventDispatcher dispatcher;
    SelfRemovingObserver selfRemoving(dispatcher);
    RecordingObserver trailing;

    dispatcher.addObserver(&selfRemoving);
    dispatcher.addObserver(&trailing);

    MouseMovementEvent ev{};
    ev.deltaX = 10;
    dispatcher.dispatch(ev);

    EXPECT_EQ(selfRemoving.calls, 1);
    EXPECT_EQ(trailing.events.size(), 1u);
    EXPECT_EQ(dispatcher.observerCount(), 1u);

    dispatcher.dispatch(ev);
    EXPECT_EQ(selfRemoving.calls, 1);
    EXPECT_EQ(trailing.events.size(), 2u);
}

TEST(InputAbstractionTest, ClearPreventsFurtherDelivery) {
    MouseEventDispatcher dispatcher;
    RecordingObserver observer;

    dispatcher.addObserver(&observer);
    dispatcher.clear();
    EXPECT_EQ(dispatcher.observerCount(), 0u);

    MouseMovementEvent ev{};
    ev.deltaX = 99;
    dispatcher.dispatch(ev);

    EXPECT_TRUE(observer.events.empty());
}
