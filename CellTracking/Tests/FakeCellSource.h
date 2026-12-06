#pragma once

#include "Loading/ICellSource.h"

#include <atomic>
#include <string>

// 칸 좌표로 정해지는 데이터를 돌려주고, 읽은 횟수를 센다.
// - 지역 이름: 5x5칸이 한 지역이다. 예) (7, 3) → "지역 1-0"
// - 오브젝트: 칸마다 하나, 종류 번호는 칸의 X
// - 데이터 판: 바꾸면 그 뒤에 읽은 지역 이름에 판 번호가 붙는다. 옛 데이터와 새 데이터를 가릴 때 쓴다
class FakeCellSource final : public CellTracking::ICellSource
{
public:
    [[nodiscard]] CellTracking::CellContent Read(CellTracking::CellCoord cell) const override
    {
        // 작업 스레드에서도 불리므로 횟수와 판 번호는 원자적으로 다룬다.
        ++_readCount;

        CellTracking::CellContent content;
        content.RegionName = RegionNameOf(cell, _dataVersion.load());
        content.Objects.push_back(CellTracking::PlacedObject{cell.X, CellTracking::WorldPosition{}});
        return content;
    }

    void SetDataVersion(int version)
    {
        _dataVersion.store(version);
    }

    [[nodiscard]] int ReadCount() const
    {
        return _readCount.load();
    }

    [[nodiscard]] static std::string RegionNameOf(CellTracking::CellCoord cell, int dataVersion = 0)
    {
        std::string name = "지역 " + std::to_string(cell.X / 5) + "-" + std::to_string(cell.Y / 5);
        if (dataVersion != 0)
        {
            name += " (판 " + std::to_string(dataVersion) + ")";
        }
        return name;
    }

private:
    mutable std::atomic<int> _readCount{0};
    std::atomic<int> _dataVersion{0};
};
