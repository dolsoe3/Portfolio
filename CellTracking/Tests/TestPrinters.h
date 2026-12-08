#pragma once

#include "Core/CellCoord.h"

#include <catch2/catch_tostring.hpp>

#include <string>

// 테스트가 실패했을 때 칸 좌표를 "(2, 7)"처럼 보여 준다.
// 칸 좌표를 비교하는 테스트 파일은 이 헤더를 넣는다. TestWorld.h가 넣어 주므로 대개는 따로 넣지 않아도 된다.
// 넣은 파일과 넣지 않은 파일이 섞인 채 칸 좌표를 출력하면 단일 정의 규칙 위반이다. 컴파일러도 링커도 알려 주지 않는다.
template <>
struct Catch::StringMaker<CellTracking::CellCoord>
{
    static std::string convert(const CellTracking::CellCoord& cell)
    {
        return "(" + std::to_string(cell.X) + ", " + std::to_string(cell.Y) + ")";
    }
};
