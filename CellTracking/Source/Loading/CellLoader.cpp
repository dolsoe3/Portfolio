#include "Loading/CellLoader.h"

#include <cassert>
#include <optional>
#include <utility>

namespace CellTracking
{

CellLoader::CellLoader(CellTracker& tracker, ICellDataProvider& provider)
    : _provider(provider)
    , _results(std::make_shared<ResultQueue>())
    , _cellSetSubscription(tracker.SubscribeCellSetChanged([this](const CellSetDiff& diff) { OnCellSetChanged(diff); }))
{
}

int CellLoader::ApplyPendingResults(int maxCount)
{
    assert(maxCount >= 0);

    const bool wasReady = IsReady();
    int appliedCount = 0;
    while (appliedCount < maxCount)
    {
        std::optional<LoadResult> result = _results->TryPop();
        if (!result)
        {
            break;
        }

        // 칸이 아직 필요한지만 보면, 제거됐다 다시 추가된 칸에 옛 요청의 결과가 먼저 와도 걸러지지 않는다.
        // 그래서 요청 번호로 본다.
        const auto pending = _pendingRequests.find(result->Cell);
        if (pending == _pendingRequests.end() || pending->second != result->Request)
        {
            ++_stats.Discarded;
            continue;
        }
        _pendingRequests.erase(pending);

        const auto [applied, isInserted] = _appliedContents.insert_or_assign(result->Cell, std::move(result->Content));
        assert(isInserted);
        ++_stats.Applied;
        ++appliedCount;
        _cellApplied.Notify(applied->first, applied->second);
    }

    NotifyIfBecameReady(wasReady);
    return appliedCount;
}

bool CellLoader::IsReady() const
{
    return _pendingRequests.empty();
}

const CellContent* CellLoader::FindContent(CellCoord cell) const
{
    const auto found = _appliedContents.find(cell);
    return found != _appliedContents.end() ? &found->second : nullptr;
}

LoaderStats CellLoader::Stats() const
{
    return _stats;
}

Subscription CellLoader::SubscribeCellApplied(std::function<void(CellCoord, const CellContent&)> handler)
{
    return _cellApplied.Subscribe(std::move(handler));
}

Subscription CellLoader::SubscribeCellReleased(std::function<void(CellCoord)> handler)
{
    return _cellReleased.Subscribe(std::move(handler));
}

Subscription CellLoader::SubscribeBecameReady(std::function<void()> handler)
{
    return _becameReady.Subscribe(std::move(handler));
}

void CellLoader::OnCellSetChanged(const CellSetDiff& diff)
{
    const bool wasReady = IsReady();

    // 해제를 먼저 한다. 순간 이동처럼 많이 바뀔 때 옛 칸을 먼저 비워야 메모리가 겹쳐 늘지 않는다.
    for (const CellCoord cell : diff.Removed)
    {
        // 아직 기다리던 칸이면 기록만 지운다. 늦게 오는 결과는 적용할 때 버려진다.
        if (_pendingRequests.erase(cell) > 0)
        {
            continue;
        }
        if (_appliedContents.erase(cell) > 0)
        {
            ++_stats.Released;
            _cellReleased.Notify(cell);
        }
    }

    for (const CellCoord cell : diff.Added)
    {
        assert(!_pendingRequests.contains(cell) && !_appliedContents.contains(cell));

        const RequestId request = _nextRequestId++;
        _pendingRequests.emplace(cell, request);
        ++_stats.Requested;
        _provider.Request(cell, request, _results);
    }

    NotifyIfBecameReady(wasReady);
}

void CellLoader::NotifyIfBecameReady(bool wasReady)
{
    if (!wasReady && IsReady())
    {
        _becameReady.Notify();
    }
}

} // namespace CellTracking
