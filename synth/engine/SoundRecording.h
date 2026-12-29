#pragma once

#include "synth/mix/StereoBlock.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

/// Sound, and in which step of the song each moment of it is. When there is no more room, the newest takes the place of
/// the oldest. Safe on the sound thread, apart from the constructor.
class SoundRecording {
public:
    struct Sample {
        float left = 0;
        float right = 0;
    };

    struct Step {
        std::uint32_t column = 0; ///< Identity::tag() of it.
        int number = 0;
        std::uint64_t sound = 0; ///< Counts how often the sound of the song has changed.

        friend bool operator==(const Step&, const Step&) = default;
    };

    /// The sound of one step, or of a part of it that was played at one speed. Places go from 0 at the left edge of the
    /// step to 1 at the right one. Frames count from the first that was ever recorded.
    struct Piece {
        Step step;
        double from = 0;
        double to = 0;
        std::int64_t start = 0;
        std::int64_t end = 0;
        std::int64_t startOfRun = 0; ///< Since when it was recorded without a gap.
        std::int64_t startOfChain = 0; ///< The first of the pieces that follow each other in the song up to this one.

        double frameAt(double place) const;
        double placeAt(double frame) const;
    };

    SoundRecording(std::size_t mostFrames, std::size_t mostPieces);
    void clear(int framesOfFade) noexcept;

    /// What comes next is this step from this place on. It `goesOn` when nothing is missing before it, and `follows`
    /// when it is also what comes next in the song.
    void beginPiece(const Step& step, double place, bool goesOn, bool follows) noexcept;
    /// The piece has got to this place with it.
    void add(StereoBlock sound, double place) noexcept;

    /// Whether its sound is still there from beginning to end, and enough before it to fade out. They count from 0.
    bool has(std::int64_t piece) const;
    /// Only for one that is still there.
    const Piece& at(std::int64_t piece) const { return pieces[static_cast<std::size_t>(piece) % pieces.size()]; }
    /// The first one that is still there and leads up to this one, as the song has them.
    std::int64_t startOfChain(std::int64_t piece) const;
    std::int64_t newestPiece() const { return piecesMade - 1; }
    std::int64_t newestFrame() const { return framesMade - 1; }

    /// Whether the piece has this place of the step, or is only so far from it as rounding to whole frames can do.
    bool covers(std::int64_t piece, const Step& step, double place) const;
    std::optional<std::int64_t> newestThatCovers(const Step& step, double place) const;

    /// The first frame that can still be read together with this piece.
    std::int64_t firstFrameWith(const Piece& piece) const;
    /// Silence before that, and after the newest one.
    Sample read(double frame, std::int64_t firstFrame) const;

    /// Every step begins on a whole frame, whichever way it is played. So the two can be this far apart.
    static constexpr double framesOfRounding = 3;

private:
    Sample sampleAt(std::int64_t frame, std::int64_t firstFrame) const;

    std::vector<Sample> samples; ///< Used in a circle.
    std::vector<Piece> pieces;   ///< The same.
    int framesToFade = 0;
    std::int64_t framesMade = 0;
    std::int64_t piecesMade = 0;
    std::int64_t oldestPiece = 0; ///< Of those that are still there.
};

} // namespace iconsequence
