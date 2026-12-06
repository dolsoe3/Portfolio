#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace CellTracking
{

// 격자의 칸 하나를 가리키는 좌표. X는 열, Y는 행이다.
struct CellCoord
{
    int X = 0;
    int Y = 0;

    friend bool operator==(const CellCoord&, const CellCoord&) = default;
};

// 월드 공간의 위치.
struct WorldPosition
{
    float X = 0.0f;
    float Y = 0.0f;
};

// 두 칸 사이의 칸 수. 대각선 이웃도 1칸으로 센다.
// 그래서 "반경 r 안의 칸"은 한 변이 2r+1인 정사각형이 된다.
[[nodiscard]] constexpr int ChebyshevDistance(CellCoord a, CellCoord b)
{
    const int dx = a.X > b.X ? a.X - b.X : b.X - a.X;
    const int dy = a.Y > b.Y ? a.Y - b.Y : b.Y - a.Y;
    return dx > dy ? dx : dy;
}

} // namespace CellTracking

template <>
struct std::hash<CellTracking::CellCoord>
{
    std::size_t operator()(const CellTracking::CellCoord& cell) const noexcept
    {
        // X와 Y를 32비트씩 이어 64비트 값 하나로 만든다. 서로 다른 칸은 서로 다른 값이 된다.
        const auto x = static_cast<std::uint32_t>(cell.X);
        const auto y = static_cast<std::uint32_t>(cell.Y);
        return std::hash<std::uint64_t>{}((static_cast<std::uint64_t>(x) << 32) | y);
    }
};
