#include "Loading/ThreadJobRunner.h"

#include <cassert>
#include <utility>

namespace CellTracking
{

ThreadJobRunner::ThreadJobRunner()
{
    _worker = std::thread(&ThreadJobRunner::RunJobs, this);
}

ThreadJobRunner::~ThreadJobRunner()
{
    // 합류 순서: 잠금 안에서 멈춤 표시 → 깨움 → 합류.
    // 표시를 잠금 밖에서 세우면, 작업 스레드가 조건을 확인한 직후·기다리기 직전에 세워져 깨움을 놓칠 수 있다.
    {
        const std::scoped_lock lock(_mutex);
        _isStopping = true;
    }
    _jobAvailable.notify_one();

    // 합류하지 않은 std::thread가 사라지면 프로그램이 끝난다(std::terminate). 소멸 경로는 여기 하나다.
    _worker.join();
}

void ThreadJobRunner::Submit(std::function<void()> job)
{
    assert(job);
    if (!job)
    {
        return;
    }

    {
        const std::scoped_lock lock(_mutex);
        assert(!_isStopping);
        _jobs.push_back(std::move(job));
    }
    _jobAvailable.notify_one();
}

void ThreadJobRunner::WaitUntilIdle()
{
    const bool isWorkerThread = std::this_thread::get_id() == _worker.get_id();
    assert(!isWorkerThread);
    if (isWorkerThread)
    {
        return;
    }

    std::unique_lock lock(_mutex);
    _becameIdle.wait(lock, [this] { return _jobs.empty() && !_isRunningJob; });
}

void ThreadJobRunner::RunJobs()
{
    std::unique_lock lock(_mutex);
    while (true)
    {
        _jobAvailable.wait(lock, [this] { return _isStopping || !_jobs.empty(); });

        // 멈추라고 해도 남은 작업은 마친다. 대기열이 비었을 때만 끝낸다.
        if (_jobs.empty())
        {
            return;
        }

        std::function<void()> job = std::move(_jobs.front());
        _jobs.pop_front();
        _isRunningJob = true;

        // 작업은 잠금 밖에서 돌린다. 작업이 도는 동안에도 다른 스레드가 작업을 넣을 수 있게.
        lock.unlock();
        job();
        lock.lock();

        _isRunningJob = false;
        if (_jobs.empty())
        {
            _becameIdle.notify_all();
        }
    }
}

} // namespace CellTracking
