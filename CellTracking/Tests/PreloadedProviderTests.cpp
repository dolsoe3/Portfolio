#include "Loading/PreloadedProvider.h"

#include "FakeCellSource.h"
#include "TestPrinters.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>

using namespace CellTracking;

TEST_CASE("미리 읽기 공급자는 만들 때 모든 칸을 한 번씩 읽는다")
{
    const FakeCellSource source;
    const GridLayout layout(WorldPosition{0.0f, 0.0f}, 4, 3, 10.0f);

    const PreloadedProvider provider(source, layout);

    REQUIRE(source.ReadCount() == 12);
}

TEST_CASE("미리 읽기 공급자는 요청을 받으면 다시 읽지 않고 바로 결과를 넣는다")
{
    const FakeCellSource source;
    const GridLayout layout(WorldPosition{0.0f, 0.0f}, 4, 3, 10.0f);
    PreloadedProvider provider(source, layout);
    const auto results = std::make_shared<ResultQueue>();

    provider.Request(CellCoord{2, 1}, 5, results);

    const std::optional<LoadResult> result = results->TryPop();
    REQUIRE(source.ReadCount() == 12);
    REQUIRE(result.has_value());
    REQUIRE(result->Cell == CellCoord{2, 1});
    REQUIRE(result->Request == 5);
    REQUIRE(result->Content.RegionName == FakeCellSource::RegionNameOf(CellCoord{2, 1}));
}

#ifdef NDEBUG
// Debug에서는 Request의 assert로 멈추는 경로라 Release에서만 확인한다.
TEST_CASE("미리 읽기 공급자는 격자 밖 칸을 요청받으면 빈 데이터를 결과로 넣는다")
{
    const FakeCellSource source;
    const GridLayout layout(WorldPosition{0.0f, 0.0f}, 4, 3, 10.0f);
    PreloadedProvider provider(source, layout);
    const auto results = std::make_shared<ResultQueue>();

    provider.Request(CellCoord{10, 10}, 5, results);

    const std::optional<LoadResult> result = results->TryPop();
    REQUIRE(result.has_value());
    REQUIRE(result->Cell == CellCoord{10, 10});
    REQUIRE(result->Request == 5);
    REQUIRE(result->Content.RegionName.empty());
    REQUIRE(result->Content.Objects.empty());
}
#endif
