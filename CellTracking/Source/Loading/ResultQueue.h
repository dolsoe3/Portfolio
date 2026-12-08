#pragma once

#include "Core/CellCoord.h"
#include "Loading/CellContent.h"

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>

namespace CellTracking
{

// 칸 데이터 요청마다 붙는 번호. 늦게 도착한 결과가 지금 기다리는 요청의 것인지 가린다.
using RequestId = std::uint64_t;

struct LoadResult
{
    CellCoord Cell;
    RequestId Request = 0;
    CellContent Content;
};

// 작업 스레드가 넣고 적용 스레드(로더의 ApplyPendingResults를 부르는 스레드)가 꺼내는 결과 대기열.
// 두 스레드가 같이 만지는 곳이라 넣기·꺼내기를 잠금으로 감싼다.
class ResultQueue
{
public:
    void Push(LoadResult result)
    {
        const std::scoped_lock lock(_mutex);
        _results.push_back(std::move(result));
    }

    // 먼저 들어온 결과부터 하나 꺼낸다. 비어 있으면 비어 있는 값을 돌려준다.
    [[nodiscard]] std::optional<LoadResult> TryPop()
    {
        const std::scoped_lock lock(_mutex);
        if (_results.empty())
        {
            return std::nullopt;
        }
        LoadResult result = std::move(_results.front());
        _results.pop_front();
        return result;
    }

private:
    std::mutex _mutex;
    std::deque<LoadResult> _results;
};

} // namespace CellTracking
