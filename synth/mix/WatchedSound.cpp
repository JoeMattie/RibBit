#include "synth/mix/WatchedSound.h"

namespace iconsequence {

static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<int>::is_always_lock_free);
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

WatchedSound::WatchedSound() : samples(2 * framesKept) {}

void WatchedSound::watch(std::optional<int> place)
{
    watchedSince = framesHeard();
    watchedPlace.store(place.value_or(none), std::memory_order_relaxed);
}

std::optional<int> WatchedSound::place() const
{
    const int place = watchedPlace.load(std::memory_order_relaxed);
    return place == none ? std::nullopt : std::optional(place);
}

void WatchedSound::copyNewest(StereoBlock out) const
{
    const std::uint64_t end = framesHeard();
    const std::size_t frames = out.left.size();
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const std::uint64_t before = frames - frame; // The end.
        const bool isThere = end - watchedSince >= before;
        const std::size_t at = 2 * static_cast<std::size_t>((end - before) % framesKept);
        out.left[frame] = isThere ? samples[at].load(std::memory_order_relaxed) : 0;
        out.right[frame] = isThere ? samples[at + 1].load(std::memory_order_relaxed) : 0;
    }
}

void WatchedSound::add(std::span<const float> left, std::span<const float> right)
{
    const std::uint64_t start = written.load(std::memory_order_relaxed); // Nobody else changes it.
    for (std::size_t frame = 0; frame < left.size(); ++frame) {
        const std::size_t at = 2 * static_cast<std::size_t>((start + frame) % framesKept);
        samples[at].store(left[frame], std::memory_order_relaxed);
        samples[at + 1].store(right[frame], std::memory_order_relaxed);
    }
    written.store(start + left.size(), std::memory_order_release);
}

void SoundToScreen::add(std::span<const float> left, std::span<const float> right) const
{
    for (WatchedSound* watcher : watchers)
        if (watcher != nullptr)
            watcher->add(left, right);
}

void WatchedSounds::handOverTo(WatchedSounds& other)
{
    const auto handOver = [](WatchedSound& from, WatchedSound& to) {
        const std::optional<int> place = from.place();
        from.watch(std::nullopt);
        to.watch(place);
    };
    handOver(inLargeView, other.inLargeView);
    for (std::size_t number = 0; number < onPedals.size(); ++number)
        handOver(onPedals[number], other.onPedals[number]);
}

SoundToScreen WatchedSounds::watchersOf(std::size_t place)
{
    const auto ifWatched = [place](WatchedSound& sound) { return sound.isWatched(place) ? &sound : nullptr; };
    return {ifWatched(inLargeView), ifWatched(onPedal(numberInRack(static_cast<int>(place)) - 1))};
}

} // namespace iconsequence
