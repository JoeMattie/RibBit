#pragma once

#include "core/model/Racks.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <vector>

namespace iconsequence {

/// What goes through the effect that is on screen, piece by piece. A `Piece` is made of floats that are never below 0,
/// and each of them is the most of a short time. It is for a picture, so the sound thread writes on without a look at
/// who reads. While no such effect is on screen, all this costs the sound thread one look at one number in each block.
template <typename Piece>
class WatchedPieces {
public:
    static constexpr int piecesPerSecond = 200;

    WatchedPieces();
    /// Before the sound begins, or while it rests.
    void prepare(double sampleRate);

    /// From now on, the one in this place, or none. They count as in SquashOfPlaces. Screen's thread.
    void watch(std::optional<int> place);
    /// The one that is watched. Screen's thread.
    std::optional<int> place() const;
    /// All that is new since the last call or since watch(), the oldest first. A reader that is very late gets only the
    /// newest. None come while the song rests. Screen's thread.
    std::vector<Piece> takeNew();

    /// Sound thread, like all that follows. Also forgets a piece that has begun if somebody has called watch().
    bool isWatched(std::size_t place);
    void add(const Piece& frame);
    void addSilence(std::size_t frames);

private:
    using Values = std::array<float, sizeof(Piece) / sizeof(float)>;
    static_assert(sizeof(Values) == sizeof(Piece) && std::is_trivially_copyable_v<Piece>);

    static constexpr std::size_t piecesKept = 512;
    static constexpr std::size_t mostToTake = piecesKept / 2; ///< The others may be written over at this moment.
    static constexpr unsigned places = 32;
    static_assert(allEffectPlaceCount < places); // Besides them, there is a number for none.

    std::vector<std::array<std::atomic<float>, sizeof(Piece) / sizeof(float)>> pieces;
    std::atomic<std::uint64_t> written{0};
    std::atomic<unsigned> wanted{0}; ///< The place, counted from 1, or 0. Each watch() adds `places` to it.
    std::uint64_t taken = 0;         ///< Screen's thread only.

    // Sound thread only.
    int framesInPiece = 240;
    unsigned seen = 0; ///< Of `wanted`.
    Values begun{};
    int framesBegun = 0;
};

} // namespace iconsequence
