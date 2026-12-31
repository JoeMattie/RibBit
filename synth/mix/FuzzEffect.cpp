#include "synth/mix/FuzzEffect.h"

#include "synth/mix/Headroom.h"

namespace iconsequence {

FuzzEffect::FuzzEffect(double sampleRateToUse) : FuzzEffect(sampleRateToUse, fullLevel) {}

FuzzEffect::FuzzEffect(double sampleRateToUse, float levelOfZero) : way(sampleRateToUse, levelOfZero)
{
    drive.jumpTo(settings.drive.now);
    fuzz.jumpTo(settings.fuzz.now);
    tone.jumpTo(settings.tone.now);
    volume.jumpTo(settings.volume.now);
    octave.jumpTo(settings.octave.now);
    starve.jumpTo(settings.starve.now);
    settled = knobsNow();
}

void FuzzEffect::follow(const HeardFuzz& wanted, const Amounts& amounts)
{
    if (wanted != settings) {
        settings = wanted;
        const int frames = way.framesOfMove();
        drive.follow(withinRange<FuzzDrive>(wanted.drive), frames);
        fuzz.follow(withinRange<FuzzAmount>(wanted.fuzz), frames);
        tone.follow(withinRange<FuzzTone>(wanted.tone), frames);
        volume.follow(withinRange<FuzzVolume>(wanted.volume, 2), frames);
        octave.follow(withinRange<FuzzOctave>(wanted.octave), frames);
        starve.follow(withinRange<FuzzStarve>(wanted.starve), frames);
    }
    if (!isAnyUsed()) // Nobody can hear a jump.
        arrive();
    way.follow(amounts);
}

void FuzzEffect::leave()
{
    way.leave();
}

void FuzzEffect::arrive()
{
    for (SmoothGain* value : {&drive, &fuzz, &tone, &volume, &octave, &starve})
        value->arrive();
    settled = knobsNow();
    way.arrive();
}

bool FuzzEffect::isStill() const
{
    return drive.isStill() && fuzz.isStill() && tone.isStill() && volume.isStill() && octave.isStill()
        && starve.isStill();
}

FuzzKnobs FuzzEffect::knobsNow() const
{
    return way.rates().knobsFor(drive.now(), fuzz.now(), tone.now(), volume.now(), octave.now(), starve.now());
}

void FuzzEffect::letThrough(const TrackBlocks& tracks, SoundToScreen screen)
{
    way.letThrough(tracks, [this] {
        if (!isStill()) {
            for (SmoothGain* value : {&drive, &fuzz, &tone, &volume, &octave, &starve})
                value->next();
            settled = knobsNow();
        }
        return settled;
    }, nullptr, screen);
}

void FuzzEffect::turnDown(const std::array<float, trackCount>& gains)
{
    way.turnDown(gains);
}

bool FuzzEffect::isAnyUsed() const
{
    return way.isAnyUsed();
}

bool FuzzEffect::isSilent() const
{
    return way.isSilent();
}

} // namespace iconsequence
