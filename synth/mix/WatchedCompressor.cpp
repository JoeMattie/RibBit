#include "synth/mix/WatchedCompressor.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<unsigned>::is_always_lock_free);
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

WatchedCompressor::WatchedCompressor() : pieces(piecesKept) {}

void WatchedCompressor::prepare(double sampleRate)
{
    framesInPiece = static_cast<int>(std::lround(sampleRate / piecesPerSecond));
}

void WatchedCompressor::watch(std::optional<int> place)
{
    const unsigned rounds = wanted.load(std::memory_order_relaxed) / places + 1;
    wanted.store(rounds * places + static_cast<unsigned>(place.value_or(-1) + 1), std::memory_order_relaxed);
    taken = written.load(std::memory_order_acquire);
}

std::optional<int> WatchedCompressor::place() const
{
    const unsigned counted = wanted.load(std::memory_order_relaxed) % places;
    return counted == 0 ? std::nullopt : std::optional(static_cast<int>(counted) - 1);
}

std::vector<CompressedPiece> WatchedCompressor::takeNew()
{
    const std::uint64_t end = written.load(std::memory_order_acquire);
    const std::size_t count = std::min(static_cast<std::size_t>(end - taken), mostToTake);
    taken = end;
    std::vector<CompressedPiece> result(count);
    for (std::size_t number = 0; number < count; ++number) {
        const auto& piece = pieces[static_cast<std::size_t>((end - count + number) % piecesKept)];
        result[number] = {piece[0].load(std::memory_order_relaxed), piece[1].load(std::memory_order_relaxed),
            piece[2].load(std::memory_order_relaxed)};
    }
    return result;
}

bool WatchedCompressor::isWatched(std::size_t place)
{
    const unsigned now = wanted.load(std::memory_order_relaxed);
    if (std::exchange(seen, now) != now) {
        begun = {};
        framesBegun = 0;
    }
    return now % places == place + 1;
}

void WatchedCompressor::add(const CompressedPiece& frame)
{
    // In this order, something that is not a number never gets in.
    begun.before = std::max(begun.before, frame.before);
    begun.squashed = std::max(begun.squashed, frame.squashed);
    begun.after = std::max(begun.after, frame.after);
    if (++framesBegun < framesInPiece)
        return;
    const std::uint64_t number = written.load(std::memory_order_relaxed); // Nobody else changes it.
    auto& piece = pieces[static_cast<std::size_t>(number % piecesKept)];
    piece[0].store(begun.before, std::memory_order_relaxed);
    piece[1].store(begun.squashed, std::memory_order_relaxed);
    piece[2].store(begun.after, std::memory_order_relaxed);
    written.store(number + 1, std::memory_order_release);
    begun = {};
    framesBegun = 0;
}

void WatchedCompressor::addSilence(std::size_t frames)
{
    for (std::size_t frame = 0; frame < frames; ++frame)
        add({});
}

} // namespace iconsequence
