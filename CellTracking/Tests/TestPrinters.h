#pragma once

#include "Core/CellCoord.h"

#include <catch2/catch_tostring.hpp>

#include <string>

// 테스트가 실패했을 때 칸 좌표를 "(2, 7)"처럼 보여 준다.
template <>
struct Catch::StringMaker<CellTracking::CellCoord>
{
    static std::string convert(const CellTracking::CellCoord& cell)
    {
        return "(" + std::to_string(cell.X) + ", " + std::to_string(cell.Y) + ")";
    }
};
