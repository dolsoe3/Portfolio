#pragma once

#include "Core/CellCoord.h"
#include "Core/Event.h"
#include "Loading/CellContent.h"
#include "Loading/CellLoader.h"

#include <cstddef>
#include <unordered_map>
#include <vector>

namespace CellTracking
{

// 칸 데이터가 적용되면 그 칸의 오브젝트를 만들고, 칸이 해제되면 지운다.
// 실제 게임이라면 여기서 액터를 만들고 지운다. 이 예시는 만든 오브젝트를 칸별로 기록만 한다.
class ObjectSpawner
{
public:
    explicit ObjectSpawner(CellLoader& loader);

    // 구독 처리기가 this를 잡고 있으므로 복사·이동하지 않는다.
    ObjectSpawner(const ObjectSpawner&) = delete;
    ObjectSpawner& operator=(const ObjectSpawner&) = delete;

    [[nodiscard]] std::size_t LiveObjectCount() const;
    [[nodiscard]] std::size_t CountIn(CellCoord cell) const;

private:
    void Spawn(CellCoord cell, const CellContent& content);
    void Despawn(CellCoord cell);

    std::unordered_map<CellCoord, std::vector<PlacedObject>> _liveObjects;
    std::size_t _liveObjectCount = 0;

    Subscription _appliedSubscription;
    Subscription _releasedSubscription;
};

} // namespace CellTracking
