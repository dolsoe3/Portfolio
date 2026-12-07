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

    // 가정: 늘 성공한다.
    // 어기면: 실패를 알릴 방법이 없다. 구현이 빈 데이터를 돌려주면 로더는 그대로 적용한다.
    // 필요해지면: 결과를 std::optional로 바꾸고, 로더가 실패한 칸을 다시 요청할지 빈 칸으로 적용할지 정한다.
    [[nodiscard]] virtual CellContent Read(CellCoord cell) const = 0;
};

} // namespace CellTracking
