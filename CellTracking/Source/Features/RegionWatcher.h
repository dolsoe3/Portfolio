#pragma once

#include "Core/CellCoord.h"
#include "Core/Event.h"
#include "Loading/CellContent.h"
#include "Loading/CellLoader.h"
#include "Tracking/CellTracker.h"

#include <functional>
#include <optional>
#include <string>

namespace CellTracking
{

// 중심 칸의 지역 이름을 보고, 이름이 바뀔 때만 지역 진입을 알린다.
//
// 중심 칸 변경은 추적기가 바로 알리지만 그 칸의 데이터는 로더가 나중에 적용한다.
// 그래서 데이터가 이미 있으면 바로 판정하고, 없으면 그 칸이 적용될 때 판정한다.
// 기다리는 사이 중심 칸이 또 바뀌면 이전 칸은 버리고 새 칸을 기다린다.
// 걸어서 옆 칸으로 가면 대개 바로 판정되고, 순간 이동하면 기다린다.
class RegionWatcher
{
public:
    RegionWatcher(CellTracker& tracker, CellLoader& loader);

    // 구독 처리기가 this를 잡고 있고, 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    RegionWatcher(const RegionWatcher&) = delete;
    RegionWatcher& operator=(const RegionWatcher&) = delete;

    // 아직 판정한 적이 없으면 비어 있다.
    [[nodiscard]] const std::optional<std::string>& CurrentRegion() const;

    // 다른 지역에 들어서면 처리기를 부른다. 인자는 새 지역 이름이다.
    [[nodiscard]] Subscription SubscribeRegionEntered(std::function<void(const std::string&)> handler);

private:
    void OnCenterCellChanged(CellCoord center);
    void OnCellApplied(CellCoord cell, const CellContent& content);
    void Judge(const std::string& regionName);

    Event<const std::string&> _regionEntered;

    const CellLoader& _loader;
    std::optional<std::string> _currentRegion;

    // 데이터를 기다리는 중심 칸. 기다리는 칸은 늘 하나다.
    std::optional<CellCoord> _waitingCenter;

    Subscription _centerSubscription;
    Subscription _appliedSubscription;
};

} // namespace CellTracking
