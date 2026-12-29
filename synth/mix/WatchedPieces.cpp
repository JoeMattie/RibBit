#include "synth/mix/WatchedPieces.h"

#include "synth/mix/WatchedCompressor.h"
#include "synth/mix/WatchedSends.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace iconsequence {

static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<unsigned>::is_always_lock_free);
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

template <typename Piece>
WatchedPieces<Piece>::WatchedPieces() : pieces(piecesKept) {}

template <typename Piece>
void WatchedPieces<Piece>::prepare(double sampleRate)
{
    framesInPiece = static_cast<int>(std::lround(sampleRate / piecesPerSecond));
}

template <typename Piece>
void WatchedPieces<Piece>::watch(std::optional<int> place)
{
    const unsigned rounds = wanted.load(std::memory_order_relaxed) / places + 1;
    wanted.store(rounds * places + static_cast<unsigned>(place.value_or(-1) + 1), std::memory_order_relaxed);
    taken = written.load(std::memory_order_acquire);
}

template <typename Piece>
std::optional<int> WatchedPieces<Piece>::place() const
{
    const unsigned counted = wanted.load(std::memory_order_relaxed) % places;
    return counted == 0 ? std::nullopt : std::optional(static_cast<int>(counted) - 1);
}

template <typename Piece>
std::vector<Piece> WatchedPieces<Piece>::takeNew()
{
    const std::uint64_t end = written.load(std::memory_order_acquire);
    const std::size_t count = std::min(static_cast<std::size_t>(end - taken), mostToTake);
    taken = end;
    std::vector<Piece> result(count);
    for (std::size_t number = 0; number < count; ++number) {
        const auto& piece = pieces[static_cast<std::size_t>((end - count + number) % piecesKept)];
        Values values{};
        for (std::size_t value = 0; value < values.size(); ++value)
            values[value] = piece[value].load(std::memory_order_relaxed);
        result[number] = std::bit_cast<Piece>(values);
    }
    return result;
}

template <typename Piece>
bool WatchedPieces<Piece>::isWatched(std::size_t place)
{
    const unsigned now = wanted.load(std::memory_order_relaxed);
    if (std::exchange(seen, now) != now) {
        begun = {};
        framesBegun = 0;
    }
    return now % places == place + 1;
}

template <typename Piece>
void WatchedPieces<Piece>::add(const Piece& frame)
{
    const auto values = std::bit_cast<Values>(frame);
    for (std::size_t value = 0; value < values.size(); ++value)
        begun[value] = std::max(begun[value], values[value]); // In this order, what is not a number never gets in.
    if (++framesBegun < framesInPiece)
        return;
    const std::uint64_t number = written.load(std::memory_order_relaxed); // Nobody else changes it.
    auto& piece = pieces[static_cast<std::size_t>(number % piecesKept)];
    for (std::size_t value = 0; value < begun.size(); ++value)
        piece[value].store(begun[value], std::memory_order_relaxed);
    written.store(number + 1, std::memory_order_release);
    begun = {};
    framesBegun = 0;
}

template <typename Piece>
void WatchedPieces<Piece>::addSilence(std::size_t frames)
{
    for (std::size_t frame = 0; frame < frames; ++frame)
        add({});
}

template class WatchedPieces<CompressedPiece>;
template class WatchedPieces<SentPiece>;

} // namespace iconsequence
