#include "Loading/StreamingProvider.h"

#include "FakeCellSource.h"
#include "ManualJobRunner.h"
#include "TestPrinters.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>

using namespace CellTracking;

TEST_CASE("칸마다 읽기 공급자는 작업이 돌 때 읽어서 결과 대기열에 넣는다")
{
    const auto source = std::make_shared<FakeCellSource>();
    ManualJobRunner jobRunner;
    StreamingProvider provider(source, jobRunner);
    const auto results = std::make_shared<ResultQueue>();

    provider.Request(CellCoord{3, 4}, 7, results);

    // 작업이 돌기 전에는 읽지도, 결과를 넣지도 않는다.
    REQUIRE(source->ReadCount() == 0);
    REQUIRE(jobRunner.PendingCount() == 1);

    jobRunner.RunAll();

    const std::optional<LoadResult> result = results->TryPop();
    REQUIRE(source->ReadCount() == 1);
    REQUIRE(result.has_value());
    REQUIRE(result->Cell == CellCoord{3, 4});
    REQUIRE(result->Request == 7);
}

TEST_CASE("공급자가 먼저 사라져도 남은 작업은 결과를 넣는다")
{
    ManualJobRunner jobRunner;
    const auto results = std::make_shared<ResultQueue>();
    std::weak_ptr<FakeCellSource> weakSource;

    {
        const auto source = std::make_shared<FakeCellSource>();
        weakSource = source;
        StreamingProvider provider(source, jobRunner);
        provider.Request(CellCoord{0, 0}, 1, results);
    }
    // 공급자도 테스트도 읽는 곳을 쥐고 있지 않다. 남은 작업이 쥐고 있어야 한다.
    REQUIRE_FALSE(weakSource.expired());

    jobRunner.RunAll();

    REQUIRE(results->TryPop().has_value());
    // 작업이 끝나면 읽는 곳도 놓는다.
    REQUIRE(weakSource.expired());
}

#ifdef NDEBUG
// Debug에서는 생성자의 assert로 멈추는 경로라 Release에서만 확인한다.
TEST_CASE("칸마다 읽기 공급자는 읽는 곳이 없으면 작업을 넣지 않고 빈 데이터를 바로 결과로 넣는다")
{
    ManualJobRunner jobRunner;
    StreamingProvider provider(nullptr, jobRunner);
    const auto results = std::make_shared<ResultQueue>();

    provider.Request(CellCoord{3, 4}, 7, results);

    const std::optional<LoadResult> result = results->TryPop();
    REQUIRE(jobRunner.PendingCount() == 0);
    REQUIRE(result.has_value());
    REQUIRE(result->Cell == CellCoord{3, 4});
    REQUIRE(result->Request == 7);
    REQUIRE(result->Content.RegionName.empty());
    REQUIRE(result->Content.Objects.empty());
}
#endif
