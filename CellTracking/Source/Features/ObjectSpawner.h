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
    // 가정: 로더가 칸을 적용하기 전에 만든다.
    // 어기면: 이미 적용된 칸의 오브젝트는 만들지 않는다. 그 칸이 해제될 때는 지울 것이 없어 조용히 넘어간다.
    // 필요해지면: 로더에 적용된 칸 목록을 읽는 함수를 두고, 만들 때 그 칸들을 훑어 오브젝트를 만든다.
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

    // this를 잡은 구독은 맨 뒤에 둔다. 멤버는 선언의 역순으로 없어지므로 구독이 먼저 풀리고 기록이 그 뒤에 없어진다.
    Subscription _appliedSubscription;
    Subscription _releasedSubscription;
};

} // namespace CellTracking
