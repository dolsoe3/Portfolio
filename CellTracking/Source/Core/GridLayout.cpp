#include "Core/GridLayout.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace CellTracking
{

namespace
{

// 한 축의 위치를 칸 번호로 바꾼다. 범위 밖은 양 끝 칸으로 붙인다.
int ToCellIndex(float offset, float cellSize, int cellCount)
{
    const float index = std::floor(offset / cellSize);
    const float lastIndex = static_cast<float>(cellCount - 1);

    // 정수로 바꾸기 전에 자른다. 아주 먼 위치를 그대로 바꾸면 int 범위를 넘는다.
    return static_cast<int>(std::clamp(index, 0.0f, lastIndex));
}

} // namespace

GridLayout::GridLayout(WorldPosition origin, int columnCount, int rowCount, float cellSize)
    : _origin(origin)
    , _columnCount(columnCount)
    , _rowCount(rowCount)
    , _cellSize(cellSize)
{
    assert(columnCount > 0 && rowCount > 0);
    assert(cellSize > 0.0f);
}

CellCoord GridLayout::ToCell(WorldPosition position) const
{
    assert(!std::isnan(position.X) && !std::isnan(position.Y));

    return CellCoord{
        ToCellIndex(position.X - _origin.X, _cellSize, _columnCount),
        ToCellIndex(position.Y - _origin.Y, _cellSize, _rowCount),
    };
}

bool GridLayout::Contains(CellCoord cell) const
{
    return cell.X >= 0 && cell.X < _columnCount && cell.Y >= 0 && cell.Y < _rowCount;
}

std::vector<CellCoord> GridLayout::CellsWithin(CellCoord center, int radius) const
{
    assert(radius >= 0);

    const int minX = std::max(center.X - radius, 0);
    const int maxX = std::min(center.X + radius, _columnCount - 1);
    const int minY = std::max(center.Y - radius, 0);
    const int maxY = std::min(center.Y + radius, _rowCount - 1);

    std::vector<CellCoord> cells;
    if (minX > maxX || minY > maxY)
    {
        return cells;
    }

    cells.reserve(static_cast<std::size_t>(maxX - minX + 1) * static_cast<std::size_t>(maxY - minY + 1));
    for (int y = minY; y <= maxY; ++y)
    {
        for (int x = minX; x <= maxX; ++x)
        {
            cells.push_back(CellCoord{x, y});
        }
    }
    return cells;
}

std::vector<CellCoord> GridLayout::AllCells() const
{
    std::vector<CellCoord> cells;
    cells.reserve(static_cast<std::size_t>(_columnCount) * static_cast<std::size_t>(_rowCount));
    for (int y = 0; y < _rowCount; ++y)
    {
        for (int x = 0; x < _columnCount; ++x)
        {
            cells.push_back(CellCoord{x, y});
        }
    }
    return cells;
}

} // namespace CellTracking
