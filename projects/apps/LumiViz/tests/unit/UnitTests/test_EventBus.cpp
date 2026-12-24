/**
 ****************************************************************************************
 * @file   test_EventBus.cpp
 * @brief  Unit tests for the EventBus (publish/subscribe)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 *
 * @note   Ported/adapted from harvest/tests (NewViz2025, Catch2) to the
 *         LumiViz API (subscribe with priority, publish, queue/dispatchQueued,
 *         consume, subscriberCount, clear).
 ****************************************************************************************
 */

#include <doctest.h>

#include "services/EventBus.hpp"

#include <string>
#include <vector>

// =============================================================================
// Test-Events
// =============================================================================

namespace
{

struct ValueEvent : public Event
{
    EVENT_TYPE_NAME("ValueEvent")
    explicit ValueEvent(int v) : value(v) {}
    int value;
};

struct OtherEvent : public Event
{
    EVENT_TYPE_NAME("OtherEvent")
};

} // namespace

// =============================================================================
// Publish / Subscribe
// =============================================================================

TEST_CASE("EventBus: publish reaches the subscriber with the event data")
{
    EventBus bus;
    int received = 0;

    bus.subscribe<ValueEvent>([&](const ValueEvent& e) { received = e.value; });
    bus.publish(ValueEvent{42});

    CHECK(received == 42);
}

TEST_CASE("EventBus: several subscribers are all served")
{
    EventBus bus;
    int calls = 0;

    bus.subscribe<ValueEvent>([&](const ValueEvent&) { ++calls; });
    bus.subscribe<ValueEvent>([&](const ValueEvent&) { ++calls; });
    bus.subscribe<ValueEvent>([&](const ValueEvent&) { ++calls; });
    bus.publish(ValueEvent{1});

    CHECK(calls == 3);
}

TEST_CASE("EventBus: events reach only subscribers of their type")
{
    EventBus bus;
    int valueCalls = 0;
    int otherCalls = 0;

    bus.subscribe<ValueEvent>([&](const ValueEvent&) { ++valueCalls; });
    bus.subscribe<OtherEvent>([&](const OtherEvent&) { ++otherCalls; });

    bus.publish(ValueEvent{1});
    CHECK(valueCalls == 1);
    CHECK(otherCalls == 0);

    bus.publish(OtherEvent{});
    CHECK(otherCalls == 1);
}

TEST_CASE("EventBus: priority — lower values are served first")
{
    EventBus bus;
    std::vector<std::string> order;

    bus.subscribe<ValueEvent>([&](const ValueEvent&) { order.push_back("spaet"); }, 10);
    bus.subscribe<ValueEvent>([&](const ValueEvent&) { order.push_back("frueh"); }, -10);
    bus.subscribe<ValueEvent>([&](const ValueEvent&) { order.push_back("mitte"); }, 0);

    bus.publish(ValueEvent{1});

    REQUIRE(order.size() == 3);
    CHECK(order[0] == "frueh");
    CHECK(order[1] == "mitte");
    CHECK(order[2] == "spaet");
}

TEST_CASE("EventBus: consume() stops passing on to later subscribers")
{
    EventBus bus;
    int afterConsumeCalls = 0;

    // consume() is const (dispatch control flag, since phase 4 step 1) —
    // consume directly from the const& handler, without const_cast.
    bus.subscribe<ValueEvent>([](const ValueEvent& e) {
        e.consume();
    }, 0);
    bus.subscribe<ValueEvent>([&](const ValueEvent&) { ++afterConsumeCalls; }, 1);

    bus.publish(ValueEvent{1});

    CHECK(afterConsumeCalls == 0);
}

// =============================================================================
// Unsubscribe
// =============================================================================

TEST_CASE("EventBus: unsubscribe ends the delivery")
{
    EventBus bus;
    int calls = 0;

    auto id = bus.subscribe<ValueEvent>([&](const ValueEvent&) { ++calls; });
    bus.publish(ValueEvent{1});
    CHECK(calls == 1);

    bus.unsubscribe(id);
    bus.publish(ValueEvent{1});
    CHECK(calls == 1); // unchanged
}

TEST_CASE("EventBus: subscriberCount and clear")
{
    EventBus bus;
    CHECK(bus.subscriberCount<ValueEvent>() == 0);

    bus.subscribe<ValueEvent>([](const ValueEvent&) {});
    bus.subscribe<ValueEvent>([](const ValueEvent&) {});
    CHECK(bus.subscriberCount<ValueEvent>() == 2);

    bus.clear();
    CHECK(bus.subscriberCount<ValueEvent>() == 0);
}

// =============================================================================
// Queue / dispatchQueued
// =============================================================================

TEST_CASE("EventBus: queue delivers only at dispatchQueued")
{
    EventBus bus;
    std::vector<int> received;

    bus.subscribe<ValueEvent>([&](const ValueEvent& e) { received.push_back(e.value); });

    bus.queue(ValueEvent{1});
    bus.queue(ValueEvent{2});
    CHECK(received.empty()); // nothing delivered yet

    bus.dispatchQueued();
    REQUIRE(received.size() == 2);
    CHECK(received[0] == 1);
    CHECK(received[1] == 2);

    bus.dispatchQueued(); // The queue is emptied — no double delivery
    CHECK(received.size() == 2);
}

// =============================================================================
// RAII SubscriberHandle (subscribeScoped) - phase 4 step 1
// =============================================================================

TEST_CASE("EventBus: SubscriberHandle unsubscribes automatically on destruction")
{
    EventBus bus;
    int calls = 0;

    {
        auto handle = bus.subscribeScoped<ValueEvent>(
            [&](const ValueEvent&) { ++calls; });
        CHECK(static_cast<bool>(handle));
        CHECK(bus.subscriberCount<ValueEvent>() == 1);

        bus.publish(ValueEvent{1});
        CHECK(calls == 1);
    } // handle dies -> subscription gone

    CHECK(bus.subscriberCount<ValueEvent>() == 0);
    bus.publish(ValueEvent{2});
    CHECK(calls == 1); // no further call
}

TEST_CASE("EventBus: SubscriberHandle reset() takes effect at once and is idempotent")
{
    EventBus bus;
    int calls = 0;

    auto handle = bus.subscribeScoped<ValueEvent>(
        [&](const ValueEvent&) { ++calls; });

    handle.reset();
    CHECK_FALSE(static_cast<bool>(handle));
    handle.reset(); // idempotent

    bus.publish(ValueEvent{1});
    CHECK(calls == 0);
}

TEST_CASE("EventBus: SubscriberHandle is movable and the subscription moves along")
{
    EventBus bus;
    int calls = 0;

    auto a = bus.subscribeScoped<ValueEvent>(
        [&](const ValueEvent&) { ++calls; });
    auto b = std::move(a);
    CHECK_FALSE(static_cast<bool>(a));
    CHECK(static_cast<bool>(b));

    bus.publish(ValueEvent{1});
    CHECK(calls == 1);

    b.reset();
    bus.publish(ValueEvent{2});
    CHECK(calls == 1);
}

// =============================================================================
// Weak subscriptions (subscribeWeak) - phase 4 step 1
// =============================================================================

namespace
{
    struct WeakOwner { int lastValue = 0; };
} // namespace

TEST_CASE("EventBus: subscribeWeak fires only as long as the owner lives")
{
    EventBus bus;
    auto owner = std::make_shared<WeakOwner>();

    bus.subscribeWeak<ValueEvent>(owner,
        std::function<void(const ValueEvent&)>(
            [w = std::weak_ptr<WeakOwner>(owner)](const ValueEvent& e) {
                if (auto o = w.lock()) { o->lastValue = e.value; }
            }));

    bus.publish(ValueEvent{42});
    CHECK(owner->lastValue == 42);
    CHECK(bus.subscriberCount<ValueEvent>() == 1);

    owner.reset(); // owner dies

    bus.publish(ValueEvent{7});  // The handler must not fire any more; the subscription is purged
    CHECK(bus.subscriberCount<ValueEvent>() == 0);
}

TEST_CASE("EventBus: subscribeScopedWeak - handle AND owner limit the lifetime")
{
    EventBus bus;
    int calls = 0;
    auto owner = std::make_shared<WeakOwner>();

    auto handle = bus.subscribeScopedWeak<ValueEvent>(owner,
        std::function<void(const ValueEvent&)>(
            [&calls](const ValueEvent&) { ++calls; }));

    bus.publish(ValueEvent{1});
    CHECK(calls == 1);

    owner.reset(); // owner gone -> handler inactive, the next publish purges
    bus.publish(ValueEvent{2});
    CHECK(calls == 1);
    CHECK(bus.subscriberCount<ValueEvent>() == 0);

    handle.reset(); // a handle reset after the purge stays harmless (idempotent)
}
