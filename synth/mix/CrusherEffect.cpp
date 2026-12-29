#include "synth/mix/CrusherEffect.h"

#include "synth/mix/Headroom.h"

#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

/// A slide goes through the whole values, one after the other.
template <typename Setting>
Setting nearest(HeardValue value)
{
    return Setting::clamped(static_cast<int>(std::lround(withinRange<Setting>(value).now)));
}

} // namespace

CrusherEffect::CrusherEffect(double sampleRateToUse) : way(sampleRateToUse, fullLevel)
{
    set(asHeard(Crusher{}));
    arrive();
}

void CrusherEffect::set(const HeardCrusher& wanted)
{
    settings = wanted;
    bits = nearest<CrusherBits>(wanted.bits).value();
    const auto rate = nearest<CrusherRate>(wanted.rate);
    hertz = hertzOf(rate);
    const bool wasPlain = std::exchange(isPlain, bits == CrusherBits::highest && rate.value() == CrusherRate::highest);
    // Tone takes the edge off what the Crusher makes. Without that, it leaves the sound alone.
    HeardValue openness = isPlain ? HeardValue{CrusherTone::highest} : withinRange<CrusherTone>(wanted.tone);
    openness.slides = openness.slides && !wasPlain;
    tone.follow(openness, way.framesOfMove());
    volume.follow(withinRange<CrusherVolume>(wanted.volume, 2), way.framesOfMove());
    settled = knobsNow();
}

void CrusherEffect::follow(const HeardCrusher& wanted, const Amounts& amounts)
{
    if (wanted != settings)
        set(wanted);
    if (!way.isAnyUsed()) // Nobody can hear a jump.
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
    tone.arrive();
    volume.arrive();
    settled = knobsNow();
    way.arrive();
}

CrusherKnobs CrusherEffect::knobsNow() const
{
    CrusherKnobs knobs = way.rates().knobsFor(bits, hertz, tone.now(), volume.now());
    if (isPlain)
        knobs.framesPerHold = 1; // At a high sample rate, there are more samples than the highest Rate takes.
    return knobs;
}

void CrusherEffect::letThrough(const TrackBlocks& tracks)
{
    way.letThrough(tracks, [this] {
        if (!tone.isStill() || !volume.isStill()) {
            tone.next();
            volume.next();
            settled = knobsNow();
        }
        return settled;
    });
}

void CrusherEffect::turnDown(float gain)
{
    way.turnDown(gain);
}

bool CrusherEffect::isSilent() const
{
    return way.isSilent();
}

} // namespace iconsequence
