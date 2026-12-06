#pragma once

#include <functional>

namespace CellTracking
{

// 작업을 어디서 돌릴지 정한다. 작업 스레드일 수도, 테스트가 정한 때일 수도 있다.
class IJobRunner
{
public:
    virtual ~IJobRunner() = default;

    virtual void Submit(std::function<void()> job) = 0;
};

} // namespace CellTracking
