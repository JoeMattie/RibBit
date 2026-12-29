#include "synth/mix/TubeDriveEffect.h"

#include "synth/mix/Headroom.h"

namespace iconsequence {

TubeDriveEffect::TubeDriveEffect(double sampleRateToUse) : TubeDriveEffect(sampleRateToUse, fullLevel) {}

TubeDriveEffect::TubeDriveEffect(double sampleRateToUse, float levelOfZero) : way(sampleRateToUse, levelOfZero)
{
    drive.jumpTo(settings.drive.now);
    tone.jumpTo(settings.tone.now);
    volume.jumpTo(settings.volume.now);
    settled = way.rates().knobsFor(drive.now(), tone.now(), volume.now());
}

void TubeDriveEffect::follow(const HeardTubeDrive& wanted, const Amounts& amounts)
{
    if (wanted != settings) {
        settings = wanted;
        const int frames = way.framesOfMove();
        drive.follow(withinRange<TubeDriveAmount>(wanted.drive), frames);
        tone.follow(withinRange<TubeDriveTone>(wanted.tone), frames);
        volume.follow(withinRange<TubeDriveVolume>(wanted.volume, 2), frames);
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
    for (SmoothGain* value : {&drive, &tone, &volume})
        value->arrive();
    settled = way.rates().knobsFor(drive.now(), tone.now(), volume.now());
    way.arrive();
}

void TubeDriveEffect::letThrough(const TrackBlocks& tracks)
{
    way.letThrough(tracks, [this] {
        if (!drive.isStill() || !tone.isStill() || !volume.isStill())
            settled = way.rates().knobsFor(drive.next(), tone.next(), volume.next());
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
