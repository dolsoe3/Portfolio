#include "Loading/CellLoader.h"

#include "FakeCellSource.h"
#include "Loading/PreloadedProvider.h"
#include "Loading/StreamingProvider.h"
#include "ManualJobRunner.h"
#include "StreamingWorld.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

// 구독 처리기가 this를 잡고 있다. 옮기면 처리기가 옛 객체를 부르므로 복사·이동을 막아 둔다.
static_assert(!std::is_copy_constructible_v<CellLoader> && !std::is_move_constructible_v<CellLoader>);
static_assert(!std::is_copy_assignable_v<CellLoader> && !std::is_move_assignable_v<CellLoader>);

namespace
{

constexpr int AllResults = StreamingWorld::AllResults;

std::string Describe(CellCoord cell)
{
    return "(" + std::to_string(cell.X) + ", " + std::to_string(cell.Y) + ")";
}

// 로더가 보낸 알림을 받은 순서대로 글로 모은다.
class LoaderRecorder
{
public:
    explicit LoaderRecorder(CellLoader& loader)
        : _appliedSubscription(loader.SubscribeCellApplied(
              [this](CellCoord cell, const CellContent&)
              {
                  Events.push_back("적용 " + Describe(cell));
                  ++AppliedCounts[Describe(cell)];
              }))
        , _releasedSubscription(
              loader.SubscribeCellReleased([this](CellCoord cell) { Events.push_back("해제 " + Describe(cell)); }))
        , _readySubscription(loader.SubscribeBecameReady(
              [this]
              {
                  Events.push_back("준비");
                  ++ReadyCount;
              }))
    {
    }

    // 구독 처리기가 this를 잡고 있으므로 복사·이동하지 않는다.
    LoaderRecorder(const LoaderRecorder&) = delete;
    LoaderRecorder& operator=(const LoaderRecorder&) = delete;

    std::vector<std::string> Events;
    std::map<std::string, int> AppliedCounts;
    int ReadyCount = 0;

private:
    Subscription _appliedSubscription;
    Subscription _releasedSubscription;
    Subscription _readySubscription;
};

// 공용 구성에 로더 알림 기록을 더한다.
struct StreamingSetup : StreamingWorld
{
    LoaderRecorder Recorder{Loader};
};

} // namespace

TEST_CASE("추가된 칸은 읽기를 요청하고 적용 전에는 준비되지 않은 상태다")
{
    StreamingSetup setup;

    setup.Tracker.Update(CenterOf({5, 5}), 0ms);

    REQUIRE(setup.JobRunner.PendingCount() == 9);
    REQUIRE(setup.Loader.Stats().Requested == 9);
    REQUIRE_FALSE(setup.Loader.IsReady());
    REQUIRE(setup.Loader.FindContent({5, 5}) == nullptr);
}

TEST_CASE("결과는 적용 함수를 부를 때만 적용된다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);

    setup.JobRunner.RunAll();
    REQUIRE(setup.Loader.FindContent({5, 5}) == nullptr);

    REQUIRE(setup.Loader.ApplyPendingResults(AllResults) == 9);
    REQUIRE(setup.Loader.IsReady());
    REQUIRE(setup.Loader.FindContent({5, 5}) != nullptr);
    REQUIRE(setup.Loader.FindContent({5, 5})->RegionName == FakeCellSource::RegionNameOf({5, 5}));
}

TEST_CASE("요청 뒤 제거된 칸의 늦은 결과는 버린다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);

    // 읽기가 끝나기 전에 멀리 순간 이동한다. 처음 9칸은 아직 적용되지 않은 채 필요 없어진다.
    setup.Tracker.Teleport(CenterOf({15, 15}));
    setup.FinishJobsAndApplyAll();

    REQUIRE(setup.Loader.Stats().Discarded == 9);
    REQUIRE(setup.Loader.Stats().Applied == 9);
    REQUIRE(setup.Loader.FindContent({5, 5}) == nullptr);
    REQUIRE(setup.Loader.FindContent({15, 15}) != nullptr);
    // 적용된 적 없는 칸은 해제를 알리지 않는다.
    REQUIRE(setup.Loader.Stats().Released == 0);
}

TEST_CASE("제거됐다 다시 추가된 칸은 옛 요청의 결과를 버리고 새 결과만 적용한다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);
    // 옛 요청 9개는 옛 데이터를 읽어 대기열에 넣었지만 아직 적용되지 않았다.
    setup.JobRunner.RunAll();

    setup.Tracker.Teleport(CenterOf({15, 15}));
    setup.Tracker.Teleport(CenterOf({5, 5}));
    // 그사이 데이터가 바뀌었다. 새 요청은 새 데이터를 읽는다.
    setup.Source->SetDataVersion(2);

    // 대기열 순서: (5, 5) 주변 옛 결과 9개 → (15, 15) 주변 9개 → (5, 5) 주변 새 결과 9개.
    // 옛 결과가 먼저 도착하지만 그 칸은 지금 새 요청을 기다리고 있다.
    // "칸이 아직 필요한가"만 보면 옛 데이터가 적용된다.
    setup.FinishJobsAndApplyAll();

    const CellContent* content = setup.Loader.FindContent({5, 5});
    REQUIRE(content != nullptr);
    REQUIRE(content->RegionName == FakeCellSource::RegionNameOf({5, 5}, 2));
    REQUIRE(setup.Loader.Stats().Applied == 9);
    REQUIRE(setup.Loader.Stats().Discarded == 18);
    REQUIRE(setup.Recorder.AppliedCounts.size() == 9);
    for (const auto& [cell, count] : setup.Recorder.AppliedCounts)
    {
        INFO(cell);
        REQUIRE(count == 1);
    }
}

TEST_CASE("한 번에 적용하는 개수는 정한 수를 넘지 않는다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);
    setup.JobRunner.RunAll();

    REQUIRE(setup.Loader.ApplyPendingResults(4) == 4);
    REQUIRE(setup.Loader.ApplyPendingResults(4) == 4);
    REQUIRE_FALSE(setup.Loader.IsReady());
    REQUIRE(setup.Loader.ApplyPendingResults(4) == 1);
    REQUIRE(setup.Loader.IsReady());
}

TEST_CASE("적용된 칸이 제거되면 해제를 알린다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);
    setup.FinishJobsAndApplyAll();
    setup.Tracker.Update(CenterOf({6, 5}), 100ms);
    setup.FinishJobsAndApplyAll();
    setup.Recorder.Events.clear();

    setup.Tracker.Update(CenterOf({7, 5}), 100ms);

    const std::vector<std::string> expected = {"해제 (4, 4)", "해제 (4, 5)", "해제 (4, 6)"};
    REQUIRE(setup.Recorder.Events == expected);
    REQUIRE(setup.Loader.FindContent({4, 5}) == nullptr);
}

TEST_CASE("순간 이동 뒤 새 칸이 모두 적용되면 준비 완료를 한 번 알린다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);
    setup.FinishJobsAndApplyAll();
    REQUIRE(setup.Recorder.ReadyCount == 1);

    setup.Tracker.Teleport(CenterOf({15, 15}));
    REQUIRE_FALSE(setup.Loader.IsReady());

    setup.JobRunner.RunAll();
    setup.Loader.ApplyPendingResults(5);
    REQUIRE(setup.Recorder.ReadyCount == 1);

    setup.Loader.ApplyPendingResults(AllResults);
    REQUIRE(setup.Recorder.ReadyCount == 2);
}

TEST_CASE("준비 완료 처리기 안에서 추적기를 움직이면 그 변경은 준비 완료 알림이 끝난 뒤에 처리한다")
{
    StreamingWorld world;
    world.Tracker.Update(CenterOf({1, 5}), 0ms);
    world.JobRunner.RunAll();
    // 처음 준비 완료를 받으면 오른쪽으로 한 칸 갔다가 바로 왼쪽 끝 칸으로 간다.
    // 둘째 이동은 첫 이동이 요청한 x = 3 칸 셋을 기다리는 중에 지우고, 새로 더하는 칸이 없다.
    // 그래서 처리기 안에서 바로 처리하면 다시 준비되어 준비 완료가 처리기 안에서 또 나간다.
    int readyCount = 0;
    int depth = 0;
    int maxDepth = 0;
    const Subscription readySubscription = world.Loader.SubscribeBecameReady(
        [&]
        {
            ++readyCount;
            ++depth;
            maxDepth = std::max(maxDepth, depth);
            if (readyCount == 1)
            {
                world.Tracker.Teleport(CenterOf({2, 5}));
                world.Tracker.Teleport(CenterOf({0, 5}));
            }
            --depth;
        });

    world.Loader.ApplyPendingResults(AllResults);

    REQUIRE(maxDepth == 1);
    // 두 이동은 알림이 끝난 뒤 차례대로 처리되었다. 처리기가 준비된 상태를 본 뒤로
    // 준비되지 않은 상태가 바깥에 드러난 적이 없으므로 다시 알리지 않는다.
    REQUIRE(readyCount == 1);
    REQUIRE(world.Loader.IsReady());
    REQUIRE(world.Loader.Stats().Requested == 9 + 3);
}

TEST_CASE("준비 완료 처리기 안에서 부른 적용은 무시하고 경고를 알린다")
{
    // 미리 읽기 공급자는 요청하자마자 결과를 넣는다. 처리기 안에서 적용하면 바로 다시 준비되는 구성이다.
    const FakeCellSource source;
    PreloadedProvider provider(source, TestWorld::MakeLayout());
    CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());
    CellLoader loader(tracker, provider);
    std::vector<LoaderWarning> warnings;
    const Subscription warningSubscription =
        loader.SubscribeWarning([&](LoaderWarning warning) { warnings.push_back(warning); });
    int readyCount = 0;
    int nestedAppliedCount = -1;
    const Subscription readySubscription = loader.SubscribeBecameReady(
        [&]
        {
            ++readyCount;
            if (readyCount == 1)
            {
                tracker.Teleport(CenterOf({15, 15}));
                nestedAppliedCount = loader.ApplyPendingResults(AllResults);
            }
        });
    tracker.Update(CenterOf({5, 5}), 0ms);

    loader.ApplyPendingResults(AllResults);

    REQUIRE(readyCount == 1);
    REQUIRE(nestedAppliedCount == 0);
    REQUIRE(warnings == std::vector<LoaderWarning>{LoaderWarning::ApplyInsideHandlerIgnored});
    // 순간 이동은 알림이 끝난 뒤 처리되어 새 칸을 기다리는 중이다. 다음 호출에서 적용되고 준비 완료를 다시 알린다.
    REQUIRE_FALSE(loader.IsReady());
    REQUIRE(loader.ApplyPendingResults(AllResults) == 9);
    REQUIRE(readyCount == 2);
}

TEST_CASE("적용 알림 처리기 안에서 순간 이동하면 그 칸의 해제는 적용 알림이 끝난 뒤에 알린다")
{
    StreamingWorld world;
    world.Tracker.Update(CenterOf({5, 5}), 0ms);
    world.JobRunner.RunAll();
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
    LoaderRecorder recorder(world.Loader);

    world.Loader.ApplyPendingResults(AllResults);

    // 뒤에 구독한 처리기도 적용을 먼저 받고 해제는 그 뒤에 받는다. 남은 옛 칸 8개의 결과는 버린다.
    REQUIRE(recorder.Events == std::vector<std::string>{"적용 (4, 4)", "해제 (4, 4)"});
    REQUIRE(world.Loader.Stats().Discarded == 8);
    REQUIRE(world.Loader.FindContent({4, 4}) == nullptr);

    world.FinishJobsAndApplyAll();
    REQUIRE(world.Loader.FindContent({15, 15}) != nullptr);
    REQUIRE(recorder.ReadyCount == 1);
}

TEST_CASE("적용 알림 처리기 안에서 부른 적용은 무시하고 경고를 알린다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);
    setup.JobRunner.RunAll();
    std::vector<LoaderWarning> warnings;
    const Subscription warningSubscription =
        setup.Loader.SubscribeWarning([&](LoaderWarning warning) { warnings.push_back(warning); });
    int nestedAppliedCount = -1;
    const Subscription nestedSubscription = setup.Loader.SubscribeCellApplied(
        [&](CellCoord, const CellContent&)
        {
            if (nestedAppliedCount < 0)
            {
                nestedAppliedCount = setup.Loader.ApplyPendingResults(AllResults);
            }
        });

    const int appliedCount = setup.Loader.ApplyPendingResults(1);

    REQUIRE(appliedCount == 1);
    REQUIRE(nestedAppliedCount == 0);
    REQUIRE(warnings == std::vector<LoaderWarning>{LoaderWarning::ApplyInsideHandlerIgnored});
    // 남은 결과는 대기열에 그대로 있어 다음 호출에서 적용된다.
    REQUIRE(setup.Loader.ApplyPendingResults(AllResults) == 8);
}

TEST_CASE("적용 개수가 음수면 0으로 보고 경고를 알린다")
{
    StreamingSetup setup;
    setup.Tracker.Update(CenterOf({5, 5}), 0ms);
    setup.JobRunner.RunAll();
    std::vector<LoaderWarning> warnings;
    const Subscription warningSubscription =
        setup.Loader.SubscribeWarning([&](LoaderWarning warning) { warnings.push_back(warning); });

    const int appliedCount = setup.Loader.ApplyPendingResults(-1);

    REQUIRE(appliedCount == 0);
    REQUIRE(warnings == std::vector<LoaderWarning>{LoaderWarning::NegativeMaxCountTreatedAsZero});
    REQUIRE(setup.Loader.Stats().Applied == 0);
}

TEST_CASE("로더가 먼저 사라져도 늦게 끝난 작업은 안전하다")
{
    const auto source = std::make_shared<FakeCellSource>();
    ManualJobRunner jobRunner;
    StreamingProvider provider(source, jobRunner);
    CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());

    {
        CellLoader loader(tracker, provider);
        tracker.Update(CenterOf({5, 5}), 0ms);
    }

    // 작업은 결과 대기열만 잡고 있다. 로더가 없어도 대기열에 넣고 끝난다.
    jobRunner.RunAll();
    REQUIRE(source->ReadCount() == 9);

    // 사라진 로더는 추적기 구독도 풀었다.
    tracker.Teleport(CenterOf({15, 15}));
    REQUIRE(jobRunner.PendingCount() == 0);
}

TEST_CASE("미리 읽기 공급자로 바꿔도 같은 적용·해제 알림 순서를 낸다")
{
    // 같은 이동을 두 공급자로 돌려 로더가 낸 알림을 비교한다.
    // finishJobs는 다음 적용 전에 끝나 있어야 할 읽기를 마친다(미리 읽기 공급자는 할 일이 없다).
    const auto runScenario = [](ICellDataProvider& provider, const std::function<void()>& finishJobs)
    {
        CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());
        CellLoader loader(tracker, provider);
        LoaderRecorder recorder(loader);
        const auto applyAll = [&]
        {
            finishJobs();
            loader.ApplyPendingResults(AllResults);
        };

        tracker.Update(CenterOf({5, 5}), 0ms);
        applyAll();
        tracker.Update(CenterOf({6, 5}), 100ms);
        applyAll();
        tracker.Update(CenterOf({7, 6}), 100ms);
        applyAll();
        // 적용하기 전에 두 번 순간 이동한다. 첫 순간 이동의 결과는 버려져야 한다.
        tracker.Teleport(CenterOf({15, 15}));
        tracker.Teleport(CenterOf({7, 7}));
        applyAll();
        return recorder.Events;
    };

    const auto streamingSource = std::make_shared<FakeCellSource>();
    ManualJobRunner jobRunner;
    StreamingProvider streaming(streamingSource, jobRunner);
    const std::vector<std::string> streamingEvents = runScenario(streaming, [&] { jobRunner.RunAll(); });

    const FakeCellSource preloadSource;
    PreloadedProvider preloaded(preloadSource, TestWorld::MakeLayout());
    const std::vector<std::string> preloadedEvents = runScenario(preloaded, [] {});

    REQUIRE_FALSE(streamingEvents.empty());
    REQUIRE(streamingEvents == preloadedEvents);
}
