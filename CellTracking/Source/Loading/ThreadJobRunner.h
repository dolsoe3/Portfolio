#pragma once

#include "Loading/IJobRunner.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace CellTracking
{

// 작업 스레드 하나에서 작업을 들어온 순서대로 돌린다.
//
// 이 클래스가 만지는 공유 상태는 작업 대기열과 두 상태 표시뿐이고, 모두 잠금 안에서만 바꾼다.
// 작업 자체는 잠금 밖에서 돈다. 작업이 무엇을 만지는지는 작업이 책임진다.
class ThreadJobRunner final : public IJobRunner
{
public:
    ThreadJobRunner();

    // 남은 작업을 모두 마친 뒤 작업 스레드와 합류한다.
    //
    // 가정: 남은 작업은 짧고, 멈추는 중에 새 작업을 넣지 않는다(assert).
    // 어기면: 느린 작업이 많이 쌓여 있으면 종료가 그만큼 늦어진다.
    //         멈추는 중에 작업이 새 작업을 넣으면 Release에서는 그것도 받아 돌리고, 계속 넣으면 소멸자가 끝나지 않는다.
    // 필요해지면: 멈출 때 대기열의 작업은 버리고 지금 도는 작업만 기다린다.
    ~ThreadJobRunner() override;

    ThreadJobRunner(const ThreadJobRunner&) = delete;
    ThreadJobRunner& operator=(const ThreadJobRunner&) = delete;

    // 빈 작업은 코드 실수라 Debug에서는 assert로 멈춘다.
    // Release에서는 받지 않는다. 받으면 작업 스레드에서 부를 수 없어 프로그램이 끝난다.
    void Submit(std::function<void()> job) override;

    // 쌓인 작업과 돌고 있는 작업이 모두 끝날 때까지 기다린다. 테스트에서 sleep 대신 쓴다.
    // 작업 스레드 안에서 부르면 자기가 끝나기를 자기가 기다리게 된다.
    // Debug에서는 assert로 멈추고, Release에서는 기다리지 않고 바로 돌아간다. 영원히 멈추는 것보다 낫다.
    void WaitUntilIdle();

private:
    void RunJobs();

    std::mutex _mutex;
    std::condition_variable _jobAvailable;
    std::condition_variable _becameIdle;
    std::deque<std::function<void()>> _jobs;
    bool _isRunningJob = false;
    bool _isStopping = false;

    // 다른 멤버가 다 준비된 뒤 생성자 본문에서 시작한다.
    std::thread _worker;
};

} // namespace CellTracking
