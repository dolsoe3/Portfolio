#include "Core/GridLayout.h"

#include "TestPrinters.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <vector>

using namespace CellTracking;

namespace
{

// 원점 (0, 0), 가로 10칸·세로 8칸, 칸 크기 100인 격자. 월드는 (0, 0)부터 (1000, 800)까지다.
// 가로와 세로를 바꿔 써도 드러나도록 정사각형으로 두지 않는다.
GridLayout MakeGrid()
{
    return GridLayout(WorldPosition{0.0f, 0.0f}, 10, 8, 100.0f);
}

} // namespace

TEST_CASE("위치를 칸 좌표로 바꾼다")
{
    const GridLayout layout = MakeGrid();

    REQUIRE(layout.ToCell(WorldPosition{250.0f, 730.0f}) == CellCoord{2, 7});
}

TEST_CASE("원점이 0이 아니면 원점에서부터 칸을 센다")
{
    const GridLayout layout(WorldPosition{-500.0f, -500.0f}, 10, 10, 100.0f);

    REQUIRE(layout.ToCell(WorldPosition{-450.0f, 50.0f}) == CellCoord{0, 5});
}

TEST_CASE("칸 경계 위의 위치는 다음 칸에 속한다")
{
    const GridLayout layout = MakeGrid();

    REQUIRE(layout.ToCell(WorldPosition{100.0f, 0.0f}) == CellCoord{1, 0});
    REQUIRE(layout.ToCell(WorldPosition{99.9f, 0.0f}) == CellCoord{0, 0});
}

TEST_CASE("월드 밖 위치는 가장자리 칸으로 붙인다")
{
    const GridLayout layout = MakeGrid();

    REQUIRE(layout.ToCell(WorldPosition{-1.0f, 5000.0f}) == CellCoord{0, 7});
    REQUIRE(layout.ToCell(WorldPosition{1.0e30f, -1.0e30f}) == CellCoord{9, 0});
    // 추적기는 NaN만 거르고 무한대는 그대로 넘긴다. 무한대도 가장자리 칸이 되어야 한다.
    const float infinity = std::numeric_limits<float>::infinity();
    REQUIRE(layout.ToCell(WorldPosition{-infinity, infinity}) == CellCoord{0, 7});
}

TEST_CASE("반경 0의 칸 목록은 중심 칸 하나다")
{
    const GridLayout layout = MakeGrid();

    REQUIRE(layout.CellsWithin(CellCoord{5, 5}, 0) == std::vector<CellCoord>{{5, 5}});
}

TEST_CASE("반경 안 칸 목록은 아래 행부터 왼쪽에서 오른쪽 순서다")
{
    const GridLayout layout = MakeGrid();

    const std::vector<CellCoord> expected = {
        {4, 4}, {5, 4}, {6, 4}, //
        {4, 5}, {5, 5}, {6, 5}, //
        {4, 6}, {5, 6}, {6, 6},
    };
    REQUIRE(layout.CellsWithin(CellCoord{5, 5}, 1) == expected);
}

TEST_CASE("반경 안 칸 목록은 월드 밖 칸을 뺀다")
{
    const GridLayout layout = MakeGrid();

    const std::vector<CellCoord> lowerLeft = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    REQUIRE(layout.CellsWithin(CellCoord{0, 0}, 1) == lowerLeft);
    const std::vector<CellCoord> upperRight = {{8, 6}, {9, 6}, {8, 7}, {9, 7}};
    REQUIRE(layout.CellsWithin(CellCoord{9, 7}, 1) == upperRight);
}

TEST_CASE("중심이 월드 밖이면 반경 안 칸 목록은 월드 안에 닿는 칸만 낸다")
{
    const GridLayout layout = MakeGrid();

    REQUIRE(layout.CellsWithin(CellCoord{-1, 5}, 1) == std::vector<CellCoord>{{0, 4}, {0, 5}, {0, 6}});
    // 반경이 월드에 닿지 않으면 빈 목록이다. 한 축만 벗어나도 그렇다.
    REQUIRE(layout.CellsWithin(CellCoord{20, 5}, 1).empty());
}

TEST_CASE("모든 칸 목록은 격자의 칸을 아래 행부터 빠짐없이 낸다")
{
    const GridLayout layout(WorldPosition{0.0f, 0.0f}, 3, 2, 10.0f);

    const std::vector<CellCoord> expected = {
        {0, 0}, {1, 0}, {2, 0}, //
        {0, 1}, {1, 1}, {2, 1},
    };
    REQUIRE(layout.AllCells() == expected);
}
