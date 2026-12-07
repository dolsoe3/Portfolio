#include "Features/RegionWatcher.h"

#include <utility>

namespace CellTracking
{

RegionWatcher::RegionWatcher(CellTracker& tracker, CellLoader& loader)
    : _loader(loader)
    , _centerSubscription(tracker.SubscribeCenterCellChanged([this](CellCoord center) { OnCenterCellChanged(center); }))
    , _appliedSubscription(loader.SubscribeCellApplied([this](CellCoord cell, const CellContent& content)
                                                       { OnCellApplied(cell, content); }))
{
}

const std::optional<std::string>& RegionWatcher::CurrentRegion() const
{
    return _currentRegion;
}

Subscription RegionWatcher::SubscribeRegionEntered(std::function<void(const std::string&)> handler)
{
    return _regionEntered.Subscribe(std::move(handler));
}

void RegionWatcher::OnCenterCellChanged(CellCoord center)
{
    if (const CellContent* content = _loader.FindContent(center))
    {
        _waitingCenter.reset();
        Judge(content->RegionName);
        return;
    }

    // 이전에 기다리던 칸이 있어도 덮어쓴다. 지금 중심이 아닌 칸의 지역은 판정할 이유가 없다.
    _waitingCenter = center;
}

void RegionWatcher::OnCellApplied(CellCoord cell, const CellContent& content)
{
    if (_waitingCenter != cell)
    {
        return;
    }

    _waitingCenter.reset();
    Judge(content.RegionName);
}

void RegionWatcher::Judge(const std::string& regionName)
{
    if (_currentRegion == regionName)
    {
        return;
    }

    _currentRegion = regionName;
    _regionEntered.Notify(regionName);
}

} // namespace CellTracking
