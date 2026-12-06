#include "Loading/ThreadJobRunner.h"

#include "FakeCellSource.h"
#include "Loading/CellLoader.h"
#include "Loading/StreamingProvider.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <latch>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;
using TestWorld::CenterOf;

namespace
{

constexpr int AllResults = 1000;

// 어느 스레드에서 읽었는지 기록하는 읽는 곳.
class ThreadRecordingSource final : public ICellSource
{
public:
    [[nodiscard]] CellContent Read(CellCoord) const override
    {
        const std::scoped_lock lock(_mutex);
        _readThreads.push_back(std::this_thread::get_id());
        return CellContent{};
    }

    [[nodiscard]] std::vector<std::thread::id> ReadThreads() const
    {
        const std::scoped_lock lock(_mutex);
        return _readThreads;
    }

private:
    mutable std::mutex _mutex;
    mutable std::vector<std::thread::id> _readThreads;
};

// 문이 열릴 때까지 읽기를 붙잡아 두는 읽는 곳. 작업이 도는 도중의 상황을 만든다.
class GatedSource final : public ICellSource
{
public:
    [[nodiscard]] CellContent Read(CellCoord cell) const override
    {
        _gate.wait();
        return _inner.Read(cell);
    }

    void OpenGate()
    {
        _gate.count_down();
    }

    [[nodiscard]] int ReadCount() const
    {
        return _inner.ReadCount();
    }

private:
    mutable std::latch _gate{1};
    FakeCellSource _inner;
};

} // namespace

TEST_CASE("작업은 넣은 순서대로 돈다")
{
    ThreadJobRunner jobRunner;
    std::vector<int> order;

    for (int i = 0; i < 5; ++i)
    {
        jobRunner.Submit([&order, i] { order.push_back(i); });
    }
    jobRunner.WaitUntilIdle();

    // WaitUntilIdle이 작업 스레드와 같은 잠금을 거치므로, 작업이 쓴 내용을 여기서 읽어도 된다.
    REQUIRE(order == std::vector<int>{0, 1, 2, 3, 4});
}

TEST_CASE("소멸자는 남은 작업을 마친 뒤 합류한다")
{
    std::atomic<int> doneCount = 0;

    {
        ThreadJobRunner jobRunner;
        for (int i = 0; i < 100; ++i)
        {
            jobRunner.Submit([&doneCount] { ++doneCount; });
        }
    }

    REQUIRE(doneCount == 100);
}

TEST_CASE("작업 스레드에서 읽은 결과가 메인 스레드 적용으로 도착한다")
{
    const auto source = std::make_shared<ThreadRecordingSource>();
    ThreadJobRunner jobRunner;
    StreamingProvider provider(source, jobRunner);
    CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());
    CellLoader loader(tracker, provider);

    tracker.Update(CenterOf({5, 5}), 0ms);
    jobRunner.WaitUntilIdle();

    REQUIRE(loader.ApplyPendingResults(AllResults) == 9);
    REQUIRE(loader.IsReady());

    const std::vector<std::thread::id> readThreads = source->ReadThreads();
    REQUIRE(readThreads.size() == 9);
    for (const std::thread::id readThread : readThreads)
    {
        REQUIRE(readThread != std::this_thread::get_id());
    }
}

TEST_CASE("로더가 먼저 사라져도 작업 스레드에서 늦게 끝난 작업이 문제를 일으키지 않는다")
{
    const auto source = std::make_shared<GatedSource>();
    ThreadJobRunner jobRunner;
    StreamingProvider provider(source, jobRunner);
    CellTracker tracker(TestWorld::MakeLayout(), TestWorld::MakeConfig());

    {
        CellLoader loader(tracker, provider);
        tracker.Update(CenterOf({5, 5}), 0ms);
        // 첫 작업은 문 앞에서 기다리는 중이다. 이 상태로 로더가 사라진다.
    }

    source->OpenGate();
    jobRunner.WaitUntilIdle();

    REQUIRE(source->ReadCount() == 9);
}
