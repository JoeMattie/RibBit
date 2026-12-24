#include "synth/voices/Glide.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

double hertzOf(Pitch pitch)
{
    constexpr int concertA = 69;
    constexpr double semitonesPerOctave = 12;
    return 440 * std::exp2((pitch.value() - concertA) / semitonesPerOctave);
}

double loudnessOf(Velocity velocity)
{
    return static_cast<double>(velocity.value()) / Velocity::highest;
}

} // namespace

void Glide::jumpTo(const Note& note)
{
    hertzFrom = hertzTo = hertzOf(note.pitch);
    loudnessFrom = loudnessTo = loudnessOf(note.velocity);
    progress = 1;
}

void Glide::slideTo(const Note& note)
{
    hertzFrom = hertz();
    loudnessFrom = loudness();
    hertzTo = hertzOf(note.pitch);
    loudnessTo = loudnessOf(note.velocity);
    progress = 0;
}

void Glide::advance(double share)
{
    progress = std::min(1.0, progress + share);
}

double Glide::hertz() const
{
    return std::lerp(hertzFrom, hertzTo, progress);
}

double Glide::loudness() const
{
    return std::lerp(loudnessFrom, loudnessTo, progress);
}

} // namespace iconsequence
