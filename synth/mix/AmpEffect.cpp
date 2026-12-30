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
    bringIn(wantedVoicing());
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
    shareOfSecond.arrive();
    if (amplifiers[current].voicing != wantedVoicing())
        bringIn(wantedVoicing());
    amplifiers[current].makeup = makeupFor(settings.model, gain.now());
    settled = knobsNow();
    way.arrive();
}

bool AmpEffect::isStill() const
{
    return gain.isStill() && bass.isStill() && mid.isStill() && treble.isStill() && volume.isStill()
        && sweetSpot.isStill() && shareOfSecond.isStill() && amplifiers[current].voicing == wantedVoicing()
        && amplifiers[current].makeup >= makeupFor(settings.model, gain.now());
}

/// It takes the current place, without any sound in it yet.
void AmpEffect::bringIn(AmpVoicing voicing)
{
    amplifiers[current] = {
        .voicing = voicing, .number = amplifiers[current].number + 1, .makeup = makeupFor(voicing.model, gain.now())};
}

AmpPair AmpEffect::knobsNow() const
{
    AmpPair pair{.shareOfSecond = shareOfSecond.now()};
    for (const std::size_t place : {0u, 1u}) {
        const Amplifier& amplifier = amplifiers[place];
        pair.voicings[place] = amplifier.voicing;
        pair.numbers[place] = amplifier.number;
        if (pair.shareOfSecond == (place == 0 ? 1.0f : 0.0f))
            continue; // Nobody hears it.
        pair.knobs[place] = AmpKnobs({.gain = gain.now(),
                                         .bass = bass.now(),
                                         .mid = mid.now(),
                                         .treble = treble.now(),
                                         .volume = volume.now(),
                                         .makeup = amplifier.makeup,
                                         .sweetSpot = sweetSpot.now()},
            designOf(amplifier.voicing.model), way.rates(),
            voicingMakeupDb(amplifier.voicing.box, amplifier.voicing.mic));
    }
    return pair;
}

void AmpEffect::letThrough(const TrackBlocks& tracks, float* loudest)
{
    const auto knobsOfNextFrame = [this] {
        if (!isStill()) {
            for (SmoothGain* value : {&gain, &bass, &mid, &treble, &volume, &sweetSpot})
                value->next();
            // A voicing that is chosen while two of them sound waits until the fade is over.
            if (shareOfSecond.isStill() && amplifiers[current].voicing != wantedVoicing()) {
                current = 1 - current;
                bringIn(wantedVoicing());
                shareOfSecond.moveTo(static_cast<float>(current), way.framesOfMove());
            }
            shareOfSecond.next();
            for (Amplifier& each : amplifiers)
                each.makeup = std::min(makeupFor(each.voicing.model, gain.now()), each.makeup + mostRise);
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
