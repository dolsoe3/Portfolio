#pragma once

#include "Core/CellCoord.h"
#include "Core/Event.h"
#include "Core/GridLayout.h"
#include "Tracking/CellSetDiff.h"
#include "Tracking/TrackerConfig.h"

#include <chrono>
#include <functional>
#include <optional>
#include <unordered_set>

namespace CellTracking
{

// 추적 대상의 위치를 주기적으로 확인해 중심 칸과 활성 칸 집합을 갱신하고, 바뀌면 알린다.
//
// 누가 알림을 듣는지, 칸에 어떤 데이터가 있는지는 모른다.
// 데이터를 불러오는 쪽이 이 알림을 구독한다. 그래서 추적과 로드가 서로를 직접 부르지 않는다.
class CellTracker
{
public:
    // 설정이 잘못되면 assert로 멈춘다. 설정은 만들기 전에 Validate()로 확인한다.
    CellTracker(GridLayout layout, TrackerConfig config);

    // 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    CellTracker(const CellTracker&) = delete;
    CellTracker& operator=(const CellTracker&) = delete;

    // 경과 시간이 확인 주기만큼 쌓였을 때만 위치를 확인한다. 첫 확인은 기다리지 않는다.
    void Update(WorldPosition position, std::chrono::milliseconds elapsed);

    // 순간 이동. 주기를 기다리지 않고 바로 확인한다.
    // 중심 칸이 바뀌면 알림에 순간 이동 표시를 붙인다. 같은 칸이면 알리지 않는다.
    void Teleport(WorldPosition position);

    // 첫 확인 전에는 비어 있다.
    [[nodiscard]] std::optional<CellCoord> CenterCell() const;

    [[nodiscard]] const std::unordered_set<CellCoord>& ActiveCells() const;

    // 중심 칸이 바뀌면 처리기를 부른다. 인자는 새 중심 칸이다.
    [[nodiscard]] Subscription SubscribeCenterCellChanged(std::function<void(CellCoord)> handler);

    // 활성 칸 집합이 바뀌면 처리기를 부른다. 바뀐 것이 없으면 부르지 않는다.
    // 중심 칸 변경을 먼저 알리고 그다음에 알린다.
    [[nodiscard]] Subscription SubscribeCellSetChanged(std::function<void(const CellSetDiff&)> handler);

private:
    void CheckPosition(WorldPosition position, bool isJump);

    // 알림은 이 클래스만 보낸다. 바깥에는 구독 함수만 연다.
    Event<CellCoord> _centerCellChanged;
    Event<const CellSetDiff&> _cellSetChanged;

    GridLayout _layout;
    TrackerConfig _config;
    std::optional<CellCoord> _centerCell;
    std::unordered_set<CellCoord> _activeCells;
    std::chrono::milliseconds _sinceLastCheck{0};
};

} // namespace CellTracking
