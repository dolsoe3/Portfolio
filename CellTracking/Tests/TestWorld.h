#pragma once

#include "Core/CellCoord.h"
#include "Core/GridLayout.h"
#include "TestPrinters.h"
#include "Tracking/TrackerConfig.h"

#include <chrono>

// 여러 테스트가 같이 쓰는 월드.
// 20x20칸, 칸 크기 10. 불러오는 반경 1, 유지 반경 2, 확인 주기 100ms.
namespace TestWorld
{

constexpr float CellSize = 10.0f;
constexpr std::chrono::milliseconds CheckInterval{100};

inline CellTracking::GridLayout MakeLayout()
{
    return CellTracking::GridLayout(CellTracking::WorldPosition{0.0f, 0.0f}, 20, 20, CellSize);
}

inline CellTracking::TrackerConfig MakeConfig()
{
    return CellTracking::TrackerConfig{1, 2, CheckInterval};
}

// 칸 한가운데의 월드 위치.
inline CellTracking::WorldPosition CenterOf(CellTracking::CellCoord cell)
{
    return CellTracking::WorldPosition{(static_cast<float>(cell.X) + 0.5f) * CellSize,
                                       (static_cast<float>(cell.Y) + 0.5f) * CellSize};
}

} // namespace TestWorld
