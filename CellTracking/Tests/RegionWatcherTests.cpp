#include "Features/RegionWatcher.h"

#include "StreamingWorld.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <type_traits>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

// 테스트용 데이터는 5x5칸이 한 지역이다. X가 0–4인 칸과 5–9인 칸은 지역이 다르다.

// 구독 처리기가 this를 잡고 있다. 옮기면 처리기가 옛 객체를 부르므로 복사·이동을 막아 둔다.
static_assert(!std::is_copy_constructible_v<RegionWatcher> && !std::is_move_constructible_v<RegionWatcher>);
static_assert(!std::is_copy_assignable_v<RegionWatcher> && !std::is_move_assignable_v<RegionWatcher>);

namespace
{

// 지역 진입 알림을 받은 순서대로 모으는 감시자.
class RecordedWatcher
{
public:
    explicit RecordedWatcher(StreamingWorld& world)
        : Watcher(world.Tracker, world.Loader)
        , _enteredSubscription(
              Watcher.SubscribeRegionEntered([this](const std::string& name) { Entered.push_back(name); }))
    {
    }

    // 구독 처리기가 this를 잡고 있으므로 복사·이동하지 않는다.
    RecordedWatcher(const RecordedWatcher&) = delete;
    RecordedWatcher& operator=(const RecordedWatcher&) = delete;

    RegionWatcher Watcher;
    std::vector<std::string> Entered;

private:
    Subscription _enteredSubscription;
};

} // namespace

TEST_CASE("걸어서 지역 경계를 넘으면 데이터를 기다리지 않고 바로 지역 진입을 알린다")
{
    StreamingWorld world;
    RecordedWatcher recorded(world);
    world.Tracker.Update(CenterOf({4, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    // (5, 5)는 (4, 5)의 불러오는 반경 안이라 이미 적용되어 있다.
    world.Tracker.Update(CenterOf({5, 5}), 100ms);

    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 0-1", "지역 1-1"});
}

TEST_CASE("지역 이름이 바뀔 때만 지역 진입을 알린다")
{
    StreamingWorld world;
    RecordedWatcher recorded(world);
    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    world.Tracker.Update(CenterOf({6, 5}), 100ms);
    world.FinishJobsAndApplyAll();
    world.Tracker.Update(CenterOf({7, 5}), 100ms);
    world.FinishJobsAndApplyAll();

    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 1-1"});
    REQUIRE(recorded.Watcher.CurrentRegion() == "지역 1-1");
}

TEST_CASE("중심 칸 데이터가 아직 없으면 그 칸이 적용될 때 지역을 판정한다")
{
    StreamingWorld world;
    RecordedWatcher recorded(world);
    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    world.Tracker.Teleport(CenterOf({15, 15}));
    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 1-1"});

    world.FinishJobsAndApplyAll();
    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 1-1", "지역 3-3"});
}

TEST_CASE("기다리는 사이 중심 칸이 바뀌면 이전 칸의 판정은 버린다")
{
    StreamingWorld world;
    RecordedWatcher recorded(world);
    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    // (15, 15)를 기다리다가 (14, 14)로 옮긴다. (15, 15)는 유지 반경 안이라 나중에 적용되지만,
    // 이미 중심이 아니므로 그 지역("지역 3-3")은 알리지 않아야 한다.
    world.Tracker.Teleport(CenterOf({15, 15}));
    world.Tracker.Teleport(CenterOf({14, 14}));
    world.FinishJobsAndApplyAll();

    REQUIRE(world.Loader.FindContent({15, 15}) != nullptr);
    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 1-1", "지역 2-2"});
}

TEST_CASE("기다리던 칸보다 먼저 데이터가 있는 칸으로 옮기면 기다리던 칸은 판정하지 않는다")
{
    StreamingWorld world;
    RecordedWatcher recorded(world);
    world.Tracker.Update(CenterOf({8, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    // (10, 5)는 아직 데이터가 없어 기다린다. (9, 5)는 (8, 5)의 불러오는 반경 안이라 데이터가 있다.
    world.Tracker.Teleport(CenterOf({10, 5}));
    world.Tracker.Teleport(CenterOf({9, 5}));
    world.FinishJobsAndApplyAll();

    // (10, 5)는 적용됐지만 이미 중심이 아니므로 그 지역("지역 2-1")은 알리지 않아야 한다.
    REQUIRE(world.Loader.FindContent({10, 5}) != nullptr);
    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 1-1"});
    REQUIRE(recorded.Watcher.CurrentRegion() == "지역 1-1");
}

TEST_CASE("지역 진입 처리기 안에서 지역이 또 바뀌면 그 진입은 이번 알림이 끝난 뒤에 알린다")
{
    StreamingWorld world;
    RegionWatcher watcher(world.Tracker, world.Loader);
    // 순간 이동한 지역에 들어서면 바로 옆 지역 칸으로 옮긴다. 포탈 같은 쓰임이다.
    // (15, 5) 주변 칸은 아래 행부터 적용되므로, (15, 5)의 지역 진입을 알릴 때 (14, 4)는 이미 적용되어 있다.
    // 그래서 처리기 안의 순간 이동은 데이터를 기다리지 않고 바로 판정된다.
    std::vector<CellCoord> moves;
    bool hasMoved = false;
    int depth = 0;
    int maxDepth = 0;
    const Subscription moveSubscription = watcher.SubscribeRegionEntered(
        [&](const std::string& name)
        {
            ++depth;
            maxDepth = std::max(maxDepth, depth);
            if (name == "지역 3-1" && !hasMoved)
            {
                hasMoved = true;
                for (const CellCoord cell : moves)
                {
                    world.Tracker.Teleport(CenterOf(cell));
                }
            }
            --depth;
        });
    // 뒤에 구독한 처리기가 받는 순서를 본다.
    std::vector<std::string> entered;
    const Subscription recordSubscription =
        watcher.SubscribeRegionEntered([&](const std::string& name) { entered.push_back(name); });
    world.Tracker.Update(CenterOf({4, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    SECTION("다른 지역으로 옮기면 그 지역을 알린다")
    {
        moves = {{14, 4}};

        world.Tracker.Teleport(CenterOf({15, 5}));
        world.FinishJobsAndApplyAll();

        REQUIRE(maxDepth == 1);
        REQUIRE(entered == std::vector<std::string>{"지역 0-1", "지역 3-1", "지역 2-0"});
        REQUIRE(watcher.CurrentRegion() == "지역 2-0");
    }

    SECTION("옮겼다가 알리던 지역으로 돌아오면 다시 알리지 않는다")
    {
        moves = {{14, 4}, {15, 5}};

        world.Tracker.Teleport(CenterOf({15, 5}));
        world.FinishJobsAndApplyAll();

        REQUIRE(maxDepth == 1);
        REQUIRE(entered == std::vector<std::string>{"지역 0-1", "지역 3-1"});
        REQUIRE(watcher.CurrentRegion() == "지역 3-1");
    }
}

TEST_CASE("데이터가 이미 있는 칸으로 들어선 지역 진입의 처리기 안에서는 추적기를 움직일 수 없다")
{
    StreamingWorld world;
    RecordedWatcher recorded(world);
    std::vector<TrackerWarning> warnings;
    const Subscription warningSubscription =
        world.Tracker.SubscribeWarning([&warnings](TrackerWarning warning) { warnings.push_back(warning); });
    // 지역 1-1에 들어서면 지역 3-1로 순간 이동시킨다. 포탈 같은 쓰임이다.
    const Subscription portalSubscription = recorded.Watcher.SubscribeRegionEntered(
        [&world](const std::string& name)
        {
            if (name == "지역 1-1")
            {
                world.Tracker.Teleport(CenterOf({15, 5}));
            }
        });
    world.Tracker.Update(CenterOf({4, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    // (5, 5)는 이미 적용되어 있어 추적기의 중심 칸 알림 안에서 바로 진입을 알린다. 그 안의 순간 이동은 무시된다.
    world.Tracker.Update(CenterOf({5, 5}), 100ms);

    REQUIRE(warnings == std::vector<TrackerWarning>{TrackerWarning::CallInsideHandlerIgnored});
    REQUIRE(world.Tracker.CenterCell() == CellCoord{5, 5});
    REQUIRE(recorded.Watcher.CurrentRegion() == "지역 1-1");

    // 다음 Update는 주기를 기다리지 않고 확인한다. 그때 목적지를 넘기면 옮겨진다.
    world.Tracker.Update(CenterOf({15, 5}), 0ms);
    world.FinishJobsAndApplyAll();

    REQUIRE(world.Tracker.CenterCell() == CellCoord{15, 5});
    REQUIRE(recorded.Entered == std::vector<std::string>{"지역 0-1", "지역 1-1", "지역 3-1"});
}
