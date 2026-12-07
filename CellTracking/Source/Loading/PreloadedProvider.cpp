#include "Loading/PreloadedProvider.h"

#include <cassert>

namespace CellTracking
{

PreloadedProvider::PreloadedProvider(const ICellSource& source, const GridLayout& layout)
{
    for (const CellCoord cell : layout.AllCells())
    {
        _contents.emplace(cell, source.Read(cell));
    }
}

void PreloadedProvider::Request(CellCoord cell, RequestId request, std::shared_ptr<ResultQueue> results)
{
    const auto found = _contents.find(cell);
    assert(found != _contents.end() && "격자 밖 칸을 요청했다");
    if (found == _contents.end())
    {
        // 결과를 넣지 않으면 로더가 이 칸을 영영 기다려 준비 완료에 이르지 못한다.
        results->Push(LoadResult{cell, request, CellContent{}});
        return;
    }

    // 읽기는 이미 끝났으니 바로 넣는다. 적용은 다른 공급자와 똑같이 로더가 정한 때에 한다.
    results->Push(LoadResult{cell, request, found->second});
}

} // namespace CellTracking
