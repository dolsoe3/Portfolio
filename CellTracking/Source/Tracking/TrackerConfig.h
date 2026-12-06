#pragma once

#include <chrono>
#include <vector>

namespace CellTracking
{

// 추적기 설정. 기본값을 두지 않는다. 쓰는 쪽이 자기 게임에 맞는 값을 정한다.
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

enum class TrackerConfigError
{
    NegativeLoadRadius,
    RetainSmallerThanLoad,
    NonPositiveCheckInterval,
};

// 설정의 잘못을 모두 찾아 돌려준다. 비어 있으면 올바른 설정이다.
[[nodiscard]] std::vector<TrackerConfigError> Validate(const TrackerConfig& config);

} // namespace CellTracking
