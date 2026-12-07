#include "Features/DiscoveryLog.h"

#include <utility>

namespace CellTracking
{

DiscoveryLog::DiscoveryLog(CellTracker& tracker)
    : _centerSubscription(tracker.SubscribeCenterCellChanged([this](CellCoord center) { OnCenterCellChanged(center); }))
{
}

bool DiscoveryLog::IsDiscovered(CellCoord cell) const
{
    return _discoveredCells.contains(cell);
}

std::size_t DiscoveryLog::DiscoveredCount() const
{
    return _discoveredCells.size();
}

Subscription DiscoveryLog::SubscribeCellDiscovered(std::function<void(CellCoord)> handler)
{
    return _cellDiscovered.Subscribe(std::move(handler));
}

void DiscoveryLog::OnCenterCellChanged(CellCoord center)
{
    const bool isFirstVisit = _discoveredCells.insert(center).second;
    if (isFirstVisit)
    {
        _cellDiscovered.Notify(center);
    }
}

} // namespace CellTracking
