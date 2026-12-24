#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <optional>
#include <type_traits>

namespace iconsequence {

/// Passes small values from one thread to one other thread, in order, without locks or allocation.
template <typename Value, std::size_t capacity>
class CommandQueue {
    static_assert(std::is_trivially_copyable_v<Value>);

public:
    /// Sending thread. False when the queue is full, and the value is then not sent.
    bool push(const Value& value) noexcept
    {
        const std::size_t end = written.load(std::memory_order_relaxed);
        if (end - read.load(std::memory_order_acquire) == capacity)
            return false;
        slots[end % capacity] = value;
        written.store(end + 1, std::memory_order_release);
        return true;
    }

    /// Sending thread. How many values push() will take at least.
    std::size_t room() const noexcept
    {
        return capacity - (written.load(std::memory_order_relaxed) - read.load(std::memory_order_acquire));
    }

    /// Receiving thread. How many values pop() can give at least.
    std::size_t waiting() const noexcept
    {
        return written.load(std::memory_order_acquire) - read.load(std::memory_order_relaxed);
    }

    /// Receiving thread. Empty when nothing is waiting.
    std::optional<Value> pop() noexcept
    {
        const std::size_t start = read.load(std::memory_order_relaxed);
        if (start == written.load(std::memory_order_acquire))
            return std::nullopt;
        const std::optional<Value> value = slots[start % capacity];
        read.store(start + 1, std::memory_order_release);
        return value;
    }

private:
    std::array<std::optional<Value>, capacity> slots{};
    std::atomic<std::size_t> written{0};
    std::atomic<std::size_t> read{0};
};

} // namespace iconsequence
