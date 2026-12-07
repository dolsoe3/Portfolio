#pragma once

#include <functional>

namespace CellTracking
{

// 작업을 어디서 돌릴지 정한다. 작업 스레드일 수도, 테스트가 정한 때일 수도 있다.
//
// 작업은 Submit을 부른 스레드가 아닌 다른 스레드에서 돌 수 있다.
// 그래서 작업은 여러 스레드가 만져도 되는 것(읽는 동안 바뀌지 않는 읽는 곳, 결과 대기열)만 만져야 한다.
class IJobRunner
{
public:
    virtual ~IJobRunner() = default;

    // 작업을 넣는다. 빈 작업은 넣지 않는다.
    virtual void Submit(std::function<void()> job) = 0;
};

} // namespace CellTracking
