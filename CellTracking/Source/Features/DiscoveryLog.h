#pragma once

#include "Core/CellCoord.h"
#include "Core/Event.h"
#include "Tracking/CellTracker.h"

#include <cstddef>
#include <functional>
#include <unordered_set>

namespace CellTracking
{

// 처음 들어간 칸을 발견으로 기록한다. 칸 데이터는 필요 없어 추적기만 듣는다.
class DiscoveryLog
{
public:
    explicit DiscoveryLog(CellTracker& tracker);

    [[nodiscard]] bool IsDiscovered(CellCoord cell) const;
    [[nodiscard]] std::size_t DiscoveredCount() const;

    // 처음 들어간 칸이면 처리기를 부른다.
    [[nodiscard]] Subscription SubscribeCellDiscovered(std::function<void(CellCoord)> handler);

private:
    void OnCenterCellChanged(CellCoord center);

    Event<CellCoord> _cellDiscovered;

    std::unordered_set<CellCoord> _discoveredCells;

    Subscription _centerSubscription;
};

} // namespace CellTracking
