#include "synth/engine/SoundRecording.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

double between(double from, double to, double share)
{
    return from + (to - from) * std::clamp(share, 0.0, 1.0);
}

double shareOf(double value, double from, double to)
{
    return from == to ? 0 : (value - from) / (to - from);
}

/// On a smooth curve through the two samples in the middle.
float smoothBetween(float before, float one, float other, float after, float share)
{
    const float slope = (other - before) / 2;
    const float nextSlope = (after - one) / 2;
    const float square = share * share;
    const float cube = square * share;
    return (2 * cube - 3 * square + 1) * one + (cube - 2 * square + share) * slope + (3 * square - 2 * cube) * other
        + (cube - square) * nextSlope;
}

} // namespace

double SoundRecording::Piece::frameAt(double place) const
{
    return between(static_cast<double>(start), static_cast<double>(end), shareOf(place, from, to));
}

double SoundRecording::Piece::placeAt(double frame) const
{
    return between(from, to, shareOf(frame, static_cast<double>(start), static_cast<double>(end)));
}

SoundRecording::SoundRecording(std::size_t mostFrames, std::size_t mostPieces)
    : samples(std::max<std::size_t>(mostFrames, 1)), pieces(std::max<std::size_t>(mostPieces, 1))
{
}

void SoundRecording::clear(int framesOfFade) noexcept
{
    framesToFade = framesOfFade;
    framesMade = piecesMade = oldestPiece = 0;
}

void SoundRecording::beginPiece(const Step& step, double place, bool goesOn, bool follows) noexcept
{
    Piece next{step, place, place, framesMade, framesMade, framesMade, piecesMade};
    if (goesOn && piecesMade > 0) {
        next.startOfRun = at(newestPiece()).startOfRun;
        if (follows)
            next.startOfChain = at(newestPiece()).startOfChain;
    }
    pieces[static_cast<std::size_t>(piecesMade++) % pieces.size()] = next;
}

void SoundRecording::add(StereoBlock sound, double place) noexcept
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
        samples[static_cast<std::size_t>(framesMade++) % samples.size()] = {sound.left[frame], sound.right[frame]};
    Piece& piece = pieces[static_cast<std::size_t>(newestPiece()) % pieces.size()];
    piece.end = framesMade;
    piece.to = place;
    while (oldestPiece < newestPiece() && !has(oldestPiece))
        ++oldestPiece;
}

std::int64_t SoundRecording::startOfChain(std::int64_t piece) const
{
    return std::max(at(piece).startOfChain, oldestPiece);
}

bool SoundRecording::has(std::int64_t piece) const
{
    const std::int64_t oldest = framesMade - static_cast<std::int64_t>(samples.size());
    return piece >= 0 && piece < piecesMade && piece >= piecesMade - static_cast<std::int64_t>(pieces.size())
        && (oldest <= 0 || at(piece).start >= oldest + framesToFade);
}

bool SoundRecording::covers(std::int64_t number, const Step& step, double place) const
{
    const Piece& piece = at(number);
    if (piece.step != step || piece.end == piece.start)
        return false;
    const double rounding = framesOfRounding * (piece.to - piece.from) / static_cast<double>(piece.end - piece.start);
    return place >= piece.from - rounding && place <= piece.to + rounding;
}

std::optional<std::int64_t> SoundRecording::newestThatCovers(const Step& step, double place) const
{
    for (std::int64_t piece = newestPiece(); has(piece); --piece)
        if (covers(piece, step, place))
            return piece;
    return std::nullopt;
}

std::int64_t SoundRecording::firstFrameWith(const Piece& piece) const
{
    return std::max(piece.startOfRun, framesMade - static_cast<std::int64_t>(samples.size()));
}

SoundRecording::Sample SoundRecording::read(double frame, std::int64_t firstFrame) const
{
    const double whole = std::floor(frame);
    const auto number = static_cast<std::int64_t>(whole);
    const auto share = static_cast<float>(frame - whole);
    const Sample one = sampleAt(number, firstFrame);
    if (share <= 0)
        return one;
    const Sample before = sampleAt(number - 1, firstFrame);
    const Sample other = sampleAt(number + 1, firstFrame);
    const Sample after = sampleAt(number + 2, firstFrame);
    return {smoothBetween(before.left, one.left, other.left, after.left, share),
        smoothBetween(before.right, one.right, other.right, after.right, share)};
}

SoundRecording::Sample SoundRecording::sampleAt(std::int64_t frame, std::int64_t firstFrame) const
{
    const std::int64_t oldest = framesMade - static_cast<std::int64_t>(samples.size());
    if (frame < std::max(firstFrame, oldest) || frame >= framesMade)
        return {};
    return samples[static_cast<std::size_t>(frame) % samples.size()];
}

} // namespace iconsequence
