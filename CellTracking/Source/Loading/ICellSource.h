#pragma once

#include "Core/CellCoord.h"
#include "Loading/CellContent.h"

namespace CellTracking
{

// 칸 데이터를 읽는 곳. 실제 게임이라면 파일이나 패키지다.
//
// 작업 스레드에서 불릴 수 있다. 구현은 읽는 동안 다른 스레드가 바꾸지 않는 데이터만 써야 한다.
class ICellSource
{
public:
    virtual ~ICellSource() = default;

    [[nodiscard]] virtual CellContent Read(CellCoord cell) const = 0;
};

} // namespace CellTracking
