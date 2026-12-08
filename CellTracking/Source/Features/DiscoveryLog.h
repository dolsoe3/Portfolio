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
// "들어간 칸"은 추적기가 확인할 때의 중심 칸이다.
//
// 가정: 확인 주기 동안 한 칸 넘게 움직이지 않는다.
// 어기면: 건너뛴 칸은 발견으로 기록하지 않는다.
// 필요해지면: 이전 중심과 새 중심 사이의 칸을 이어 채운다.
//             순간 이동은 이어 채우면 안 되므로, 추적기가 중심 칸 알림에 순간 이동인지를 같이 실어야 한다.
class DiscoveryLog
{
public:
    // 가정: 추적기가 첫 위치를 받기 전에 만든다.
    // 어기면: 지금 중심 칸은 떠났다가 다시 들어올 때까지 기록하지 않는다.
    // 필요해지면: 만들 때 추적기에 중심 칸이 있으면 기록한다. 아직 구독한 쪽이 없으니 알림은 받는 쪽 없이 지나간다.
    explicit DiscoveryLog(CellTracker& tracker);

    // 구독 처리기가 this를 잡고 있고, 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    DiscoveryLog(const DiscoveryLog&) = delete;
    DiscoveryLog& operator=(const DiscoveryLog&) = delete;

    [[nodiscard]] bool IsDiscovered(CellCoord cell) const;
    [[nodiscard]] std::size_t DiscoveredCount() const;

    // 처음 들어간 칸이면 처리기를 부른다.
    [[nodiscard]] Subscription SubscribeCellDiscovered(std::function<void(CellCoord)> handler);

private:
    void OnCenterCellChanged(CellCoord center);

    Event<CellCoord> _cellDiscovered;

    std::unordered_set<CellCoord> _discoveredCells;

    // this를 잡은 구독은 맨 뒤에 둔다. 멤버는 선언의 역순으로 없어지므로 구독이 먼저 풀리고 기록이 그 뒤에 없어진다.
    Subscription _centerSubscription;
};

} // namespace CellTracking
