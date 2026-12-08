#include "Loading/ResultQueue.h"

#include "TestPrinters.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <numeric>
#include <optional>
#include <thread>
#include <vector>

using namespace CellTracking;

TEST_CASE("결과 대기열은 먼저 넣은 결과부터 꺼낸다")
{
    ResultQueue queue;
    queue.Push(LoadResult{CellCoord{1, 0}, 1, {}});
    queue.Push(LoadResult{CellCoord{2, 0}, 2, {}});

    const std::optional<LoadResult> first = queue.TryPop();
    const std::optional<LoadResult> second = queue.TryPop();

    REQUIRE(first.has_value());
    REQUIRE(first->Cell == CellCoord{1, 0});
    REQUIRE(second.has_value());
    REQUIRE(second->Cell == CellCoord{2, 0});
}

TEST_CASE("빈 결과 대기열에서 꺼내면 빈 값이다")
{
    ResultQueue queue;

    REQUIRE_FALSE(queue.TryPop().has_value());
}

// 다른 테스트는 작업이 끝나길 기다린 뒤에 꺼내, 넣기와 꺼내기가 겹치지 않는다. 여기서는 일부러 겹친다.
// 잠금이 빠지면 ThreadSanitizer 빌드가 잡는다. 다른 빌드에서는 결과를 잃거나 멈출 수 있다.
TEST_CASE("다른 스레드가 넣는 동안 꺼내도 결과를 잃지 않고 넣은 순서대로 꺼낸다")
{
    constexpr RequestId resultCount = 1000;
    ResultQueue queue;
    std::atomic<bool> isPushDone{false};

    std::thread producer(
        [&]
        {
            for (RequestId request = 0; request < resultCount; ++request)
            {
                queue.Push(LoadResult{CellCoord{}, request, {}});
            }
            isPushDone = true;
        });

    // 넣기가 끝났다는 표시를 본 뒤 한 번 더 비운다. 표시 전에 넣은 결과는 그때 모두 보인다.
    std::vector<RequestId> popped;
    bool wasPushDone = false;
    while (!wasPushDone)
    {
        wasPushDone = isPushDone.load();
        while (std::optional<LoadResult> result = queue.TryPop())
        {
            popped.push_back(result->Request);
        }
    }
    producer.join();

    std::vector<RequestId> expected(resultCount);
    std::iota(expected.begin(), expected.end(), RequestId{0});
    REQUIRE(popped == expected);
}
