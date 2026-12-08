#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace CellTracking
{

namespace Detail
{

// 구독을 풀 때 필요한 것만 남긴 인터페이스.
// Subscription이 Event의 인자 타입을 몰라도 되게 한다.
class IHandlerRegistry
{
public:
    virtual ~IHandlerRegistry() = default;
    virtual void Remove(std::uint64_t handlerId) = 0;
};

} // namespace Detail

// 구독 핸들. 핸들이 사라지면 구독이 풀린다.
// 구독 목록은 약한 참조로만 잡는다. 그래서 발행자가 먼저 사라져도 핸들은 안전하다.
// 옮길 수는 있고 복사할 수는 없다. 구독 하나에 해제하는 쪽도 하나다.
class [[nodiscard]] Subscription
{
public:
    Subscription() = default;

    Subscription(std::weak_ptr<Detail::IHandlerRegistry> registry, std::uint64_t handlerId)
        : _registry(std::move(registry))
        , _handlerId(handlerId)
    {
    }

    ~Subscription()
    {
        Reset();
    }

    Subscription(Subscription&& other) noexcept
        : _registry(std::move(other._registry))
        , _handlerId(std::exchange(other._handlerId, 0))
    {
    }

    Subscription& operator=(Subscription&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            _registry = std::move(other._registry);
            _handlerId = std::exchange(other._handlerId, 0);
        }
        return *this;
    }

    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;

    // 지금 구독을 푼다. 이미 풀렸거나 발행자가 사라졌으면 아무 일도 하지 않는다.
    void Reset()
    {
        if (const std::shared_ptr<Detail::IHandlerRegistry> registry = _registry.lock())
        {
            registry->Remove(_handlerId);
        }
        _registry.reset();
        _handlerId = 0;
    }

private:
    std::weak_ptr<Detail::IHandlerRegistry> _registry;
    std::uint64_t _handlerId = 0;
};

// 알림. 구독한 처리기들을 구독한 순서대로 부른다.
//
// 처리기 안에서 할 수 있는 것과 없는 것:
// - 구독을 풀 수 있다. 풀린 처리기는 같은 알림 안에서도 그 뒤로 불리지 않는다
// - 새로 구독할 수 있다. 새 처리기는 다음 알림부터 불린다
// - 같은 알림을 다시 보내지 않는다. Debug에서는 assert로 멈춘다. Release에서는 구독 목록이 깨지지 않게 하지만,
//   안쪽 알림이 남은 처리기에 바깥 알림보다 먼저 닿아 받는 순서가 어긋난다
//
// 가정: 한 스레드에서만 쓴다. 잠금이 없다.
// 어기면: 구독 목록을 두 스레드가 동시에 고쳐 데이터 경쟁이 생긴다. 막는 장치는 없다.
// 필요해지면: 구독 목록에 뮤텍스를 두고, 알릴 때는 부를 처리기를 잠금 안에서 복사해 잠금 밖에서 부른다.
//
// 가정: 처리기 안에서 이 알림을 가진 객체(발행자)를 없애지 않는다.
// 어기면: 이 알림 자신은 알림이 끝날 때까지 구독 목록을 붙잡아 두어 끝까지 안전하게 돈다. 남은 처리기도 이번 알림은
// 받는다.
//         하지만 발행자는 Notify가 돌아온 뒤에도 자기 멤버를 쓰므로 해제된 메모리에 접근한다.
// 필요해지면: 발행자를 없애는 일을 프레임 끝으로 미룬다. 또는 발행자가 알림마다 자기가 살아 있는지 확인한다.
template <typename... TArgs>
class Event
{
public:
    using Handler = std::function<void(TArgs...)>;

    Event()
        : _registry(std::make_shared<Registry>())
    {
    }

    // 구독 핸들이 이 객체의 구독 목록을 가리키므로 복사·이동하지 않는다.
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    // 빈 처리기는 코드 실수라 Debug에서는 assert로 멈춘다.
    // Release에서는 구독하지 않고 빈 핸들을 돌려준다. 저장하면 알릴 때 부를 수 없어 프로그램이 끝난다.
    // 이 부품에는 경고를 보낼 곳이 없어 알리지는 않는다.
    [[nodiscard]] Subscription Subscribe(Handler handler)
    {
        assert(handler);
        if (!handler)
        {
            return Subscription();
        }

        const std::uint64_t handlerId = _registry->Add(std::move(handler));
        return Subscription(_registry, handlerId);
    }

    void Notify(TArgs... args)
    {
        // 처리기가 발행자를 없애 이 객체가 사라져도, 알림이 끝날 때까지 구독 목록이 남도록 붙잡는다.
        const std::shared_ptr<Registry> registry = _registry;
        registry->Notify(args...);
    }

private:
    class Registry final : public Detail::IHandlerRegistry
    {
    public:
        std::uint64_t Add(Handler handler)
        {
            const std::uint64_t handlerId = _nextHandlerId++;
            _entries.push_back(std::make_unique<Entry>(handlerId, std::move(handler)));
            return handlerId;
        }

        void Remove(std::uint64_t handlerId) override
        {
            const auto found = std::find_if(_entries.begin(), _entries.end(),
                                            [handlerId](const auto& entry) { return entry->Id == handlerId; });
            if (found == _entries.end())
            {
                return;
            }

            if (_notifyDepth > 0)
            {
                // 알림 도중에 목록에서 빼면 도는 순서가 흐트러진다. 표시만 하고 가장 바깥 알림이 끝난 뒤 뺀다.
                (*found)->IsRemoved = true;
                _hasRemovedEntry = true;
            }
            else
            {
                _entries.erase(found);
            }
        }

        void Notify(TArgs... args)
        {
            assert(_notifyDepth == 0 && "알림 도중 같은 알림을 다시 보낼 수 없다");
            // Release에서는 다시 보낸 알림도 돈다. 그래서 알림 중인지를 참·거짓이 아니라 깊이로 센다.
            // 안쪽 알림이 끝났다고 알림 중이 아니게 되면, 바깥 알림이 도는 중에 목록에서 항목이 바로 빠진다.
            ++_notifyDepth;

            // 알림 도중 새로 구독한 처리기는 이번에 부르지 않는다. 시작할 때의 개수만 돈다.
            const std::size_t entryCount = _entries.size();
            for (std::size_t i = 0; i < entryCount; ++i)
            {
                // 처리기가 새로 구독하면 목록이 다시 잡힐 수 있다.
                // 항목은 unique_ptr로 따로 잡혀 있어 지금 부르는 처리기의 주소는 그대로다.
                Entry& entry = *_entries[i];
                if (!entry.IsRemoved)
                {
                    entry.Callback(args...);
                }
            }

            --_notifyDepth;
            if (_notifyDepth == 0 && _hasRemovedEntry)
            {
                std::erase_if(_entries, [](const auto& entry) { return entry->IsRemoved; });
                _hasRemovedEntry = false;
            }
        }

    private:
        struct Entry
        {
            Entry(std::uint64_t id, Handler callback)
                : Id(id)
                , Callback(std::move(callback))
            {
            }

            std::uint64_t Id = 0;
            Handler Callback;
            bool IsRemoved = false;
        };

        std::vector<std::unique_ptr<Entry>> _entries;
        std::uint64_t _nextHandlerId = 1;
        int _notifyDepth = 0;
        bool _hasRemovedEntry = false;
    };

    std::shared_ptr<Registry> _registry;
};

} // namespace CellTracking
