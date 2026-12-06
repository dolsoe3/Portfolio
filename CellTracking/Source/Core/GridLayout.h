#pragma once

#include "Core/CellCoord.h"

#include <vector>

namespace CellTracking
{

// 월드를 같은 크기의 정사각형 칸으로 나눈 격자.
// 위치를 칸으로 바꾸고, 어떤 칸 주변의 칸 목록을 낸다. 칸에 무엇이 있는지는 모른다.
class GridLayout
{
public:
    // origin은 격자에서 X·Y가 가장 작은 모서리의 월드 위치다.
    GridLayout(WorldPosition origin, int columnCount, int rowCount, float cellSize);

    // 월드 밖 위치는 가장 가까운 가장자리 칸으로 붙인다.
    // 추적 대상이 월드 경계를 조금 벗어나도 주변 칸 계산이 끊기지 않게 하려고.
    [[nodiscard]] CellCoord ToCell(WorldPosition position) const;

    [[nodiscard]] bool Contains(CellCoord cell) const;

    // center에서 radius칸 안에 있는 칸들. 월드 밖 칸은 뺀다.
    // 순서는 아래 행부터, 같은 행에서는 왼쪽부터다. 순서가 정해져 있어야 알림 순서도 정해진다.
    [[nodiscard]] std::vector<CellCoord> CellsWithin(CellCoord center, int radius) const;

    // 격자의 모든 칸. 순서는 CellsWithin과 같다.
    [[nodiscard]] std::vector<CellCoord> AllCells() const;

private:
    WorldPosition _origin;
    int _columnCount = 0;
    int _rowCount = 0;
    float _cellSize = 0.0f;
};

} // namespace CellTracking
