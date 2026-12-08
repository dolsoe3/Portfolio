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

    // 알리는 중이면 지역만 바꿔 둔다. 처리기가 추적기를 움직여 지역이 또 바뀐 경우다.
    // 바로 알리면 같은 알림을 알림 안에서 다시 보내게 되어, 뒤에 구독한 처리기가 새 지역을 먼저 받는다.
    if (_isNotifying)
    {
        return;
    }

    // 알리는 사이 지역이 또 바뀌었으면, 알림이 끝난 뒤 마지막 지역으로 한 번 더 알린다.
    // 바뀌었다가 알리던 지역으로 돌아왔으면 다시 알리지 않는다.
    _isNotifying = true;
    std::string notifiedRegion;
    do
    {
        // 처리기가 지역을 바꿀 수 있으므로 복사해서 넘긴다.
        notifiedRegion = *_currentRegion;
        _regionEntered.Notify(notifiedRegion);
    } while (_currentRegion != notifiedRegion);
    _isNotifying = false;
}

} // namespace CellTracking
