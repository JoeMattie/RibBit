#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <utility>

namespace iconsequence {

/// Hands whole objects from the screen's thread to the sound thread without locks.
///
/// Only the screen's thread allocates and frees. An object the sound thread never picked up is freed
/// at the next publish(). One that it did pick up is freed after it has moved on to a newer one.
template <typename Value>
class Handover {
public:
    Handover() = default;
    Handover(const Handover&) = delete;
    Handover& operator=(const Handover&) = delete;

    /// Screen's thread.
    void publish(Value value)
    {
        std::unique_ptr<Item> item(new Item{std::move(value), ++lastNumber});
        const bool lastWasPickedUp = waiting.exchange(item.get(), std::memory_order_acq_rel) == nullptr;
        if (newestPublished && lastWasPickedUp)
            pickedUp.push_back(std::move(newestPublished));
        newestPublished = std::move(item);

        const std::uint64_t inUse = numberInUse.load(std::memory_order_acquire);
        while (!pickedUp.empty() && pickedUp.front()->number < inUse)
            pickedUp.pop_front();
    }

    /// Sound thread. The newest object, or null before the first publish(). Valid until the next call.
    const Value* newest() noexcept
    {
        if (Item* item = waiting.exchange(nullptr, std::memory_order_acq_rel)) {
            current = item;
            numberInUse.store(item->number, std::memory_order_release);
        }
        return current ? &current->value : nullptr;
    }

private:
    struct Item {
        const Value value;
        std::uint64_t number;
    };

    std::atomic<Item*> waiting{nullptr};
    std::atomic<std::uint64_t> numberInUse{0};

    // Screen's thread only.
    std::deque<std::unique_ptr<Item>> pickedUp;
    std::unique_ptr<Item> newestPublished;
    std::uint64_t lastNumber = 0;

    // Sound thread only.
    Item* current = nullptr;
};

} // namespace iconsequence
