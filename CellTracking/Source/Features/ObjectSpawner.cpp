#include "Features/ObjectSpawner.h"

#include <cassert>

namespace CellTracking
{

ObjectSpawner::ObjectSpawner(CellLoader& loader)
    : _appliedSubscription(
          loader.CellApplied.Subscribe([this](CellCoord cell, const CellContent& content) { Spawn(cell, content); }))
    , _releasedSubscription(loader.CellReleased.Subscribe([this](CellCoord cell) { Despawn(cell); }))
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
    assert(!_liveObjects.contains(cell));

    _liveObjects.emplace(cell, content.Objects);
    _liveObjectCount += content.Objects.size();
}

void ObjectSpawner::Despawn(CellCoord cell)
{
    const auto found = _liveObjects.find(cell);
    if (found == _liveObjects.end())
    {
        return;
    }

    _liveObjectCount -= found->second.size();
    _liveObjects.erase(found);
}

} // namespace CellTracking
