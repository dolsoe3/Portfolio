#include "Features/ObjectSpawner.h"

#include <cassert>

namespace CellTracking
{

ObjectSpawner::ObjectSpawner(CellLoader& loader)
    : _appliedSubscription(
          loader.SubscribeCellApplied([this](CellCoord cell, const CellContent& content) { Spawn(cell, content); }))
    , _releasedSubscription(loader.SubscribeCellReleased([this](CellCoord cell) { Despawn(cell); }))
{
}

std::size_t ObjectSpawner::LiveObjectCount() const
{
    return _liveObjectCount;
}

std::size_t ObjectSpawner::CountIn(CellCoord cell) const
{
    const auto found = _liveObjects.find(cell);
    return found != _liveObjects.end() ? found->second.size() : 0;
}

void ObjectSpawner::Spawn(CellCoord cell, const CellContent& content)
{
    // 로더는 같은 칸을 해제 없이 두 번 적용하지 않는다.
    // 어기면 Debug에서는 멈추고, Release에서는 먼저 만든 것을 그대로 둔다.
    const bool isInserted = _liveObjects.emplace(cell, content.Objects).second;
    assert(isInserted);
    if (!isInserted)
    {
        return;
    }

    _liveObjectCount += content.Objects.size();
}

void ObjectSpawner::Despawn(CellCoord cell)
{
    const auto found = _liveObjects.find(cell);
    if (found == _liveObjects.end())
    {
        // 이 생성기를 만들기 전에 적용된 칸이다. 만든 오브젝트가 없다(생성자 주석).
        return;
    }

    _liveObjectCount -= found->second.size();
    _liveObjects.erase(found);
}

} // namespace CellTracking
