#include "synth/mix/RecentPeak.h"

#include <algorithm>

namespace iconsequence {

RecentPeak::RecentPeak(double sampleRate, std::size_t milliseconds)
    : framesInPiece(std::max(1, static_cast<int>(sampleRate / 1000)))
    , pieceCount(milliseconds)
{
}

float RecentPeak::next(float level)
{
    if (framesLeft == 0)
        beginPiece();
    --framesLeft;
    ofThisPiece = std::max(ofThisPiece, level);
    loudest = std::max(ofPieces, ofThisPiece);
    if (loudest == 0) { // The next sound begins a piece, however long it was silent.
        framesLeft = 0;
        oldest = 0;
    }
    return loudest;
}

void RecentPeak::beginPiece()
{
    pieces[oldest] = ofThisPiece;
    oldest = (oldest + 1) % pieceCount;
    ofPieces = *std::ranges::max_element(pieces);
    ofThisPiece = 0;
    framesLeft = framesInPiece;
}

void RecentPeak::turnDown(float gain)
{
    for (float& piece : pieces)
        piece *= gain;
    ofPieces *= gain;
    ofThisPiece *= gain;
    loudest *= gain;
}

} // namespace iconsequence
