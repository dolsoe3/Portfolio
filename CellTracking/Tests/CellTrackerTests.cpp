#include "Tracking/CellTracker.h"

#include "TestPrinters.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <limits>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

// 구독 핸들이 이 객체의 알림을 가리킨다. 옮기면 핸들이 옛 객체를 가리키므로 복사·이동을 막아 둔다.
static_assert(!std::is_copy_constructible_v<CellTracker> && !std::is_move_constructible_v<CellTracker>);
static_assert(!std::is_copy_assignable_v<CellTracker> && !std::is_move_assignable_v<CellTracker>);

namespace
{

CellTracker MakeTracker()
{
    return CellTracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());
}

// 추적기가 보낸 알림을 받은 순서대로 모은다.
class TrackerRecorder
{
public:
    explicit TrackerRecorder(CellTracker& tracker)
        : _centerSubscription(tracker.SubscribeCenterCellChanged(
              [this](CellCoord center)
              {
                  Order.push_back("중심");
                  Centers.push_back(center);
              }))
        , _cellSetSubscription(tracker.SubscribeCellSetChanged(
              [this](const CellSetDiff& diff)
              {
                  Order.push_back("집합");
                  Diffs.push_back(diff);
              }))
    {
    }

    // 구독 처리기가 this를 잡고 있으므로 복사·이동하지 않는다.
    TrackerRecorder(const TrackerRecorder&) = delete;
    TrackerRecorder& operator=(const TrackerRecorder&) = delete;

    std::vector<std::string> Order;
    std::vector<CellCoord> Centers;
    std::vector<CellSetDiff> Diffs;

private:
    Subscription _centerSubscription;
    Subscription _cellSetSubscription;
};

// (5, 5)에서 시작해 옆 칸 (6, 5)와 10번 왕복하는 동안 받은 칸 집합 변경. 불러오는 반경은 1이다.
std::vector<CellSetDiff> RecordRoundTrips(int retainRadius)
{
    CellTracker tracker(TestWorld::MakeLayout(), TrackerConfig{1, retainRadius, TestWorld::CheckInterval});
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({5, 5}), 0ms);
    for (int i = 0; i < 10; ++i)
    {
        tracker.Update(CenterOf({6, 5}), 100ms);
        tracker.Update(CenterOf({5, 5}), 100ms);
    }
    return std::move(recorder.Diffs);
}

std::size_t CountAddedCells(const std::vector<CellSetDiff>& diffs)
{
    std::size_t addedCount = 0;
    for (const CellSetDiff& diff : diffs)
    {
        addedCount += diff.Added.size();
    }
    return addedCount;
}

} // namespace

TEST_CASE("첫 확인은 주기를 기다리지 않고 불러오는 반경 안 칸을 모두 추가로 알린다")
{
    CellTracker tracker = MakeTracker();
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({5, 5}), 0ms);

    REQUIRE(recorder.Diffs.size() == 1);
    const std::vector<CellCoord> expected = {
        {4, 4}, {5, 4}, {6, 4}, //
        {4, 5}, {5, 5}, {6, 5}, //
        {4, 6}, {5, 6}, {6, 6},
    };
    REQUIRE(recorder.Diffs[0].Added == expected);
    REQUIRE(recorder.Diffs[0].Removed.empty());
    REQUIRE_FALSE(recorder.Diffs[0].IsJump);
}

TEST_CASE("확인 주기가 지나기 전에는 칸을 넘어도 알리지 않는다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({6, 5}), 50ms);
    tracker.Update(CenterOf({6, 5}), 49ms);
    REQUIRE(recorder.Order.empty());

    tracker.Update(CenterOf({6, 5}), 1ms);
    REQUIRE(recorder.Centers == std::vector<CellCoord>{{6, 5}});
}

TEST_CASE("같은 칸 안에서 움직이면 알리지 않는다")
{
    // 칸 크기가 10이라 두 위치 모두 (5, 5) 칸이다.
    CellTracker tracker = MakeTracker();
    tracker.Update(WorldPosition{51.0f, 51.0f}, 0ms);
    TrackerRecorder recorder(tracker);

    tracker.Update(WorldPosition{58.0f, 59.0f}, 100ms);

    REQUIRE(recorder.Order.empty());
}

TEST_CASE("중심 칸이 바뀌면 새로 필요한 칸만 추가로 알린다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({6, 5}), 100ms);

    REQUIRE(recorder.Diffs.size() == 1);
    REQUIRE(recorder.Diffs[0].Added == std::vector<CellCoord>{{7, 4}, {7, 5}, {7, 6}});
    // 왼쪽 열은 중심에서 2칸 떨어져 아직 유지 반경 안이다.
    REQUIRE(recorder.Diffs[0].Removed.empty());
}

TEST_CASE("유지 반경 밖으로 벗어난 칸만 제거로 알린다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    tracker.Update(CenterOf({6, 5}), 100ms);
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({7, 5}), 100ms);

    REQUIRE(recorder.Diffs.size() == 1);
    REQUIRE(recorder.Diffs[0].Added == std::vector<CellCoord>{{8, 4}, {8, 5}, {8, 6}});
    REQUIRE(recorder.Diffs[0].Removed == std::vector<CellCoord>{{4, 4}, {4, 5}, {4, 6}});
}

TEST_CASE("경계를 왕복해도 칸은 한 번만 추가된다")
{
    // 테스트 월드와 같은 유지 반경 2.
    const std::vector<CellSetDiff> diffs = RecordRoundTrips(2);

    std::unordered_set<CellCoord> addedCells;
    std::size_t reAddedCount = 0;
    std::size_t removedCount = 0;
    for (const CellSetDiff& diff : diffs)
    {
        for (const CellCoord cell : diff.Added)
        {
            if (!addedCells.insert(cell).second)
            {
                ++reAddedCount;
            }
        }
        removedCount += diff.Removed.size();
    }

    // 처음 9칸 + 오른쪽 열 3칸. 왕복할 때마다 다시 추가되는 칸이 없다.
    REQUIRE(addedCells.size() == 12);
    REQUIRE(reAddedCount == 0);
    REQUIRE(removedCount == 0);
}

TEST_CASE("유지 반경이 불러오는 반경과 같으면 경계를 왕복할 때마다 칸을 다시 추가한다")
{
    const std::size_t sameRadiusCount = CountAddedCells(RecordRoundTrips(1));
    const std::size_t widerRadiusCount = CountAddedCells(RecordRoundTrips(2));

    // 같으면 옆 칸으로 갈 때마다 반대편 열 3칸을 지우고, 돌아오면 다시 추가한다. 처음 9칸 + 이동 20번 × 3칸.
    REQUIRE(sameRadiusCount == 69);
    // 한 칸 넓히면 처음 9칸 + 오른쪽 열 3칸뿐이다.
    REQUIRE(widerRadiusCount == 12);
}

TEST_CASE("중심 칸 변경을 칸 집합 변경보다 먼저 알린다")
{
    CellTracker tracker = MakeTracker();
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({5, 5}), 0ms);

    REQUIRE(recorder.Order == std::vector<std::string>{"중심", "집합"});
}

TEST_CASE("알림을 받을 때는 활성 칸 집합이 이미 바뀌어 있다")
{
    CellTracker tracker = MakeTracker();
    std::size_t activeCountSeen = 0;
    const Subscription subscription =
        tracker.SubscribeCellSetChanged([&](const CellSetDiff&) { activeCountSeen = tracker.ActiveCells().size(); });

    tracker.Update(CenterOf({5, 5}), 0ms);

    REQUIRE(activeCountSeen == 9);
}

TEST_CASE("순간 이동은 주기를 기다리지 않고 바로 알린다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    TrackerRecorder recorder(tracker);

    tracker.Teleport(CenterOf({15, 15}));

    REQUIRE(recorder.Diffs.size() == 1);
    REQUIRE(recorder.Diffs[0].IsJump);
    REQUIRE(recorder.Diffs[0].Added.size() == 9);
    REQUIRE(recorder.Diffs[0].Removed.size() == 9);
    REQUIRE(tracker.ActiveCells().size() == 9);
}

TEST_CASE("순간 이동도 유지 반경 안의 칸은 제거하지 않는다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    TrackerRecorder recorder(tracker);

    tracker.Teleport(CenterOf({7, 5}));

    REQUIRE(recorder.Diffs.size() == 1);
    // 6열은 새로 불러오는 범위와 겹치고, 5열은 새 중심에서 2칸이라 유지 반경 안이다. 둘 다 남는다.
    // 통째로 바꾸면 9칸을 다시 추가하겠지만, 새로 필요한 두 열 6칸만 추가한다.
    REQUIRE(recorder.Diffs[0].Added.size() == 6);
    REQUIRE(recorder.Diffs[0].Removed == std::vector<CellCoord>{{4, 4}, {4, 5}, {4, 6}});
    REQUIRE(tracker.ActiveCells().contains({5, 5}));
    REQUIRE(tracker.ActiveCells().contains({6, 5}));
}

TEST_CASE("순간 이동도 확인이므로 주기는 순간 이동부터 다시 센다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    tracker.Update(CenterOf({5, 5}), 60ms);
    tracker.Teleport(CenterOf({10, 10}));
    TrackerRecorder recorder(tracker);

    // 순간 이동 전에 쌓인 60ms를 이어 셌다면 여기서 100ms가 되어 확인한다.
    tracker.Update(CenterOf({11, 10}), 40ms);
    REQUIRE(recorder.Order.empty());

    tracker.Update(CenterOf({11, 10}), 60ms);
    REQUIRE(recorder.Centers == std::vector<CellCoord>{{11, 10}});
}

TEST_CASE("알림 처리기 안에서 부른 순간 이동은 무시하고 경고를 알린다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    std::vector<TrackerWarning> warnings;
    const Subscription warningSubscription =
        tracker.SubscribeWarning([&](TrackerWarning warning) { warnings.push_back(warning); });
    const Subscription teleportSubscription =
        tracker.SubscribeCenterCellChanged([&](CellCoord) { tracker.Teleport(CenterOf({15, 15})); });
    TrackerRecorder recorder(tracker);

    tracker.Update(CenterOf({6, 5}), 100ms);

    REQUIRE(warnings == std::vector<TrackerWarning>{TrackerWarning::CallInsideHandlerIgnored});
    // 뒤에 구독한 처리기도 바깥 알림을 끝까지 받고, 상태는 바깥 확인의 결과 그대로다.
    REQUIRE(recorder.Centers == std::vector<CellCoord>{{6, 5}});
    REQUIRE(recorder.Diffs.size() == 1);
    REQUIRE(tracker.CenterCell() == CellCoord{6, 5});
}

TEST_CASE("무시한 순간 이동은 다음 Update에서 주기를 기다리지 않고 순간 이동으로 확인한다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    Subscription teleportSubscription =
        tracker.SubscribeCenterCellChanged([&](CellCoord) { tracker.Teleport(CenterOf({15, 15})); });
    tracker.Update(CenterOf({6, 5}), 100ms);
    teleportSubscription.Reset();
    TrackerRecorder recorder(tracker);

    // 게임은 순간 이동한 위치를 다음 프레임에 넘긴다. 확인 주기는 아직 차지 않았다.
    tracker.Update(CenterOf({15, 15}), 1ms);

    REQUIRE(recorder.Centers == std::vector<CellCoord>{{15, 15}});
    REQUIRE(recorder.Diffs.size() == 1);
    REQUIRE(recorder.Diffs[0].IsJump);
}

TEST_CASE("무시한 호출에 순간 이동이 있었을 때만 다음 확인에 순간 이동 표시를 붙인다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);

    SECTION("Update만 무시했으면 주기를 기다리지 않고 확인하되 순간 이동으로 표시하지 않는다")
    {
        Subscription callSubscription =
            tracker.SubscribeCenterCellChanged([&](CellCoord) { tracker.Update(CenterOf({7, 5}), 100ms); });
        tracker.Update(CenterOf({6, 5}), 100ms);
        callSubscription.Reset();
        TrackerRecorder recorder(tracker);

        tracker.Update(CenterOf({7, 5}), 1ms);

        REQUIRE(recorder.Centers == std::vector<CellCoord>{{7, 5}});
        REQUIRE(recorder.Diffs.size() == 1);
        REQUIRE_FALSE(recorder.Diffs[0].IsJump);
    }

    SECTION("순간 이동 뒤에 Update를 무시해도 순간 이동 표시가 남는다")
    {
        Subscription callSubscription = tracker.SubscribeCenterCellChanged(
            [&](CellCoord)
            {
                tracker.Teleport(CenterOf({15, 15}));
                tracker.Update(CenterOf({15, 15}), 100ms);
            });
        tracker.Update(CenterOf({6, 5}), 100ms);
        callSubscription.Reset();
        TrackerRecorder recorder(tracker);

        tracker.Update(CenterOf({15, 15}), 1ms);

        REQUIRE(recorder.Centers == std::vector<CellCoord>{{15, 15}});
        REQUIRE(recorder.Diffs.size() == 1);
        REQUIRE(recorder.Diffs[0].IsJump);
    }
}

TEST_CASE("잘못된 설정은 바로잡아 쓰고 첫 Update 때 경고를 한 번 알린다")
{
    // 유지 반경(0)이 불러오는 반경(1)보다 작다. 그대로 쓰면 옆 칸으로 갈 때 필요한 칸까지 해제한다.
    CellTracker tracker(TestWorld::MakeLayout(), TrackerConfig{1, 0, TestWorld::CheckInterval});
    std::vector<TrackerWarning> warnings;
    const Subscription warningSubscription =
        tracker.SubscribeWarning([&](TrackerWarning warning) { warnings.push_back(warning); });

    tracker.Update(CenterOf({5, 5}), 0ms);
    tracker.Update(CenterOf({6, 5}), 100ms);
    tracker.Update(CenterOf({7, 5}), 100ms);

    REQUIRE(warnings == std::vector<TrackerWarning>{TrackerWarning::InvalidConfigCorrected});
    // 유지 반경을 1로 바로잡아 활성 칸은 늘 중심 주변 9칸이다.
    REQUIRE(tracker.ActiveCells().size() == 9);
    REQUIRE(tracker.ActiveCells().contains({6, 5}));
}

TEST_CASE("경과 시간이 음수면 0으로 보고 경고를 알린다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    std::vector<TrackerWarning> warnings;
    const Subscription warningSubscription =
        tracker.SubscribeWarning([&](TrackerWarning warning) { warnings.push_back(warning); });
    TrackerRecorder recorder(tracker);
    tracker.Update(CenterOf({6, 5}), 99ms);

    tracker.Update(CenterOf({6, 5}), -50ms);
    tracker.Update(CenterOf({6, 5}), 1ms);

    REQUIRE(warnings == std::vector<TrackerWarning>{TrackerWarning::NegativeElapsedTreatedAsZero});
    // 음수를 그대로 더했다면 쌓인 시간이 50ms라 아직 확인하지 않는다.
    REQUIRE(recorder.Centers == std::vector<CellCoord>{{6, 5}});
}

TEST_CASE("위치가 NaN이면 호출을 무시하고 경고를 알린다")
{
    CellTracker tracker = MakeTracker();
    tracker.Update(CenterOf({5, 5}), 0ms);
    std::vector<TrackerWarning> warnings;
    const Subscription warningSubscription =
        tracker.SubscribeWarning([&](TrackerWarning warning) { warnings.push_back(warning); });
    TrackerRecorder recorder(tracker);
    const float nan = std::numeric_limits<float>::quiet_NaN();

    tracker.Update(WorldPosition{nan, 50.0f}, 100ms);
    tracker.Teleport(WorldPosition{50.0f, nan});

    const std::vector<TrackerWarning> expected = {TrackerWarning::InvalidPositionIgnored,
                                                  TrackerWarning::InvalidPositionIgnored};
    REQUIRE(warnings == expected);
    REQUIRE(recorder.Order.empty());
    REQUIRE(tracker.CenterCell() == CellCoord{5, 5});
}

TEST_CASE("같은 칸으로 순간 이동하면 알리지 않는다")
{
    // 칸 크기가 10이라 두 위치 모두 (5, 5) 칸이다.
    CellTracker tracker = MakeTracker();
    tracker.Update(WorldPosition{51.0f, 51.0f}, 0ms);
    TrackerRecorder recorder(tracker);

    tracker.Teleport(WorldPosition{58.0f, 59.0f});

    REQUIRE(recorder.Order.empty());
}
