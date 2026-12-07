#include "Tracking/CellTracker.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace CellTracking
{

namespace
{

// GridLayout::CellsWithin과 같은 순서(아래 행부터, 왼쪽부터).
bool IsBeforeInRowOrder(CellCoord a, CellCoord b)
{
    return a.Y != b.Y ? a.Y < b.Y : a.X < b.X;
}

// NaN은 어느 칸으로도 바꿀 수 없다. 무한대는 격자가 가장자리 칸으로 붙이므로 괜찮다.
bool IsUsablePosition(WorldPosition position)
{
    return !std::isnan(position.X) && !std::isnan(position.Y);
}

} // namespace

CellTracker::CellTracker(GridLayout layout, TrackerConfig config)
    : _layout(std::move(layout))
    , _config(CorrectedConfig(config))
    , _hasUnreportedConfigCorrection(!Validate(config).empty())
{
}

void CellTracker::Update(WorldPosition position, std::chrono::milliseconds elapsed)
{
    if (_isNotifying)
    {
        IgnoreCallInsideHandler(false);
        return;
    }
    ReportConfigCorrectionOnce();
    if (!IsUsablePosition(position))
    {
        _warning.Notify(TrackerWarning::InvalidPositionIgnored);
        return;
    }

    // 쌓인 시간을 줄이면 확인이 그만큼 늦어진다. 거꾸로 간 시간은 흐르지 않은 것으로 본다.
    if (elapsed < std::chrono::milliseconds::zero())
    {
        _warning.Notify(TrackerWarning::NegativeElapsedTreatedAsZero);
        elapsed = std::chrono::milliseconds::zero();
    }

    // 첫 확인은 주기를 기다리지 않는다. 시작하자마자 주변 칸이 필요하다.
    // 무시한 호출이 있었으면 그 확인이 한 프레임 늦은 것이므로 역시 기다리지 않는다.
    if (_centerCell.has_value() && !_hasIgnoredCall)
    {
        _sinceLastCheck += elapsed;
        if (_sinceLastCheck < _config.CheckInterval)
        {
            return;
        }
    }

    // 남은 시간을 넘기지 않고 0으로 돌린다. 한 번 늦어졌다고 몰아서 여러 번 확인할 이유가 없다.
    _sinceLastCheck = std::chrono::milliseconds::zero();
    const bool isJump = _hasIgnoredJump;
    _hasIgnoredCall = false;
    _hasIgnoredJump = false;
    CheckPosition(position, isJump);
}

void CellTracker::Teleport(WorldPosition position)
{
    if (_isNotifying)
    {
        IgnoreCallInsideHandler(true);
        return;
    }
    ReportConfigCorrectionOnce();
    if (!IsUsablePosition(position))
    {
        _warning.Notify(TrackerWarning::InvalidPositionIgnored);
        return;
    }

    _sinceLastCheck = std::chrono::milliseconds::zero();
    _hasIgnoredCall = false;
    _hasIgnoredJump = false;
    CheckPosition(position, true);
}

std::optional<CellCoord> CellTracker::CenterCell() const
{
    return _centerCell;
}

const std::unordered_set<CellCoord>& CellTracker::ActiveCells() const
{
    return _activeCells;
}

Subscription CellTracker::SubscribeCenterCellChanged(std::function<void(CellCoord)> handler)
{
    return _centerCellChanged.Subscribe(std::move(handler));
}

Subscription CellTracker::SubscribeCellSetChanged(std::function<void(const CellSetDiff&)> handler)
{
    return _cellSetChanged.Subscribe(std::move(handler));
}

Subscription CellTracker::SubscribeWarning(std::function<void(TrackerWarning)> handler)
{
    return _warning.Subscribe(std::move(handler));
}

void CellTracker::CheckPosition(WorldPosition position, bool isJump)
{
    const CellCoord newCenter = _layout.ToCell(position);
    if (_centerCell == newCenter)
    {
        return;
    }
    _centerCell = newCenter;

    // 추가와 제거의 기준 반경이 다르다(히스테리시스).
    // 불러오는 반경 안에서 새로 필요한 칸만 추가하고, 유지 반경을 벗어난 칸만 제거한다.
    CellSetDiff diff;
    diff.IsJump = isJump;
    for (const CellCoord cell : _layout.CellsWithin(newCenter, _config.LoadRadius))
    {
        if (!_activeCells.contains(cell))
        {
            diff.Added.push_back(cell);
        }
    }
    for (const CellCoord cell : _activeCells)
    {
        if (ChebyshevDistance(cell, newCenter) > _config.RetainRadius)
        {
            diff.Removed.push_back(cell);
        }
    }
    // 집합을 돈 순서는 정해져 있지 않다. 알림 순서를 정하려고 정렬한다.
    std::ranges::sort(diff.Removed, IsBeforeInRowOrder);

    for (const CellCoord cell : diff.Removed)
    {
        _activeCells.erase(cell);
    }
    _activeCells.insert(diff.Added.begin(), diff.Added.end());

    // 상태를 다 바꾼 뒤에 알린다. 받는 쪽이 ActiveCells()를 읽으면 바뀐 뒤의 집합을 본다.
    _isNotifying = true;
    _centerCellChanged.Notify(newCenter);
    if (!diff.IsEmpty())
    {
        _cellSetChanged.Notify(diff);
    }
    _isNotifying = false;
}

void CellTracker::IgnoreCallInsideHandler(bool isJump)
{
    _hasIgnoredCall = true;
    _hasIgnoredJump = _hasIgnoredJump || isJump;
    _warning.Notify(TrackerWarning::CallInsideHandlerIgnored);
}

void CellTracker::ReportConfigCorrectionOnce()
{
    if (!_hasUnreportedConfigCorrection)
    {
        return;
    }

    _hasUnreportedConfigCorrection = false;
    _warning.Notify(TrackerWarning::InvalidConfigCorrected);
}

} // namespace CellTracking
