#include "synth/mix/DistortionEffect.h"

#include "synth/mix/Headroom.h"

#include <cmath>

namespace iconsequence {

namespace {

HeardValue octavesOf(HeardValue sweetSpot)
{
    constexpr auto usual = static_cast<float>(Distortion{}.sweetSpot.value());
    const HeardValue hertz = withinRange<DistortionSweetSpot>(sweetSpot);
    return {std::log2(hertz.now / usual), hertz.slides};
}

} // namespace

DistortionEffect::DistortionEffect(double sampleRateToUse) : DistortionEffect(sampleRateToUse, fullLevel) {}

DistortionEffect::DistortionEffect(double sampleRateToUse, float levelOfZero, bool fadesIn)
    : sampleRate(sampleRateToUse)
    , initialZeroDecibels(levelOfZero)
    , way(sampleRateToUse, levelOfZero)
{
    gain.jumpTo(settings.gain.now);
    bass.jumpTo(settings.bass.now);
    treble.jumpTo(settings.treble.now);
    scoop.jumpTo(settings.scoop.now);
    sweetSpot.jumpTo(octavesOf(settings.sweetSpot).now);
    volume.jumpTo(settings.volume.now);
    settled = knobsNow();
    if (fadesIn)
        way.leave();
}

void DistortionEffect::follow(const HeardDistortion& wanted, const Amounts& amounts)
{
    if (wanted != settings) {
        settings = wanted;
        const int frames = way.framesOfMove();
        gain.follow(withinRange<DistortionGain>(wanted.gain), frames);
        bass.follow(withinRange<DistortionBass>(wanted.bass), frames);
        treble.follow(withinRange<DistortionTreble>(wanted.treble), frames);
        scoop.follow(withinRange<DistortionScoop>(wanted.scoop), frames);
        sweetSpot.follow(octavesOf(wanted.sweetSpot), frames);
        volume.follow(withinRange<DistortionVolume>(wanted.volume, 2), frames);
    }
    if (!isAnyUsed())
        arrive();
    way.follow(amounts);
}

void DistortionEffect::leave()
{
    way.leave();
}

void DistortionEffect::arrive()
{
    for (SmoothGain* value : {&gain, &bass, &treble, &scoop, &sweetSpot, &volume})
        value->arrive();
    settled = knobsNow();
    way.arrive();
}

bool DistortionEffect::isStill() const
{
    return gain.isStill() && bass.isStill() && treble.isStill() && scoop.isStill() && sweetSpot.isStill()
        && volume.isStill();
}

DistortionKnobs DistortionEffect::knobsNow() const
{
    return way.rates().knobsFor(gain.now(), bass.now(), treble.now(), scoop.now(), sweetSpot.now(), volume.now());
}

void DistortionEffect::letThrough(const TrackBlocks& tracks)
{
    const auto knobsOfNextFrame = [this] {
        if (!isStill()) {
            for (SmoothGain* value : {&gain, &bass, &treble, &scoop, &sweetSpot, &volume})
                value->next();
            settled = knobsNow();
        }
        return settled;
    };
    way.letThrough(tracks, knobsOfNextFrame);
}

void DistortionEffect::turnDown(const std::array<float, trackCount>& gains)
{
    way.turnDown(gains);
}

void DistortionEffect::reset()
{
    *this = DistortionEffect(sampleRate, initialZeroDecibels);
}

bool DistortionEffect::isAnyUsed() const
{
    return way.isAnyUsed();
}

bool DistortionEffect::isSilent() const
{
    return way.isSilent();
}

} // namespace iconsequence
