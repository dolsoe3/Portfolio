#include "Features/ObjectSpawner.h"

#include "StreamingWorld.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <type_traits>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

// 구독 처리기가 this를 잡고 있다. 옮기면 처리기가 옛 객체를 부르므로 복사·이동을 막아 둔다.
static_assert(!std::is_copy_constructible_v<ObjectSpawner> && !std::is_move_constructible_v<ObjectSpawner>);
static_assert(!std::is_copy_assignable_v<ObjectSpawner> && !std::is_move_assignable_v<ObjectSpawner>);

TEST_CASE("칸이 적용되면 그 칸의 오브젝트를 만들고 해제되면 지운다")
{
    StreamingWorld world;
    const ObjectSpawner spawner(world.Loader);

    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    REQUIRE(spawner.LiveObjectCount() == 0);

    world.FinishJobsAndApplyAll();
    // 테스트용 데이터는 칸마다 오브젝트가 하나다.
    REQUIRE(spawner.LiveObjectCount() == 9);
    REQUIRE(spawner.CountIn({4, 5}) == 1);

    world.Tracker.Update(CenterOf({6, 5}), 100ms);
    world.FinishJobsAndApplyAll();
    world.Tracker.Update(CenterOf({7, 5}), 100ms);
    world.FinishJobsAndApplyAll();

    // 오른쪽으로 두 열이 더해지고, 유지 반경을 벗어난 왼쪽 한 열이 지워졌다.
    REQUIRE(spawner.LiveObjectCount() == 12);
    REQUIRE(spawner.CountIn({4, 5}) == 0);
    REQUIRE(spawner.CountIn({8, 5}) == 1);
}

TEST_CASE("적용 알림 처리기 안에서 순간 이동해도 떠난 칸의 오브젝트는 남지 않는다")
{
    StreamingWorld world;
    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    // 먼저 구독한 처리기가 첫 칸의 적용을 받자마자 멀리 순간 이동한다.
    bool hasTeleported = false;
    const Subscription teleportSubscription = world.Loader.SubscribeCellApplied(
        [&](CellCoord, const CellContent&)
        {
            if (!hasTeleported)
            {
                hasTeleported = true;
                world.Tracker.Teleport(CenterOf({15, 15}));
            }
        });
    const ObjectSpawner spawner(world.Loader);

    world.FinishJobsAndApplyAll();
    world.FinishJobsAndApplyAll();

    // 떠난 첫 칸은 만들었다가 지웠고, 남은 것은 순간 이동한 곳의 9칸뿐이다.
    REQUIRE(spawner.CountIn({4, 4}) == 0);
    REQUIRE(spawner.LiveObjectCount() == 9);

    // 돌아오면 첫 칸을 다시 만든다. 지난번 칸 기록이 남아 있었다면 여기서 어긋난다.
    world.Tracker.Teleport(CenterOf({5, 5}));
    world.FinishJobsAndApplyAll();
    REQUIRE(spawner.CountIn({4, 4}) == 1);
    REQUIRE(spawner.LiveObjectCount() == 9);
}

TEST_CASE("늦게 만든 생성기는 이미 적용돼 있던 칸이 해제돼도 개수가 어긋나지 않는다")
{
    StreamingWorld world;
    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    world.FinishJobsAndApplyAll();
    // 생성자 주석의 가정을 어긴다. 처음 9칸은 이미 적용된 뒤라 이 생성기는 만들지 않는다.
    const ObjectSpawner spawner(world.Loader);

    world.Tracker.Update(CenterOf({6, 5}), 100ms);
    world.FinishJobsAndApplyAll();
    world.Tracker.Update(CenterOf({7, 5}), 100ms);
    world.FinishJobsAndApplyAll();

    // 새로 적용된 두 열만 만들었다. 해제된 4열은 만든 적이 없어 지울 것도 없다.
    REQUIRE(spawner.LiveObjectCount() == 6);
    REQUIRE(spawner.CountIn({5, 5}) == 0);
    REQUIRE(spawner.CountIn({4, 5}) == 0);
    REQUIRE(spawner.CountIn({8, 5}) == 1);
}
