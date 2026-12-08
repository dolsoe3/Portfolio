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
    // 가정: 로더는 이 감시자보다 오래 산다.
    // 어기면: 중심 칸이 바뀔 때 해제된 로더를 읽는다.
    //         적용 알림 구독은 풀려도 안전하지만, 로더 참조는 추적기 알림 안에서 쓴다.
    // 필요해지면: 로더를 shared_ptr로 관리하고 여기서는 weak_ptr로 들고 있는다.
    //
    // 가정: 추적기가 첫 위치를 받기 전에 만든다.
    // 어기면: 다음 중심 칸 변경 전까지 지역이 비어 있다. 데이터가 이미 적용되어 있어도 판정하지 않는다.
    // 필요해지면: 만들 때 추적기에 중심 칸이 있으면 OnCenterCellChanged를 한 번 부른다.
    //             아직 구독한 쪽이 없으니 알림은 받는 쪽 없이 지나가고 지역만 채워진다.
    RegionWatcher(CellTracker& tracker, CellLoader& loader);

    // 구독 처리기가 this를 잡고 있고, 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    RegionWatcher(const RegionWatcher&) = delete;
    RegionWatcher& operator=(const RegionWatcher&) = delete;

    // 아직 판정한 적이 없으면 비어 있다.
    [[nodiscard]] const std::optional<std::string>& CurrentRegion() const;

    // 다른 지역에 들어서면 처리기를 부른다. 인자는 새 지역 이름이다.
    // 진입은 두 경로로 알린다. 새 중심 칸의 데이터가 이미 있으면(걸어서 들어선 경우가 흔하다) 추적기의 중심 칸 알림
    // 안에서 바로 알린다. 없으면(멀리 순간 이동한 경우) 그 칸이 적용될 때 로더의 적용 알림 안에서 알린다.
    // 뒤 경로의 처리기 안에서 추적기를 움직여 지역이 또 바뀌면, 이번 알림이 모든 처리기에 끝난 뒤 마지막 지역으로
    // 다시 알린다. 그 사이 CurrentRegion()은 이미 바뀐 지역을 돌려준다.
    //
    // 가정: 바로 알린 진입의 처리기 안에서는 추적기를 움직이지 않는다.
    // 어기면: 추적기가 알리는 중이라 Update·Teleport를 무시하고 CallInsideHandlerIgnored 경고를 알린다.
    //         추적기는 목적지를 기억하지 않는다. 다음 Update가 주기를 기다리지 않고 확인하므로, 부르는 쪽이 그때
    //         목적지를 넘기면 한 프레임 늦게 옮겨진다.
    // 필요해지면: 추적기가 처리기 안에서 온 호출을 위치와 함께 기록해 두고 알림이 끝난 뒤 처리한다
    //             (CellTracker::Update 주석).
    //
    // 가정: 처리기들이 지역을 서로 번갈아 바꾸지 않는다. 예: A에 들어서면 B로, B에 들어서면 A로 옮긴다.
    // 어기면: 두 지역의 중심 칸 데이터가 이미 적용되어 있으면 다시 알리기를 끝없이 되풀이해 돌아오지 않는다.
    //         데이터가 아직 없으면 칸이 적용될 때마다 두 지역을 오가며 알림이 계속된다.
    // 필요해지면: 한 번의 판정에서 다시 알리는 횟수에 상한을 두고, 넘으면 더 알리지 않고 경고로 알린다.
    //             이 감시자에는 아직 경고 알림이 없으므로 새로 둔다.
    [[nodiscard]] Subscription SubscribeRegionEntered(std::function<void(const std::string&)> handler);

private:
    void OnCenterCellChanged(CellCoord center);
    void OnCellApplied(CellCoord cell, const CellContent& content);

    // 가정: 모든 칸에 지역 이름이 있다.
    // 어기면: 빈 이름을 지역 하나로 보고 진입을 알린다. 읽기에 실패해 빈 데이터가 적용된 칸이 그렇다.
    // 필요해지면: 빈 이름은 판정하지 않고 지금 지역을 그대로 둔다.
    void Judge(const std::string& regionName);

    Event<const std::string&> _regionEntered;

    const CellLoader& _loader;
    std::optional<std::string> _currentRegion;

    // 데이터를 기다리는 중심 칸. 기다리는 칸은 늘 하나다.
    std::optional<CellCoord> _waitingCenter;

    // 지역 진입을 알리는 중인가. 이때 바뀐 지역은 알림이 끝난 뒤 알린다.
    bool _isNotifying = false;

    // this를 잡은 구독은 맨 뒤에 둔다. 멤버는 선언의 역순으로 없어지므로 구독이 먼저 풀리고 기록이 그 뒤에 없어진다.
    Subscription _centerSubscription;
    Subscription _appliedSubscription;
};

} // namespace CellTracking
