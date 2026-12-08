#pragma once

#include "Core/CellCoord.h"
#include "Core/Event.h"
#include "Loading/CellContent.h"
#include "Loading/ICellDataProvider.h"
#include "Loading/ResultQueue.h"
#include "Tracking/CellSetDiff.h"
#include "Tracking/CellTracker.h"

#include <deque>
#include <functional>
#include <memory>
#include <unordered_map>

namespace CellTracking
{

// 횟수 기록. 테스트와 측정에 쓴다.
struct LoaderStats
{
    int Requested = 0;
    int Applied = 0;
    int Discarded = 0;
    int Released = 0;
};

// 로더가 무시하거나 바로잡고 넘어간 잘못된 호출.
enum class LoaderWarning
{
    // 이 로더의 적용·해제·준비 완료 알림 처리기 안에서 ApplyPendingResults를 불렀다. 호출을 무시했다.
    ApplyInsideHandlerIgnored,

    // ApplyPendingResults에 음수 개수를 넘겼다. 0으로 보았다.
    NegativeMaxCountTreatedAsZero,
};

// 추적기의 칸 집합 변경을 받아 칸 데이터를 요청하고, 도착한 결과를 적용하고, 필요 없어진 칸을 해제한다.
//
// - 적용은 ApplyPendingResults()를 부를 때만 한다. 이 함수를 부르는 스레드가 곧 적용 스레드다
// - 결과는 요청 번호가 지금 기다리는 번호와 같을 때만 적용한다. 그 밖의 결과는 버린다
// - 데이터를 어디서 가져오는지는 공급자가 정한다. 공급자를 바꿔도 이 클래스와 알림 순서는 그대로다
// - 이 로더의 알림 처리기가 추적기를 움직여도 된다. 그 칸 집합 변경은 하던 일(지금 보내는 알림)이 끝난 뒤
//   차례대로 처리한다. 알리는 중인 칸 데이터를 지우지 않고, 처리기마다 적용 → 해제 순서가 지켜진다.
//   그 전까지 IsReady()와 FindContent()는 움직이기 전의 칸 집합을 기준으로 답한다(IsReady 주석)
//
// 이 클래스는 한 스레드에서만 쓴다.
//
// 가정: 이 로더의 알림 처리기 안에서 이 로더를 없애지 않는다.
// 어기면: 알림이 돌아온 뒤 해제된 멤버를 쓴다(Event 주석).
// 필요해지면: 없애는 일을 프레임 끝으로 미룬다.
class CellLoader
{
public:
    // 추적기의 알림을 구독한다. 공급자는 이 로더보다 오래 살아야 한다.
    //
    // 가정: 추적기가 첫 위치를 받기 전에 만든다.
    // 어기면: 이미 활성인 칸은 요청하지 않는다. 그 칸들은 데이터 없이 남고, 기다리는 요청이 없으니 IsReady()는 true다.
    //         다음 칸 집합 변경부터 새로 추가된 칸만 요청한다.
    // 필요해지면: 만들 때 추적기의 ActiveCells()를 추가된 칸으로 보고 요청한다.
    CellLoader(CellTracker& tracker, ICellDataProvider& provider);

    // 구독 처리기가 this를 잡고 있고, 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    CellLoader(const CellLoader&) = delete;
    CellLoader& operator=(const CellLoader&) = delete;

    // 도착한 결과를 최대 maxCount개 적용하고, 적용한 개수를 돌려준다. 버린 결과는 세지 않는다.
    // 한 프레임에 적용할 양을 나누려고 개수를 받는다. 음수는 0으로 보고 NegativeMaxCountTreatedAsZero 경고를 알린다.
    //
    // 가정: 이 로더의 적용·해제·준비 완료 알림 처리기 안에서 부르지 않는다.
    // 어기면: 호출을 무시하고 0을 돌려주며 ApplyInsideHandlerIgnored 경고를 알린다.
    //         그대로 처리하면 알림 도중에 같은 알림을 다시 보내게 되어 받는 순서가 어긋난다(Event 주석).
    //         남은 결과는 대기열에 그대로 있어 다음 호출 때 적용된다.
    // 필요해지면: 처리기 안에서 온 호출의 개수를 더해 두고, 하던 일이 끝난 뒤 그만큼 더 적용한다.
    int ApplyPendingResults(int maxCount);

    // 활성 칸이 모두 적용되었는가.
    //
    // 가정: 이 로더의 알림 처리기 안에서 추적기를 움직인 직후에는 이 값으로 판단하지 않는다.
    // 어기면: 그 변경은 알림이 끝난 뒤 처리하므로 아직 반영되지 않은 값을 돌려준다.
    //         새 칸은 아직 요청 전이라 데이터가 없어도 true일 수 있다. 알림이 끝나면 false로 바뀐다.
    // 필요해지면: 대기열의 칸 집합 변경을 차례로 합쳐 새로 요청할 칸이 남으면 준비되지 않은 것으로 본다.
    [[nodiscard]] bool IsReady() const;

    // 적용된 칸의 데이터. 아직 적용되지 않았거나 활성 칸이 아니면 nullptr.
    // 돌려준 포인터는 그 칸이 해제되거나 이 로더가 사라지면 무효다. 프레임을 넘겨 들고 있지 말고 필요할 때 다시 찾는다.
    [[nodiscard]] const CellContent* FindContent(CellCoord cell) const;

    [[nodiscard]] LoaderStats Stats() const;

    // 칸 데이터가 적용되면 처리기를 부른다.
    [[nodiscard]] Subscription SubscribeCellApplied(std::function<void(CellCoord, const CellContent&)> handler);

    // 적용되었던 칸이 해제되면 처리기를 부른다. 적용 전에 필요 없어진 칸은 알리지 않는다.
    [[nodiscard]] Subscription SubscribeCellReleased(std::function<void(CellCoord)> handler);

    // 준비되지 않은 상태에서 준비된 상태로 바뀌면 처리기를 부른다.
    // 순간 이동 뒤 "새 칸이 다 올 때까지 기다리기"에 쓴다.
    // 처리기 안에서 추적기를 움직이면 그 변경은 알림이 끝난 뒤 처리한다. 그 처리로 준비되지 않았다가
    // 다시 준비되어도 처리기는 그 사이를 보지 못했으므로 다시 알리지 않는다.
    // 그래서 처리기 안에서 순간 이동했으면, 다시 기다릴지는 알림이 끝난 뒤 IsReady()로 정한다(IsReady 주석).
    [[nodiscard]] Subscription SubscribeBecameReady(std::function<void()> handler);

    // 잘못된 호출을 무시하거나 바로잡으면 처리기를 부른다. 로그를 남길지 메시지를 띄울지는 받는 쪽이 정한다.
    //
    // 가정: 이 처리기 안에서는 이 로더의 ApplyPendingResults를 부르지 않는다.
    // 어기면: 경고 알림이 경고 알림 안에서 다시 나갈 수 있고, 그러면 Event의 assert에 걸린다.
    // 필요해지면: 경고를 알리는 중에 생긴 경고는 다시 알리지 않고 건너뛴다.
    [[nodiscard]] Subscription SubscribeWarning(std::function<void(LoaderWarning)> handler);

private:
    void OnCellSetChanged(const CellSetDiff& diff);
    void ProcessQueuedDiffs();
    void ProcessCellSetDiff(const CellSetDiff& diff);
    void NotifyIfBecameReady(bool wasReady);

    // 알림은 이 클래스만 보낸다. 바깥에는 구독 함수만 연다.
    Event<CellCoord, const CellContent&> _cellApplied;
    Event<CellCoord> _cellReleased;
    Event<> _becameReady;
    Event<LoaderWarning> _warning;

    ICellDataProvider& _provider;
    std::shared_ptr<ResultQueue> _results;

    // 요청했지만 아직 적용하지 않은 칸과 그 요청 번호.
    std::unordered_map<CellCoord, RequestId> _pendingRequests;
    std::unordered_map<CellCoord, CellContent> _appliedContents;
    RequestId _nextRequestId = 1;
    LoaderStats _stats;

    // 상태를 바꾸거나 알리는 중인가.
    // 이때 온 칸 집합 변경은 바로 처리하지 않고 대기열에 두었다가, 하던 일이 끝나면 들어온 순서대로 처리한다.
    bool _isBusy = false;
    std::deque<CellSetDiff> _queuedDiffs;

    // 마지막에 둔다. 가장 먼저 사라져 구독을 풀고, 그다음에 나머지 멤버가 사라진다.
    Subscription _cellSetSubscription;
};

} // namespace CellTracking
