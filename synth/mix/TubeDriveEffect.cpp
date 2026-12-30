#include "synth/mix/TubeDriveEffect.h"

#include "synth/mix/Headroom.h"

#include <cmath>

namespace iconsequence {

TubeDriveEffect::TubeDriveEffect(double sampleRateToUse) : TubeDriveEffect(sampleRateToUse, fullLevel) {}

TubeDriveEffect::TubeDriveEffect(double sampleRateToUse, float levelOfZero) : way(sampleRateToUse, levelOfZero)
{
    drive.jumpTo(settings.drive.now);
    tone.jumpTo(settings.tone.now);
    volume.jumpTo(settings.volume.now);
    followBass(settings.cleanBass);
    bringIn(settings.mode);
    arrive();
}

void TubeDriveEffect::followBass(HeardValue wanted)
{
    const bool isOn = wanted.now > 0;
    if (isOn) {
        const float octaves = std::log2(withinRange<TubeDriveBass>(wanted).now);
        if (cleanBass.isStill() && cleanBass.now() == 0)
            splitOctaves.jumpTo(octaves);
        else
            splitOctaves.follow({octaves, wanted.slides}, way.framesOfMove());
    }
    cleanBass.moveTo(isOn ? 1.0f : 0.0f, way.framesOfMove());
}

void TubeDriveEffect::follow(const HeardTubeDrive& wanted, const Amounts& amounts)
{
    if (wanted != settings) {
        settings = wanted;
        const int frames = way.framesOfMove();
        drive.follow(withinRange<TubeDriveAmount>(wanted.drive), frames);
        tone.follow(withinRange<TubeDriveTone>(wanted.tone), frames);
        volume.follow(withinRange<TubeDriveVolume>(wanted.volume, 2), frames);
        followBass(wanted.cleanBass);
    }
    if (!isAnyUsed()) // Nobody can hear a jump.
        arrive();
    way.follow(amounts);
}

void TubeDriveEffect::leave()
{
    way.leave();
}

void TubeDriveEffect::arrive()
{
    for (SmoothGain* value : {&drive, &tone, &volume, &cleanBass, &splitOctaves, &shareOfSecond})
        value->arrive();
    if (slots[current].mode != settings.mode)
        bringIn(settings.mode);
    settled = knobsNow();
    way.arrive();
}

bool TubeDriveEffect::isStill() const
{
    return drive.isStill() && tone.isStill() && volume.isStill() && cleanBass.isStill() && splitOctaves.isStill()
        && shareOfSecond.isStill() && slots[current].mode == settings.mode;
}

void TubeDriveEffect::bringIn(TubeDrive::Mode mode)
{
    slots[current] = {.mode = mode, .number = slots[current].number + 1};
}

TubePair TubeDriveEffect::knobsNow() const
{
    TubePair pair{.shareOfSecond = shareOfSecond.now(),
        .cleanBass = cleanBass.now(),
        .gain = TubeRates::gainOf(volume.now())};
    if (pair.cleanBass != 0)
        pair.split = BassSplit::Point::at(splitOctaves.now(), way.rates().sampleRate);
    for (const std::size_t place : {0u, 1u}) {
        const ModeSlot& slot = slots[place];
        pair.modes[place] = slot.mode;
        pair.numbers[place] = slot.number;
        if (pair.shareOfSecond == (place == 0 ? 1.0f : 0.0f))
            continue;
        pair.knobs[place] = way.rates().knobsFor(slot.mode, drive.now(), tone.now(), volume.now());
    }
    return pair;
}

void TubeDriveEffect::letThrough(const TrackBlocks& tracks)
{
    way.letThrough(tracks, [this] {
        if (!isStill()) {
            for (SmoothGain* value : {&drive, &tone, &volume, &cleanBass, &splitOctaves})
                value->next();
            if (shareOfSecond.isStill() && slots[current].mode != settings.mode) {
                current = 1 - current;
                bringIn(settings.mode);
                shareOfSecond.moveTo(static_cast<float>(current), way.framesOfMove());
            }
            shareOfSecond.next();
            settled = knobsNow();
        }
        return settled;
    });
}

void TubeDriveEffect::turnDown(const std::array<float, trackCount>& gains)
{
    way.turnDown(gains);
}

bool TubeDriveEffect::isAnyUsed() const
{
    return way.isAnyUsed();
}

bool TubeDriveEffect::isSilent() const
{
    return way.isSilent();
}

} // namespace iconsequence
