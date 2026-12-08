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
    if (_isBusy)
    {
        _warning.Notify(LoaderWarning::ApplyInsideHandlerIgnored);
        return 0;
    }
    if (maxCount < 0)
    {
        _warning.Notify(LoaderWarning::NegativeMaxCountTreatedAsZero);
        return 0;
    }

    const bool wasReady = IsReady();
    _isBusy = true;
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

        // 같은 칸을 해제 없이 두 번 적용하지 않는다. 기다리던 요청은 칸마다 하나뿐이다.
        const auto [applied, isInserted] = _appliedContents.emplace(result->Cell, std::move(result->Content));
        assert(isInserted);
        ++_stats.Applied;
        ++appliedCount;
        _cellApplied.Notify(applied->first, applied->second);

        // 처리기가 추적기를 움직였으면 그 변경을 다음 결과를 꺼내기 전에 처리한다.
        // 그래야 떠난 칸의 남은 결과를 적용하지 않고 버린다.
        ProcessQueuedDiffs();
    }
    _isBusy = false;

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

Subscription CellLoader::SubscribeWarning(std::function<void(LoaderWarning)> handler)
{
    return _warning.Subscribe(std::move(handler));
}

void CellLoader::OnCellSetChanged(const CellSetDiff& diff)
{
    _queuedDiffs.push_back(diff);

    // 하던 일이 있으면 그 일이 끝날 때 처리된다. 지금 처리하면 알리는 중인 칸 데이터를 지울 수 있고,
    // 남은 처리기가 해제를 적용보다 먼저 받는다.
    if (_isBusy)
    {
        return;
    }

    const bool wasReady = IsReady();
    _isBusy = true;
    ProcessQueuedDiffs();
    _isBusy = false;
    NotifyIfBecameReady(wasReady);
}

void CellLoader::ProcessQueuedDiffs()
{
    assert(_isBusy);

    // 처리하는 동안 해제 알림의 처리기가 추적기를 움직이면 대기열 뒤에 더 붙는다. 비워질 때까지 돈다.
    while (!_queuedDiffs.empty())
    {
        const CellSetDiff diff = std::move(_queuedDiffs.front());
        _queuedDiffs.pop_front();
        ProcessCellSetDiff(diff);
    }
}

void CellLoader::ProcessCellSetDiff(const CellSetDiff& diff)
{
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
}

void CellLoader::NotifyIfBecameReady(bool wasReady)
{
    assert(!_isBusy);
    if (wasReady || !IsReady())
    {
        return;
    }

    // 알리는 동안에도 바쁜 상태로 둔다. 처리기가 추적기를 움직이면 그 변경은 알림이 끝난 뒤 처리하고,
    // 처리기 안에서 부른 적용은 무시한다. 바로 처리하면 처리기 안에서 다시 준비되어 같은 알림을 다시 보낼 수 있다.
    _isBusy = true;
    _becameReady.Notify();
    // 처리기는 준비된 상태를 보았고, 그 뒤 준비되지 않은 상태가 바깥에 드러난 적이 없다.
    // 그래서 아래 처리 뒤 다시 준비된 상태여도 또 알리지 않는다.
    ProcessQueuedDiffs();
    _isBusy = false;
}

} // namespace CellTracking
