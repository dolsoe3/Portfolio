#include "Core/Event.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace CellTracking;

TEST_CASE("구독한 순서대로 호출된다")
{
    Event<int> event;
    std::vector<std::string> calls;

    const Subscription first =
        event.Subscribe([&calls](int value) { calls.push_back("첫째 " + std::to_string(value)); });
    const Subscription second =
        event.Subscribe([&calls](int value) { calls.push_back("둘째 " + std::to_string(value)); });

    event.Notify(7);

    REQUIRE(calls == std::vector<std::string>{"첫째 7", "둘째 7"});
}

TEST_CASE("구독 핸들이 사라지면 더는 호출되지 않는다")
{
    Event<> event;
    int callCount = 0;

    {
        const Subscription subscription = event.Subscribe([&callCount] { ++callCount; });
        event.Notify();
    }
    event.Notify();

    REQUIRE(callCount == 1);
}

TEST_CASE("옮긴 구독 핸들은 구독을 이어 간다")
{
    Event<> event;
    int callCount = 0;

    Subscription moved;
    {
        Subscription original = event.Subscribe([&callCount] { ++callCount; });
        moved = std::move(original);
    }
    event.Notify();

    REQUIRE(callCount == 1);
}

TEST_CASE("발행자가 먼저 사라져도 핸들은 안전하다")
{
    auto event = std::make_unique<Event<>>();
    Subscription subscription = event->Subscribe([] {});

    event.reset();

    // 구독 목록이 이미 없으므로 아무 일도 일어나지 않아야 한다.
    subscription.Reset();
    SUCCEED();
}

TEST_CASE("알림 도중 구독을 풀면 그 뒤로 호출되지 않는다")
{
    Event<> event;
    int laterCallCount = 0;

    std::optional<Subscription> later;
    const Subscription earlier = event.Subscribe([&later] { later.reset(); });
    later = event.Subscribe([&laterCallCount] { ++laterCallCount; });

    event.Notify();
    event.Notify();

    REQUIRE(laterCallCount == 0);
}

TEST_CASE("알림 도중 새로 구독한 처리기는 다음 알림부터 호출된다")
{
    Event<> event;
    int addedCallCount = 0;

    std::optional<Subscription> added;
    const Subscription adder = event.Subscribe(
        [&]
        {
            if (!added)
            {
                added = event.Subscribe([&addedCallCount] { ++addedCallCount; });
            }
        });

    event.Notify();
    REQUIRE(addedCallCount == 0);

    event.Notify();
    REQUIRE(addedCallCount == 1);
}
