#include "Features/DiscoveryLog.h"

#include "TestPrinters.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <type_traits>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

// 구독 처리기가 this를 잡고 있다. 옮기면 처리기가 옛 객체를 부르므로 복사·이동을 막아 둔다.
static_assert(!std::is_copy_constructible_v<DiscoveryLog> && !std::is_move_constructible_v<DiscoveryLog>);
static_assert(!std::is_copy_assignable_v<DiscoveryLog> && !std::is_move_assignable_v<DiscoveryLog>);

TEST_CASE("처음 들어간 칸만 발견으로 기록한다")
{
    CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());
    DiscoveryLog log(tracker);
    std::vector<CellCoord> discovered;
    const Subscription subscription =
        log.SubscribeCellDiscovered([&discovered](CellCoord cell) { discovered.push_back(cell); });

    tracker.Update(CenterOf({5, 5}), 0ms);
    tracker.Update(CenterOf({6, 5}), 100ms);
    tracker.Update(CenterOf({5, 5}), 100ms);
    tracker.Teleport(CenterOf({15, 15}));

    REQUIRE(discovered == std::vector<CellCoord>{{5, 5}, {6, 5}, {15, 15}});
    REQUIRE(log.DiscoveredCount() == 3);
    REQUIRE(log.IsDiscovered({6, 5}));
    REQUIRE_FALSE(log.IsDiscovered({7, 5}));
}
