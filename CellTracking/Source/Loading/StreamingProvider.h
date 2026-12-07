#pragma once

#include "Loading/ICellDataProvider.h"
#include "Loading/ICellSource.h"
#include "Loading/IJobRunner.h"

#include <memory>

namespace CellTracking
{

// 요청이 올 때마다 그 칸만 작업 실행기에서 읽는다.
// 메모리는 주변 칸만큼만 쓰지만, 결과가 늦게 도착할 수 있다.
class StreamingProvider final : public ICellDataProvider
{
public:
    // 작업 실행기는 이 공급자보다 오래 살아야 한다.
    // 읽는 곳은 shared_ptr로 받는다. 이 공급자가 사라진 뒤 끝나는 작업도 읽는 곳을 쓸 수 있다.
    // 비어 있는 읽는 곳은 코드 실수라 Debug에서는 assert로 멈춘다.
    // Release에서는 작업을 넣지 않고, 요청마다 읽기에 실패한 칸처럼 빈 데이터를 바로 결과로 넣는다.
    StreamingProvider(std::shared_ptr<const ICellSource> source, IJobRunner& jobRunner);

    void Request(CellCoord cell, RequestId request, std::shared_ptr<ResultQueue> results) override;

private:
    std::shared_ptr<const ICellSource> _source;
    IJobRunner& _jobRunner;
};

} // namespace CellTracking
