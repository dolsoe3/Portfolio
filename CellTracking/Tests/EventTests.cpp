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

TEST_CASE("구독 중인 핸들에 다른 구독을 옮겨 넣으면 원래 구독은 풀린다")
{
    Event<> event;
    std::vector<std::string> calls;

    Subscription subscription = event.Subscribe([&calls] { calls.push_back("A"); });
    subscription = event.Subscribe([&calls] { calls.push_back("B"); });
    event.Notify();

    // A를 풀지 않았다면 A를 풀 핸들이 남지 않은 채 A가 계속 불린다.
    REQUIRE(calls == std::vector<std::string>{"B"});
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

TEST_CASE("처리기가 자기 구독을 풀어도 지금 도는 처리기는 끝까지 돈다")
{
    Event<> event;
    int callCount = 0;
    int valueSeenAfterReset = 0;

    std::optional<Subscription> self;
    self = event.Subscribe(
        [&self, &callCount, &valueSeenAfterReset, value = std::make_shared<int>(7)]
        {
            ++callCount;
            self.reset();
            // 람다가 잡은 값은 처리기가 갖고 있다. 처리기가 이미 지워졌다면 여기서 해제된 메모리를 읽는다.
            valueSeenAfterReset = *value;
        });

    event.Notify();
    event.Notify();

    REQUIRE(callCount == 1);
    REQUIRE(valueSeenAfterReset == 7);
}

TEST_CASE("처리기 안에서 발행자를 없애도 알림은 끝까지 돈다")
{
    auto event = std::make_unique<Event<>>();
    int laterCallCount = 0;
    const Subscription destroyer = event->Subscribe([&event] { event.reset(); });
    const Subscription later = event->Subscribe([&laterCallCount] { ++laterCallCount; });

    event->Notify();

    REQUIRE(event == nullptr);
    // 알림을 시작할 때 있던 처리기는 이번 알림을 받는다.
    REQUIRE(laterCallCount == 1);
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

#ifdef NDEBUG
// Debug에서는 Subscribe의 assert로 멈추는 경로라 Release에서만 확인한다.
TEST_CASE("빈 처리기는 구독하지 않는다")
{
    Event<> event;
    int callCount = 0;
    const Subscription empty = event.Subscribe(Event<>::Handler{});
    const Subscription counted = event.Subscribe([&callCount] { ++callCount; });

    // 빈 처리기를 저장했다면 부를 때 std::bad_function_call 예외가 난다.
    REQUIRE_NOTHROW(event.Notify());
    REQUIRE(callCount == 1);
}
#endif
