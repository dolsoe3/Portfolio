#include "Loading/StreamingProvider.h"

#include <cassert>
#include <utility>

namespace CellTracking
{

StreamingProvider::StreamingProvider(std::shared_ptr<const ICellSource> source, IJobRunner& jobRunner)
    : _source(std::move(source))
    , _jobRunner(jobRunner)
{
    assert(_source);
}

void StreamingProvider::Request(CellCoord cell, RequestId request, std::shared_ptr<ResultQueue> results)
{
    if (!_source)
    {
        // 작업에 넘기면 작업 스레드가 null을 역참조한다.
        results->Push(LoadResult{cell, request, CellContent{}});
        return;
    }

    // 작업은 읽는 곳과 결과 대기열만 잡는다. 로더나 추적기는 가리키지 않는다.
    _jobRunner.Submit([source = _source, cell, request, results = std::move(results)]
                      { results->Push(LoadResult{cell, request, source->Read(cell)}); });
}

} // namespace CellTracking
