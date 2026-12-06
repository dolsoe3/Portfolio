#include "Loading/ResultQueue.h"

#include "TestPrinters.h"

#include <catch2/catch_test_macros.hpp>

#include <optional>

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
