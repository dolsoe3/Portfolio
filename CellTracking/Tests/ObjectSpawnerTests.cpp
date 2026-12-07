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
