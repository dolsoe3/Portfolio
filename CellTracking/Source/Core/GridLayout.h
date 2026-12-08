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
    //
    // 가정: 칸 수는 1 이상, 칸 크기는 0보다 크다(assert).
    // 어기면: 위치를 칸으로 바꿀 때 0으로 나누거나 칸 번호 범위가 뒤집혀 정의되지 않은 동작이 된다.
    //         바로잡을 안전한 값이 없어 추적기 설정과 달리 멈춘다. Release에서는 assert가 빠져 그대로 지나간다.
    // 필요해지면: 추적기 설정처럼 Validate()를 두고, 월드 데이터를 읽는 곳에서 검사해 알린다.
    GridLayout(WorldPosition origin, int columnCount, int rowCount, float cellSize);

    // 월드 밖 위치는 가장 가까운 가장자리 칸으로 붙인다. 무한대도 같다.
    // 추적 대상이 월드 경계를 조금 벗어나도 주변 칸 계산이 끊기지 않게 하려고.
    //
    // 가정: 위치에 NaN이 없다(assert).
    // 어기면: NaN을 정수로 바꾸게 되어 정의되지 않은 동작이 된다. 붙일 칸이 없어 바로잡지 못한다.
    //         Release에서는 assert가 빠져 그대로 지나간다. 추적기는 NaN 위치를 여기 넘기기 전에 걸러 경고로 알린다.
    // 필요해지면: 칸을 std::optional로 돌려주고, NaN이면 비워서 부르는 쪽이 다루게 한다.
    [[nodiscard]] CellCoord ToCell(WorldPosition position) const;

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
