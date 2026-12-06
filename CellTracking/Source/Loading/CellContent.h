#pragma once

#include "Core/CellCoord.h"

#include <string>
#include <vector>

namespace CellTracking
{

// 칸에 놓인 오브젝트 하나.
struct PlacedObject
{
    int KindId = 0;
    WorldPosition Position;
};

// 칸 하나의 데이터.
struct CellContent
{
    std::string RegionName;
    std::vector<PlacedObject> Objects;
};

} // namespace CellTracking
