#include "synth/engine/HeardValues.h"

#include "synth/engine/SongAutomation.h"

#include <cmath>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {
constexpr float asInSong = std::numeric_limits<float>::quiet_NaN();
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
} // namespace

HeardValues::HeardValues() : values(automated::count)
{
    for (auto& value : values)
        value.store(asInSong, std::memory_order_relaxed);
}

void HeardValues::setAsInSong(std::size_t control) noexcept
{
    write(control, asInSong);
}

void HeardValues::write(std::size_t control, float value) noexcept
{
    values[control].store(value, std::memory_order_relaxed);
    hasChanged = true;
}

void HeardValues::publish(std::uint64_t songsTaken, std::uint64_t commandsTaken) noexcept
{
    if (std::exchange(hasChanged, false))
        changes.fetch_add(1, std::memory_order_release);
    songs.store(songsTaken, std::memory_order_release);
    commands.store(commandsTaken, std::memory_order_release);
}

HeardValues::News HeardValues::news() const noexcept
{
    return {.songs = songs.load(std::memory_order_acquire),
        .commands = commands.load(std::memory_order_acquire),
        .changes = changes.load(std::memory_order_acquire)};
}

std::optional<float> HeardValues::at(std::size_t control) const noexcept
{
    const float value = values[control].load(std::memory_order_relaxed);
    return std::isnan(value) ? std::nullopt : std::optional(value);
}

} // namespace iconsequence
