#pragma once

#include <chrono>
#include <vector>

namespace CellTracking
{

// 추적기 설정. 기본값을 두지 않는다. 쓰는 쪽이 자기 게임에 맞는 값을 정한다.
// 멤버의 0은 "정하지 않음"이다. 아무것도 정하지 않으면 확인 주기 0으로 Validate()에 걸린다.
// 다만 주기만 정하고 반경을 잊으면 반경 0·0은 올바른 값(중심 칸만 추적)이라 걸리지 않는다.
struct TrackerConfig
{
    // 중심 칸에서 이 반경 안의 칸이 필요하다.
    int LoadRadius = 0;

    // 활성 칸은 중심 칸에서 이 반경을 벗어나야 해제한다.
    // 불러오는 반경보다 넓게 두면, 경계를 왔다 갔다 할 때 같은 칸을 불러오고 해제하기를 반복하지 않는다.
    int RetainRadius = 0;

    // 위치를 이 주기마다 확인한다. 조작 반응이 아니라 주변 데이터 준비라서 매 프레임 볼 필요가 없다.
    std::chrono::milliseconds CheckInterval{0};
};

// 설정의 잘못.
enum class TrackerConfigError
{
    // 불러오는 반경이 음수다.
    NegativeLoadRadius,

    // 유지 반경이 불러오는 반경보다 작다. 불러온 칸을 그 자리에서 해제해 활성 칸 집합에 구멍이 생긴다.
    // 불러오는 반경이 음수면 0으로 보고 비교한다. CorrectedConfig()가 0으로 올리기 때문이다.
    RetainSmallerThanLoad,

    // 확인 주기가 0 이하다. 대개 정하는 것을 잊은 값이다.
    NonPositiveCheckInterval,
};

// 설정의 잘못을 모두 찾아 돌려준다. 비어 있으면 올바른 설정이다.
// 설정을 읽은 곳에서 불러 결과를 알린다(로그 등). 추적기를 만들기 전에 부른다.
[[nodiscard]] std::vector<TrackerConfigError> Validate(const TrackerConfig& config);

// 잘못을 상태가 깨지지 않는 값으로 바로잡은 설정. 올바른 설정은 그대로 돌려준다.
// - 음수인 불러오는 반경은 0으로
// - 불러오는 반경보다 작은 유지 반경은 불러오는 반경으로
// - 0 이하인 확인 주기는 0으로. 0은 Update마다 확인한다는 뜻이다. 잦을 뿐 상태는 깨지지 않는다
[[nodiscard]] TrackerConfig CorrectedConfig(const TrackerConfig& config);

} // namespace CellTracking
