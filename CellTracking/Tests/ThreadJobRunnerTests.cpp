#include "Loading/ThreadJobRunner.h"

#include "FakeCellSource.h"
#include "Loading/CellLoader.h"
#include "Loading/StreamingProvider.h"
#include "TestWorld.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <functional>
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
        _hasReadStarted = true;
        _hasReadStarted.notify_all();
        _gate.wait();
        return _inner.Read(cell);
    }

    // 첫 읽기가 문 앞에 이를 때까지 기다린다.
    void WaitUntilReadStarts() const
    {
        _hasReadStarted.wait(false);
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
    mutable std::atomic<bool> _hasReadStarted{false};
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

TEST_CASE("대기열이 비어도 돌고 있는 작업이 끝날 때까지 기다린다")
{
    // 작업이 잡는 값은 실행기보다 먼저 만들어, 실행기가 합류한 뒤에 사라지게 한다.
    std::atomic<bool> isStarted{false};
    std::latch gate{1};
    bool isFinished = false;
    ThreadJobRunner jobRunner;

    jobRunner.Submit(
        [&]
        {
            isStarted = true;
            isStarted.notify_one();
            gate.wait();
            isFinished = true;
        });
    isStarted.wait(false);

    // 대기열은 비었고 작업은 문 앞에서 도는 중이다. 문은 다른 스레드가 연다.
    // 돌고 있는 작업을 기다리지 않는 구현이면, 문이 열리기 전에 아래 확인에 이른다.
    std::jthread opener([&gate] { gate.count_down(); });
    jobRunner.WaitUntilIdle();

    REQUIRE(isFinished);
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
        // 첫 작업이 문 앞에 이를 때까지 기다린다. 작업이 도는 도중에 로더가 사라진다.
        source->WaitUntilReadStarts();
    }

    source->OpenGate();
    jobRunner.WaitUntilIdle();

    REQUIRE(source->ReadCount() == 9);
}

#ifdef NDEBUG
// Debug에서는 Submit의 assert로 멈추는 경로라 Release에서만 확인한다.
TEST_CASE("빈 작업은 받지 않는다")
{
    int doneCount = 0;
    ThreadJobRunner jobRunner;

    // 빈 작업을 받았다면 작업 스레드가 부를 때 예외가 나 프로그램이 끝난다.
    jobRunner.Submit(std::function<void()>{});
    jobRunner.Submit([&doneCount] { ++doneCount; });
    jobRunner.WaitUntilIdle();

    REQUIRE(doneCount == 1);
}

// Debug에서는 WaitUntilIdle의 assert로 멈추는 경로라 Release에서만 확인한다.
// 틀린 구현이면 실패 대신 멈춘다. 테스트 실행의 제한 시간(CMakeLists.txt)이 멈춤을 실패로 바꾼다.
TEST_CASE("작업 스레드 안에서 부른 WaitUntilIdle은 기다리지 않고 돌아간다")
{
    bool hasReturned = false;
    ThreadJobRunner jobRunner;

    jobRunner.Submit(
        [&]
        {
            jobRunner.WaitUntilIdle();
            hasReturned = true;
        });
    jobRunner.WaitUntilIdle();

    REQUIRE(hasReturned);
}
#endif
