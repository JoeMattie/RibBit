#include "synth/mix/AmpEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
/// In decibels in a second. The tubes hold a large slow swing of a low note with much Gain. If the makeup rose faster
/// than that swing dies away, there would be a thump. Slower, and the start of the next note would be lost.
constexpr double makeupRise = 1400;

/// In octaves above where it is at the start. There it is exactly 0.
HeardValue octavesOf(HeardValue sweetSpot)
{
    constexpr auto usual = static_cast<float>(Amp{}.sweetSpot.value());
    const HeardValue hertz = withinRange<AmpSweetSpot>(sweetSpot);
    return {std::log2(hertz.now / usual), hertz.slides};
}
} // namespace

AmpEffect::AmpEffect(double sampleRateToUse) : AmpEffect(sampleRateToUse, fullLevel) {}

AmpEffect::AmpEffect(double sampleRateToUse, float levelOfZero)
    : way(sampleRateToUse, levelOfZero)
    , mostRise(static_cast<float>(makeupRise / sampleRateToUse))
{
    gain.jumpTo(settings.gain.now);
    bass.jumpTo(settings.bass.now);
    mid.jumpTo(settings.mid.now);
    treble.jumpTo(settings.treble.now);
    volume.jumpTo(settings.volume.now);
    sweetSpot.jumpTo(octavesOf(settings.sweetSpot).now);
    makeup = makeupFor(gain.now());
    settled = knobsNow();
}

void AmpEffect::follow(const HeardAmp& wanted, const Amounts& amounts)
{
    if (wanted != settings) {
        settings = wanted;
        const int frames = way.framesOfMove();
        gain.follow(withinRange<AmpGain>(wanted.gain), frames);
        bass.follow(withinRange<AmpBass>(wanted.bass), frames);
        mid.follow(withinRange<AmpMid>(wanted.mid), frames);
        treble.follow(withinRange<AmpTreble>(wanted.treble), frames);
        volume.follow(withinRange<AmpVolume>(wanted.volume, 2), frames);
        sweetSpot.follow(octavesOf(wanted.sweetSpot), frames);
    }
    if (!isAnyUsed()) // Nobody can hear a jump.
        arrive();
    way.follow(amounts);
}

void AmpEffect::leave()
{
    way.leave();
}

void AmpEffect::arrive()
{
    for (SmoothGain* value : {&gain, &bass, &mid, &treble, &volume, &sweetSpot})
        value->arrive();
    makeup = makeupFor(gain.now());
    settled = knobsNow();
    way.arrive();
}

bool AmpEffect::isStill() const
{
    return gain.isStill() && bass.isStill() && mid.isStill() && treble.isStill() && volume.isStill()
        && sweetSpot.isStill() && makeup >= makeupFor(gain.now());
}

AmpKnobs AmpEffect::knobsNow() const
{
    return AmpKnobs({.gain = gain.now(),
                        .bass = bass.now(),
                        .mid = mid.now(),
                        .treble = treble.now(),
                        .volume = volume.now(),
                        .makeup = makeup,
                        .sweetSpot = sweetSpot.now()},
        way.rates());
}

void AmpEffect::letThrough(const TrackBlocks& tracks, float* loudest)
{
    const auto knobsOfNextFrame = [this] {
        if (!isStill()) {
            for (SmoothGain* value : {&gain, &bass, &mid, &treble, &volume, &sweetSpot})
                value->next();
            makeup = std::min(makeupFor(gain.now()), makeup + mostRise);
            settled = knobsNow();
        }
        return settled;
    };
    way.letThrough(tracks, knobsOfNextFrame, loudest);
}

void AmpEffect::turnDown(const std::array<float, trackCount>& gains)
{
    way.turnDown(gains);
}

bool AmpEffect::isAnyUsed() const
{
    return way.isAnyUsed();
}

bool AmpEffect::isSilent() const
{
    return way.isSilent();
}

} // namespace iconsequence
