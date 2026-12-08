#include "Core/CellCoord.h"

#include "TestPrinters.h"

#include <catch2/catch_test_macros.hpp>

using namespace CellTracking;

TEST_CASE("칸 사이 거리는 가로와 세로 차이 중 큰 쪽이다")
{
    REQUIRE(ChebyshevDistance(CellCoord{0, 0}, CellCoord{0, 0}) == 0);
    REQUIRE(ChebyshevDistance(CellCoord{0, 0}, CellCoord{3, 1}) == 3);
    REQUIRE(ChebyshevDistance(CellCoord{0, 0}, CellCoord{-1, 4}) == 4);
}

TEST_CASE("대각선 이웃 칸도 거리 1이다")
{
    REQUIRE(ChebyshevDistance(CellCoord{5, 5}, CellCoord{6, 6}) == 1);
    REQUIRE(ChebyshevDistance(CellCoord{5, 5}, CellCoord{4, 6}) == 1);
}
