#include "Features/DiscoveryLog.h"

namespace CellTracking
{

DiscoveryLog::DiscoveryLog(CellTracker& tracker)
    : _centerSubscription(
          tracker.CenterCellChanged.Subscribe([this](CellCoord center) { OnCenterCellChanged(center); }))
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

void DiscoveryLog::OnCenterCellChanged(CellCoord center)
{
    const bool isFirstVisit = _discoveredCells.insert(center).second;
    if (isFirstVisit)
    {
        CellDiscovered.Notify(center);
    }
}

} // namespace CellTracking
