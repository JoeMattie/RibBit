#pragma once

#include "synth/instruments/Four.h"
#include "synth/instruments/WaveTable.h"
#include "synth/voices/Ramp.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The samples of one tick, four at a time. What comes behind the last sample means nothing.
using FoursOfTick = std::array<Four, longestTick / 4>;

/// How many of these four are samples of the tick.
constexpr std::size_t samplesInFour(std::size_t four, std::size_t frames)
{
    return frames - 4 * four < 4 ? frames - 4 * four : 4;
}

/// The next values of a ramp or of something else that adds up, from one to four of them.
template <typename Next>
WavePlaces fourOf(std::size_t count, Next next)
{
    const double first = next();
    const double second = count > 1 ? next() : first;
    const double third = count > 2 ? next() : second;
    const double fourth = count > 3 ? next() : third;
    return {first, second, third, fourth};
}

inline Four nextFour(std::size_t count, Ramp& ramp)
{
    return fourOf(count, [&] { return ramp.next(); }).asFloats();
}

/// Plays a wave table at a pitch and a loudness that may move all the time. A pitch is given in cycles of
/// the note per sample. While it is silent it keeps its place in the wave.
class Oscillator {
public:
    void start(const WaveSource& newSource, double pitch, double loudness, double startCycle);

    /// Arrives at this pitch and loudness after a tick of this many samples. Another source comes in at
    /// once, in the place where it would be if the note had started with it.
    void beginTick(const WaveSource& newSource, double pitch, double loudness, int frames);

    /// The same, but the new source fades in over the old one, which next() mixes.
    void beginTick(
        const WaveSource& newSource, const WaveSource& sourceBefore, double pitch, double loudness, int frames);

    /// Adds its next samples. While a source fades in over the old one, it also needs the share of the old one for each
    /// sample.
    void addTo(FoursOfTick& out, std::size_t frames, const FoursOfTick* sharesOfOldSource = nullptr);

    /// One sample alone, which takes longer.
    float next(float shareOfOldSource = 0);

private:
    /// A source with the layers of its table that sound now. Looking them up for each sample would take too long.
    struct Reader {
        WaveSource source;
        const WaveLayer* layer = nullptr;
        double speedOfLayer = 0; ///< It was looked up for this one, in loops per sample.

        // When the pitch needs another layer, the one before fades out during the tick.
        const WaveLayer* layerBefore = nullptr;
        Ramp shareOfBefore;

        void jumpTo(const WaveSource& newSource, double pitch);
        void chooseLayer(double highestPitch, int frames);
        Four next(const WavePlaces& places, std::size_t count);
    };

    void jumpTo(const WaveSource& newSource, double pitch, double loudness);
    void moveTo(const WaveSource& newSource, double pitch, double loudness, int frames);
    Four mixedAt(const WavePlaces& places, std::size_t count, const Four* sharesOfOldSource);

    Reader playing;
    Reader leaving; ///< The source that fades out under it. Empty without one, because its table may be gone.
    double cycle = 0; ///< The place in time, counted in cycles of the note. Starts again after a few.
    Ramp speed;
    Ramp level;
    bool isSilent = true;
};

} // namespace iconsequence
