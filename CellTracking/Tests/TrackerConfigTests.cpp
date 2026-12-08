#include "Tracking/TrackerConfig.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

using namespace CellTracking;
using namespace std::chrono_literals;

namespace
{

bool HasError(const std::vector<TrackerConfigError>& errors, TrackerConfigError error)
{
    return std::ranges::find(errors, error) != errors.end();
}

} // namespace

TEST_CASE("올바른 설정은 오류가 없다")
{
    REQUIRE(Validate(TrackerConfig{1, 2, 100ms}).empty());
    REQUIRE(Validate(TrackerConfig{0, 0, 1ms}).empty());
}

TEST_CASE("불러오는 반경이 음수면 설정 오류다")
{
    REQUIRE(HasError(Validate(TrackerConfig{-1, 0, 100ms}), TrackerConfigError::NegativeLoadRadius));
}

TEST_CASE("유지 반경이 불러오는 반경보다 작으면 설정 오류다")
{
    REQUIRE(HasError(Validate(TrackerConfig{2, 1, 100ms}), TrackerConfigError::RetainSmallerThanLoad));
}

TEST_CASE("확인 주기가 0 이하이면 설정 오류다")
{
    REQUIRE(HasError(Validate(TrackerConfig{1, 2, 0ms}), TrackerConfigError::NonPositiveCheckInterval));
    REQUIRE(HasError(Validate(TrackerConfig{1, 2, -1ms}), TrackerConfigError::NonPositiveCheckInterval));
}

TEST_CASE("잘못이 여럿이면 모두 알려 준다")
{
    const std::vector<TrackerConfigError> errors = Validate(TrackerConfig{-1, -2, 0ms});

    REQUIRE(errors.size() == 3);
    REQUIRE(HasError(errors, TrackerConfigError::NegativeLoadRadius));
    REQUIRE(HasError(errors, TrackerConfigError::RetainSmallerThanLoad));
    REQUIRE(HasError(errors, TrackerConfigError::NonPositiveCheckInterval));
}

TEST_CASE("올바른 설정은 바로잡아도 그대로다")
{
    const TrackerConfig corrected = CorrectedConfig(TrackerConfig{1, 2, 100ms});

    REQUIRE(corrected.LoadRadius == 1);
    REQUIRE(corrected.RetainRadius == 2);
    REQUIRE(corrected.CheckInterval == 100ms);
}

TEST_CASE("잘못된 설정은 상태가 깨지지 않는 값으로 바로잡는다")
{
    const TrackerConfig smallRetain = CorrectedConfig(TrackerConfig{2, 1, 100ms});
    const TrackerConfig allWrong = CorrectedConfig(TrackerConfig{-1, -2, -5ms});

    REQUIRE(smallRetain.RetainRadius == 2);
    REQUIRE(allWrong.LoadRadius == 0);
    REQUIRE(allWrong.RetainRadius == 0);
    REQUIRE(allWrong.CheckInterval == 0ms);
}

// 작은 범위를 빠짐없이 돌며, 바로잡기가 바꾼 값마다 그에 맞는 오류가 있는지 본다.
// 반대 방향은 성립하지 않는다. 확인 주기 0은 오류지만 바로잡아도 0이다.
TEST_CASE("바로잡기가 바꾸는 값은 모두 검사가 오류로 알린다")
{
    std::vector<std::string> missedConfigs;
    for (int loadRadius = -3; loadRadius <= 3; ++loadRadius)
    {
        for (int retainRadius = -3; retainRadius <= 3; ++retainRadius)
        {
            for (int intervalMs = -2; intervalMs <= 2; ++intervalMs)
            {
                const TrackerConfig config{loadRadius, retainRadius, std::chrono::milliseconds{intervalMs}};
                const std::vector<TrackerConfigError> errors = Validate(config);
                const TrackerConfig corrected = CorrectedConfig(config);

                const bool isLoadMissed = corrected.LoadRadius != config.LoadRadius &&
                                          !HasError(errors, TrackerConfigError::NegativeLoadRadius);
                const bool isRetainMissed = corrected.RetainRadius != config.RetainRadius &&
                                            !HasError(errors, TrackerConfigError::RetainSmallerThanLoad);
                const bool isIntervalMissed = corrected.CheckInterval != config.CheckInterval &&
                                              !HasError(errors, TrackerConfigError::NonPositiveCheckInterval);
                if (isLoadMissed || isRetainMissed || isIntervalMissed)
                {
                    missedConfigs.push_back("{" + std::to_string(loadRadius) + ", " + std::to_string(retainRadius) +
                                            ", " + std::to_string(intervalMs) + "ms}");
                }
            }
        }
    }

    REQUIRE(missedConfigs == std::vector<std::string>{});
}
