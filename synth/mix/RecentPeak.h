#pragma once

#include <array>
#include <cstddef>

namespace iconsequence {

/// The loudest sample of the last milliseconds. A low tone then has one loudness, and not a new one in each of its
/// swings.
///
/// It counts samples and never blocks. After silence it is like a new one, so the same sound gives the same values
/// again.
class RecentPeak {
public:
    /// Remembers this many milliseconds, up to 20.
    explicit RecentPeak(double sampleRate, std::size_t milliseconds = 12);

    /// Takes the next sample without its sign, and says how loud it is now.
    float next(float level);

    /// All that it remembers is this much quieter from now on.
    void turnDown(float gain);

    bool isNothing() const { return loudest == 0; }

private:
    void beginPiece();

    int framesInPiece;
    std::size_t pieceCount;
    int framesLeft = 0;             ///< In the piece that comes in now.
    std::array<float, 20> pieces{}; ///< The loudest sample of each piece before that one. Each takes 1 ms.
    std::size_t oldest = 0;
    float ofPieces = 0;
    float ofThisPiece = 0;
    float loudest = 0;
};

} // namespace iconsequence
