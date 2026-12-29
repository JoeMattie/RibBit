#include "synth/mix/CrusherEffect.h"

#include "synth/mix/Headroom.h"

#include <cmath>
#include <utility>

namespace iconsequence {

CrusherEffect::CrusherEffect(double sampleRateToUse) : CrusherEffect(sampleRateToUse, fullLevel) {}

CrusherEffect::CrusherEffect(double sampleRateToUse, float levelOfZero) : way(sampleRateToUse, levelOfZero)
{
    set(asHeard(Crusher{}));
    arrive();
}

void CrusherEffect::set(const HeardCrusher& wanted)
{
    settings = wanted;
    // A slide goes through the values that a person can choose, one after the other.
    bits = static_cast<int>(std::lround(withinRange<CrusherBits>(wanted.bits).now));
    hertz = nearestCrusherHertz(withinRange<CrusherRate>(wanted.rate).now);
    jitter = hertz < CrusherRate::highest ? withinRange<CrusherJitter>(wanted.jitter).now : 0.0f;
    const bool wasPlain = std::exchange(isPlain, bits == CrusherBits::highest && hertz == CrusherRate::highest);
    // Tone takes the edge off what the Crusher makes. Without that, it leaves the sound alone.
    HeardValue openness = isPlain ? HeardValue{CrusherTone::highest} : withinRange<CrusherTone>(wanted.tone);
    openness.slides = openness.slides && !wasPlain;
    tone.follow(openness, way.framesOfMove());
    volume.follow(withinRange<CrusherVolume>(wanted.volume, 2), way.framesOfMove());
    followBass(wanted.cleanBass);
    settled = knobsNow();
}

void CrusherEffect::followBass(HeardValue wanted)
{
    const bool isOn = wanted.now >= CrusherBass::lowest && !isPlain;
    if (isOn) {
        const float octaves = std::log2(withinRange<CrusherBass>(wanted).now);
        if (cleanBass.isStill() && cleanBass.now() == 0)
            splitOctaves.jumpTo(octaves);
        else
            splitOctaves.moveTo(octaves, way.framesOfMove());
    }
    cleanBass.moveTo(isOn ? 1.0f : 0.0f, way.framesOfMove());
}

void CrusherEffect::follow(const HeardCrusher& wanted, const Amounts& amounts)
{
    if (wanted != settings)
        set(wanted);
    if (!isAnyUsed()) // Nobody can hear a jump.
        arrive();
    if (isPlain && volume.target() == 0)
        way.leave(); // So the samples stay exactly as they are.
    else
        way.follow(amounts);
}

void CrusherEffect::leave()
{
    way.leave();
}

void CrusherEffect::arrive()
{
    for (SmoothGain* value : {&tone, &volume, &cleanBass, &splitOctaves})
        value->arrive();
    settled = knobsNow();
    way.arrive();
}

CrusherKnobs CrusherEffect::knobsNow() const
{
    CrusherKnobs knobs = way.rates().knobsFor(bits, hertz, jitter, tone.now(), volume.now());
    if (isPlain)
        knobs.framesPerHold = 1; // At a high sample rate, there are more samples than the highest Rate takes.
    knobs.cleanBass = cleanBass.now();
    if (knobs.cleanBass != 0)
        knobs.split = BassSplit::Point::at(splitOctaves.now(), way.rates().sampleRate);
    return knobs;
}

void CrusherEffect::letThrough(const TrackBlocks& tracks)
{
    way.letThrough(tracks, [this] {
        if (!tone.isStill() || !volume.isStill() || !cleanBass.isStill() || !splitOctaves.isStill()) {
            for (SmoothGain* value : {&tone, &volume, &cleanBass, &splitOctaves})
                value->next();
            settled = knobsNow();
        }
        return settled;
    });
}

void CrusherEffect::turnDown(const std::array<float, trackCount>& gains)
{
    way.turnDown(gains);
}

bool CrusherEffect::isAnyUsed() const
{
    return way.isAnyUsed();
}

bool CrusherEffect::isSilent() const
{
    return way.isSilent();
}

} // namespace iconsequence
