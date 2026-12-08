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

// 추적기가 무시하거나 바로잡고 넘어간 잘못.
enum class TrackerWarning
{
    // 이 추적기의 알림 처리기 안에서 Update나 Teleport를 불렀다.
    CallInsideHandlerIgnored,

    // 잘못된 설정을 받아 CorrectedConfig()로 바로잡아 쓰고 있다. 첫 Update 또는 Teleport 때 한 번 알린다.
    InvalidConfigCorrected,

    // Update에 음수 경과 시간을 넘겼다. 0으로 보았다.
    NegativeElapsedTreatedAsZero,

    // Update나 Teleport에 NaN 위치를 넘겼다. 호출을 무시했다.
    InvalidPositionIgnored,
};

// 추적 대상의 위치를 주기적으로 확인해 중심 칸과 활성 칸 집합을 갱신하고, 바뀌면 알린다.
//
// 누가 알림을 듣는지, 칸에 어떤 데이터가 있는지는 모른다.
// 데이터를 불러오는 쪽이 이 알림을 구독한다. 그래서 추적과 로드가 서로를 직접 부르지 않는다.
//
// 가정: 이 추적기의 알림 처리기 안에서 이 추적기를 없애지 않는다.
// 어기면: 알림이 돌아온 뒤 해제된 멤버를 쓴다(Event 주석).
// 필요해지면: 없애는 일을 프레임 끝으로 미룬다.
class CellTracker
{
public:
    // 설정은 만들기 전에 Validate()로 확인한다.
    // 확인하지 않고 잘못된 설정을 넘기면 멈추지 않고 CorrectedConfig()로 바로잡아 쓴다.
    // 그 사실은 첫 Update 또는 Teleport 때 InvalidConfigCorrected 경고로 알린다. 만드는 중에는 아직 구독한 쪽이 없다.
    CellTracker(GridLayout layout, TrackerConfig config);

    // 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    CellTracker(const CellTracker&) = delete;
    CellTracker& operator=(const CellTracker&) = delete;

    // 경과 시간이 확인 주기만큼 쌓였을 때만 위치를 확인한다. 첫 확인은 기다리지 않는다.
    // 음수 경과 시간은 0으로 보고 NegativeElapsedTreatedAsZero 경고를 알린다. 시간이 거꾸로 가도 상태는 깨지지 않는다.
    // NaN 위치는 어느 칸인지 정할 수 없어 호출을 무시하고(경과 시간도 세지 않는다) InvalidPositionIgnored 경고를
    // 알린다. 중심 칸은 그대로 남는다.
    //
    // 가정: 이 추적기의 알림 처리기 안에서 부르지 않는다. Teleport도 같다.
    // 어기면: 호출을 무시하고 CallInsideHandlerIgnored 경고를 알린다.
    //         그대로 처리하면 바깥 알림이 끝나기 전에 상태가 바뀌어, 남은 처리기가 낡은 차이를 받는다.
    //         위치는 다음 Update가 다시 넘겨주므로, 다음 Update는 주기를 기다리지 않고 확인한다.
    //         무시한 호출이 순간 이동이었으면 그 확인에 순간 이동 표시를 붙인다.
    // 필요해지면: 처리기 안에서 온 호출을 위치와 함께 기록해 두고, 바깥 알림이 끝난 뒤 이어서 처리한다.
    void Update(WorldPosition position, std::chrono::milliseconds elapsed);

    // 순간 이동. 주기를 기다리지 않고 바로 확인한다.
    // 중심 칸이 바뀌면 알림에 순간 이동 표시를 붙인다. 같은 칸이면 알리지 않는다.
    // 알림 처리기 안에서 부를 때의 규칙과 NaN 위치를 다루는 방식은 Update와 같다.
    void Teleport(WorldPosition position);

    // 첫 확인 전에는 비어 있다.
    [[nodiscard]] std::optional<CellCoord> CenterCell() const;

    [[nodiscard]] const std::unordered_set<CellCoord>& ActiveCells() const;

    // 중심 칸이 바뀌면 처리기를 부른다. 인자는 새 중심 칸이다.
    [[nodiscard]] Subscription SubscribeCenterCellChanged(std::function<void(CellCoord)> handler);

    // 활성 칸 집합이 바뀌면 처리기를 부른다. 바뀐 것이 없으면 부르지 않는다.
    // 중심 칸 변경을 먼저 알리고 그다음에 알린다.
    [[nodiscard]] Subscription SubscribeCellSetChanged(std::function<void(const CellSetDiff&)> handler);

    // 잘못된 호출을 무시하면 처리기를 부른다. 로그를 남길지 메시지를 띄울지는 받는 쪽이 정한다.
    //
    // 가정: 이 처리기 안에서는 추적기의 Update·Teleport를 부르지 않는다.
    // 어기면: 받던 경고에 따라 다르다.
    //         CallInsideHandlerIgnored를 받던 중이면 추적기가 아직 알리는 중이라 그 호출도 무시되고,
    //         같은 경고가 경고 알림 안에서 다시 나간다.
    //         다른 경고를 받던 중이면 그 호출은 그대로 처리된다.
    //         그 호출이 또 경고를 낼 때만 경고 알림 안에서 다시 나간다.
    //         경고 알림이 안에서 다시 나가면 Debug에서는 Event의 assert에 걸린다.
    // 필요해지면: 경고를 알리는 중에 생긴 경고는 다시 알리지 않고 건너뛴다.
    [[nodiscard]] Subscription SubscribeWarning(std::function<void(TrackerWarning)> handler);

private:
    void CheckPosition(WorldPosition position, bool isJump);
    void IgnoreCallInsideHandler(bool isJump);
    void ReportConfigCorrectionOnce();

    // 알림은 이 클래스만 보낸다. 바깥에는 구독 함수만 연다.
    Event<CellCoord> _centerCellChanged;
    Event<const CellSetDiff&> _cellSetChanged;
    Event<TrackerWarning> _warning;

    GridLayout _layout;
    TrackerConfig _config;
    std::optional<CellCoord> _centerCell;
    std::unordered_set<CellCoord> _activeCells;
    std::chrono::milliseconds _sinceLastCheck{0};

    // 알림을 보내는 중인가. 이때 온 Update·Teleport는 무시한다.
    bool _isNotifying = false;

    // 무시한 호출이 있었는가. 다음 Update는 주기를 기다리지 않고 확인한다.
    bool _hasIgnoredCall = false;

    // 무시한 호출 가운데 순간 이동이 있었는가. 다음 확인에 순간 이동 표시를 붙인다.
    bool _hasIgnoredJump = false;

    // 잘못된 설정을 바로잡았는데 아직 알리지 않았는가.
    bool _hasUnreportedConfigCorrection = false;
};

} // namespace CellTracking
