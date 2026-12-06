#pragma once

#include "Core/CellCoord.h"

#include <vector>

namespace CellTracking
{

// 활성 칸 집합이 한 번 바뀐 내용.
// 두 목록 모두 아래 행부터, 같은 행에서는 왼쪽부터 정렬되어 있다.
struct CellSetDiff
{
    // 새로 필요해진 칸.
    std::vector<CellCoord> Added;

    // 유지 반경을 벗어나 필요 없어진 칸.
    std::vector<CellCoord> Removed;

    // 순간 이동으로 생긴 변화인가. 받는 쪽이 "새 칸이 다 준비될 때까지 기다리기" 같은 처리를 고를 수 있게 한다.
    bool IsJump = false;

    [[nodiscard]] bool IsEmpty() const
    {
        return Added.empty() && Removed.empty();
    }
};

} // namespace CellTracking
