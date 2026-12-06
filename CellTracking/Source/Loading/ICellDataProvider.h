#pragma once

#include "Core/CellCoord.h"
#include "Loading/ResultQueue.h"

#include <memory>

namespace CellTracking
{

// 요청받은 칸의 데이터를 결과 대기열에 넣어 준다.
// 데이터를 언제 어디서 읽는지는 구현마다 다르다. 로더는 그 차이를 모른다.
class ICellDataProvider
{
public:
    virtual ~ICellDataProvider() = default;

    // 결과는 나중에, 다른 스레드에서 넣을 수도 있다.
    // 대기열은 shared_ptr로 받는다. 요청한 로더가 먼저 사라져도 늦게 끝난 작업이 넣을 곳이 남는다.
    virtual void Request(CellCoord cell, RequestId request, std::shared_ptr<ResultQueue> results) = 0;
};

} // namespace CellTracking
