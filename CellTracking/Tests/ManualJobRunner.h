#pragma once

#include "Loading/IJobRunner.h"

#include <cassert>
#include <cstddef>
#include <deque>
#include <functional>
#include <utility>

// 작업을 쌓아 두고, 테스트가 부를 때만 들어온 순서대로 돌린다.
// 작업이 언제 끝나는지를 테스트가 정할 수 있어, 늦게 도착하는 결과를 그대로 재현한다.
// RunAll은 도는 중에 새로 들어온 작업도 이어서 돌린다.
class ManualJobRunner final : public CellTracking::IJobRunner
{
public:
    void Submit(std::function<void()> job) override
    {
        // 진짜 실행기와 같은 약속을 지킨다. 받아 두면 RunAll에서야 엉뚱하게 터진다.
        assert(job);
        _jobs.push_back(std::move(job));
    }

    void RunAll()
    {
        while (!_jobs.empty())
        {
            std::function<void()> job = std::move(_jobs.front());
            _jobs.pop_front();
            job();
        }
    }

    [[nodiscard]] std::size_t PendingCount() const
    {
        return _jobs.size();
    }

private:
    std::deque<std::function<void()>> _jobs;
};
