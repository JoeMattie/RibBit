#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

/// What a compressor did with a short piece of sound.
struct CompressedPiece {
    float before = 0;   ///< How loud all together was, as the compressor measures it. 1 is 0 dB there.
    float squashed = 0; ///< The most that it took away, in decibels. Its Gain does not count.
    float after = 0;    ///< The loudest sample that came out, also with its Gain.

    friend bool operator==(const CompressedPiece&, const CompressedPiece&) = default;
};

/// What goes through the compressor that is on screen, piece by piece. It is for a picture, so the sound thread writes
/// on without a look at who reads. While no compressor is on screen, all this costs the sound thread one look at one
/// number in each block.
class WatchedCompressor {
public:
    static constexpr int piecesPerSecond = 200;

    WatchedCompressor();
    /// Before the sound begins, or while it rests.
    void prepare(double sampleRate);

    /// From now on, the one in this place, or none. They count as in SquashOfPlaces. Screen's thread.
    void watch(std::optional<int> place);
    /// The one that is watched. Screen's thread.
    std::optional<int> place() const;
    /// All that is new since the last call or since watch(), the oldest first. A reader that is very late gets only the
    /// newest. None come while the song rests. Screen's thread.
    std::vector<CompressedPiece> takeNew();

    /// Sound thread, like all that follows. Also forgets a piece that has begun if somebody has called watch().
    bool isWatched(std::size_t place);
    void add(const CompressedPiece& frame);
    void addSilence(std::size_t frames);

private:
    static constexpr std::size_t piecesKept = 512;
    static constexpr std::size_t mostToTake = piecesKept / 2; ///< The others may be written over at this moment.
    static constexpr unsigned places = 16;

    std::vector<std::array<std::atomic<float>, 3>> pieces;
    std::atomic<std::uint64_t> written{0};
    std::atomic<unsigned> wanted{0}; ///< The place, counted from 1, or 0. Each watch() adds `places` to it.
    std::uint64_t taken = 0;         ///< Screen's thread only.

    // Sound thread only.
    int framesInPiece = 240;
    unsigned seen = 0; ///< Of `wanted`.
    CompressedPiece begun;
    int framesBegun = 0;
};

} // namespace iconsequence
