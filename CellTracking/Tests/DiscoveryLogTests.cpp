#include "Features/DiscoveryLog.h"

#include "TestPrinters.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

TEST_CASE("처음 들어간 칸만 발견으로 기록한다")
{
    CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());
    DiscoveryLog log(tracker);
    std::vector<CellCoord> discovered;
    const Subscription subscription =
        log.CellDiscovered.Subscribe([&discovered](CellCoord cell) { discovered.push_back(cell); });

    tracker.Update(CenterOf({5, 5}), 0ms);
    tracker.Update(CenterOf({6, 5}), 100ms);
    tracker.Update(CenterOf({5, 5}), 100ms);
    tracker.Teleport(CenterOf({15, 15}));

    REQUIRE(discovered == std::vector<CellCoord>{{5, 5}, {6, 5}, {15, 15}});
    REQUIRE(log.DiscoveredCount() == 3);
    REQUIRE(log.IsDiscovered({6, 5}));
    REQUIRE_FALSE(log.IsDiscovered({7, 5}));
}
