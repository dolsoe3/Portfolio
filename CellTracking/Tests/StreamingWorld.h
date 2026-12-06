#pragma once

#include "FakeCellSource.h"
#include "Loading/CellLoader.h"
#include "Loading/StreamingProvider.h"
#include "ManualJobRunner.h"
#include "TestWorld.h"
#include "Tracking/CellTracker.h"

#include <memory>

// 칸마다 읽기 공급자 + 테스트가 돌리는 작업 실행기로 꾸민 추적기와 로더.
// 멤버 순서가 곧 만드는 순서다. 로더는 추적기와 공급자 뒤에 만든다.
struct StreamingWorld
{
    // 남은 결과를 모두 적용할 만큼 큰 수.
    static constexpr int AllResults = 1000;

    std::shared_ptr<FakeCellSource> Source = std::make_shared<FakeCellSource>();
    ManualJobRunner JobRunner;
    CellTracking::StreamingProvider Provider{Source, JobRunner};
    CellTracking::CellTracker Tracker{TestWorld::MakeLayout(), TestWorld::MakeConfig()};
    CellTracking::CellLoader Loader{Tracker, Provider};

    void FinishJobsAndApplyAll()
    {
        JobRunner.RunAll();
        Loader.ApplyPendingResults(AllResults);
    }
};
