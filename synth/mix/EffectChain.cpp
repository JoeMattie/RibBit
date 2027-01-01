#include "synth/mix/EffectChain.h"

#include "synth/mix/HigherRate.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <array>
#include <span>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

// Stutter uses this number to choose its steps. Keep the original four places of each group at 16 to 31.
std::size_t stutterSlot(Rack rack, std::size_t index)
{
    const auto row = rowOfGroup(rack);
    if (!row)
        return firstPlaceOf(rack) + index;
    constexpr std::size_t originalPlaces = 4;
    const auto bank = index / originalPlaces;
    return firstPlaceOf(Rack::group1) + (bank * rowCount + *row) * originalPlaces + index % originalPlaces;
}

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

} // namespace

EffectChain::EffectChain(double sampleRateToUse, int mostFrames, float zeroDecibelsToUse, Rack rackToUse)
    : sampleRate(sampleRateToUse)
    , zeroDecibels(zeroDecibelsToUse)
    , rack(rackToUse)
    , firstOnScreen(static_cast<std::size_t>(firstPlaceOf(rackToUse)))
    , fadeFrames(shortFadeFrames(sampleRateToUse))
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , played(static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
{
    for (int number = 0; number < placesIn(rack); ++number)
        places.emplace_back(sampleRate, zeroDecibels, fadeFrames);
}

void EffectChain::makeRoomFor(std::span<const Effect> effects)
{
    for (std::size_t number = 0; number < effects.size(); ++number) {
        if (std::holds_alternative<Delay>(effects[number])) {
            places[number].delay.make(sampleRate);
        } else if (std::holds_alternative<Reverb>(effects[number])) {
            places[number].reverb.make(sampleRate);
        } else if (std::holds_alternative<Stutter>(effects[number])) {
            places[number].passage.stutter.make(sampleRate, stutterSlot(rack, number), 1);
        } else if (std::holds_alternative<Vinyl>(effects[number])) {
            places[number].passage.makeVinyl(sampleRate, 1);
            places[number].passageOfSongBefore.makeVinyl(sampleRate, 1);
        } else if (std::holds_alternative<Distortion>(effects[number])) {
            places[number].passage.makeDistortion(sampleRate);
            places[number].passageOfSongBefore.makeDistortion(sampleRate);
        } else if (std::holds_alternative<RingMod>(effects[number])) {
            places[number].passage.makeRingMod(sampleRate);
            places[number].passageOfSongBefore.makeRingMod(sampleRate);
        } else if (std::holds_alternative<Chorus>(effects[number])) {
            places[number].passage.makeChorus(sampleRate, 1);
            places[number].passageOfSongBefore.makeChorus(sampleRate, 1);
        } else if (std::holds_alternative<TinySpeaker>(effects[number])) {
            places[number].passage.makeSpeaker(sampleRate);
            places[number].passageOfSongBefore.makeSpeaker(sampleRate);
        } else if (std::holds_alternative<Flanger>(effects[number])) {
            places[number].passage.makeFlanger(sampleRate, true);
            places[number].passageOfSongBefore.makeFlanger(sampleRate, true);
        }
    }
}

int EffectChain::delayFrames(HeardChain wanted) const
{
    int frames = 0;
    for (const HeardEffect& effect : wanted)
        if (std::holds_alternative<HeardMaximizer>(effect) || std::holds_alternative<HeardFlanger>(effect))
            frames += framesLateAfter(effect);
    return frames;
}

int EffectChain::mostDelayFrames(double sampleRate, Rack rack)
{
    return placesIn(rack)
        * std::max(MaximizerEffect::delayFrames(sampleRate), FlangerEffect::throughZeroDelayFrames(sampleRate));
}

/// How much later the sound comes out of this effect. A tube drive, a fuzz and a crusher do not count for
/// delayFrames(), because nobody can hear so little.
int EffectChain::framesLateAfter(const HeardEffect& effect) const
{
    if (std::holds_alternative<HeardMaximizer>(effect))
        return MaximizerEffect::delayFrames(sampleRate);
    if (!isSwitchedOn(effect) || stripMixOf(effect).now <= 0)
        return 0;
    if (const auto* flanger = std::get_if<HeardFlanger>(&effect))
        return flanger->throughZero ? FlangerEffect::throughZeroDelayFrames(sampleRate) : 0;
    if (std::holds_alternative<HeardCrusher>(effect))
        return static_cast<int>(Crushers::framesLate);
    return goesHigher(effect) ? HigherRate::framesLate : 0;
}

void EffectChain::letThrough(StereoBlock sound,
    HeardChain wanted,
    double stepFrames,
    const std::optional<PlaceInPattern>& songPlace,
    const EffectsOnScreen& onScreen,
    const Sidechains& sidechains)
{
    bool isQuiet = !soundRingsBefore; // Nothing rings yet up to here. What rings in one place goes into all after it.
    int framesLate = 0; // The same for how late the sound is.
    Sidechains busSidechains = sidechains;
    busSidechains.notes.velocity.fill(0);
    busSidechains.notes.pitch.fill(0);
    busSidechains.notes.pitchVelocity.fill(0);
    {
        const std::optional<int> group = rowOfGroup(rack);
        const std::size_t first = group ? static_cast<std::size_t>(*group * tracksInPattern) : 0;
        const std::size_t end = group ? first + tracksInPattern : trackCount;
        std::uint8_t loudest = 0;
        std::uint8_t bestPitch = 0;
        std::uint8_t bestPitchVel = 0;
        for (std::size_t track = first; track < end; ++track) {
            loudest = std::max(loudest, sidechains.notes.velocity[track]);
            const std::uint8_t pVel = sidechains.notes.pitchVelocity[track];
            if (pVel > 0 && sidechains.notes.pitch[track] > 0 && pVel >= bestPitchVel) {
                bestPitchVel = pVel;
                bestPitch = sidechains.notes.pitch[track];
            }
        }
        busSidechains.notes.velocity[0] = loudest;
        busSidechains.notes.pitch[0] = bestPitch;
        busSidechains.notes.pitchVelocity[0] = bestPitchVel;
    }
    const std::span<float> playedHere = std::span(played).first(sound.left.size());
    bool looksForPlayed = isAnyDucking(wanted);
    for (std::size_t number = 0; number < places.size(); ++number) {
        Place& place = places[number];
        isQuiet = isQuiet && place.endsGoingIn.isEmpty();
        place.endsGoingIn.addTo(sound);
        const HeardValue mix = shareOf(stripMixOf(wanted[number]));
        place.passage.follow(wanted[number], firstTrackAmount(mix), stepFrames);
        if (isFirstBlock) {
            place.passage.arrivePreparedEffects();
            place.passage.arriveRingMod();
            place.passage.arriveChorus();
            place.passage.arriveFlanger();
        }
        if (startsAfresh)
            isQuiet = place.passage.arriveInSilence(isQuiet) && !place.isRinging();
        const auto* maximizer = std::get_if<HeardMaximizer>(&wanted[number]);
        place.maximizer.follow(maximizer, isFirstBlock || (startsAfresh && isQuiet));

        const std::size_t onScreenNumber = firstOnScreen + number;
        const bool showsSquash =
            onScreen.compressors != nullptr && squashes(wanted[number]) && isSwitchedOn(wanted[number]);
        const bool showsDoors = onScreen.gates != nullptr && isGateOn(wanted[number]);
        if (onScreen.loudnessIn != nullptr) {
            const float loudest = showsLoudnessIn(wanted[number]) ? mix.now * sound.loudest() / zeroDecibels : 0;
            onScreen.loudnessIn->show(onScreenNumber, loudest, loudest);
        }
        // One that is switched off rings out, but its picture shows that it is off.
        const bool showsLoudness = onScreen.reverbs != nullptr && isSwitchedOn(wanted[number]);
        const bool showsEq =
            onScreen.eqs != nullptr && std::holds_alternative<HeardEq>(wanted[number]) && isSwitchedOn(wanted[number]);
        Squash squash;
        Opening opening;
        float loudest = 0;
        EqReaction eqReaction;
        letThroughPassage(place,
            onScreenNumber,
            sound,
            songPlace,
            onScreen,
            showsSquash ? &squash : nullptr,
            showsDoors ? &opening : nullptr,
            showsLoudness ? outputPeakOf(wanted[number], loudest) : PassagePeaks{},
            roundToShow(onScreen.rounds, onScreenNumber, wanted[number]),
            busSidechains.later(framesLate),
            showsEq ? &eqReaction : nullptr);
        framesLate += framesLateAfter(wanted[number]);
        if (onScreen.gates != nullptr)
            onScreen.gates->show(onScreenNumber, opening.most, opening.last);
        if (onScreen.cutoffs != nullptr) {
            const float cutoff = place.passage.filter.cutoffNow();
            onScreen.cutoffs->show(onScreenNumber, cutoff, cutoff);
        }
        if (onScreen.flangerSweeps != nullptr) {
            const auto* flanger = std::holds_alternative<HeardFlanger>(wanted[number]) && isSwitchedOn(wanted[number])
                ? place.passage.flanger.get()
                : nullptr;
            onScreen.flangerSweeps->show(onScreenNumber, 0, flanger != nullptr ? flanger->sweep() : 0);
        }
        if (onScreen.eqs != nullptr)
            onScreen.eqs->show(onScreenNumber, eqReaction);
        if (onScreen.stutters != nullptr && std::holds_alternative<HeardStutter>(wanted[number]))
            onScreen.stutters->show(onScreenNumber, isSwitchedOn(wanted[number]) ? place.passage.stutter.get() : nullptr);
        if (onScreen.bumperHits != nullptr) {
            const auto* dist = std::holds_alternative<HeardDistortion>(wanted[number]) && isSwitchedOn(wanted[number])
                ? place.passage.distortion.get()
                : nullptr;
            onScreen.bumperHits->show(onScreenNumber, dist != nullptr ? dist->totalBumperHits() : 0);
        }
        if (onScreen.tremoloSteps != nullptr) {
            const auto* tremolo = std::get_if<HeardTremolo>(&wanted[number]);
            const std::int32_t step = tremolo != nullptr && tremolo->isOn && tremolo->useSteps
                ? place.passage.tremolo.activeStep()
                : tremoloStepInactive;
            onScreen.tremoloSteps->show(onScreenNumber, step);
        }
        follow(place, wanted[number]);
        if (looksForPlayed && makesEchoes(wanted[number])) {
            std::ranges::fill(playedHere, 0.0f);
            keepLouder(playedHere, sound);
            looksForPlayed = !addsSound(wanted[number]); // After it, there are echoes in the sound.
        }
        const bool showsDelay = onScreen.delays != nullptr && std::holds_alternative<HeardDelay>(wanted[number]);
        LoudnessOfSides intoDelay;
        addEchoes(place,
            onScreenNumber,
            wanted[number],
            sound,
            playedHere,
            stepFrames,
            onScreen.sends,
            showsLoudness ? &loudest : nullptr,
            showsDelay ? &intoDelay : nullptr);
        if (onScreen.reverbs != nullptr)
            onScreen.reverbs->show(onScreenNumber, loudest / zeroDecibels, loudest / zeroDecibels);
        if (onScreen.delays != nullptr) {
            const DelayEffect* delay = place.delay.get();
            onScreen.delays->show(onScreenNumber, intoDelay / zeroDecibels, delay != nullptr ? delay->heldBack() : 0);
        }
        place.leftovers.addTo(sound);
        float lufs = lufsSilent;
        const bool showsLufs = onScreen.lufs != nullptr && maximizer != nullptr && maximizer->isOn;
        place.maximizer.letThrough(sound,
            twoSides(incoming, sound.frames()),
            showsSquash && maximizer != nullptr ? &squash : nullptr,
            showsLufs ? &lufs : nullptr);
        if (onScreen.compressors != nullptr)
            onScreen.compressors->show(onScreenNumber, squash.most, squash.last);
        if (onScreen.lufs != nullptr)
            onScreen.lufs->show(onScreenNumber, lufs);
    }
    isFirstBlock = false;
    startsAfresh = false;
}

void EffectChain::letThroughPassage(Place& place,
    std::size_t onScreenNumber,
    StereoBlock sound,
    const std::optional<PlaceInPattern>& songPlace,
    const EffectsOnScreen& onScreen,
    Squash* shown,
    Opening* shownDoors,
    PassagePeaks peaks,
    WatchedRound* shownRound,
    const Sidechains& sidechains,
    EqReaction* shownEq)
{
    const bool isCompressorOnScreen =
        onScreen.compressor != nullptr && onScreen.compressor->isWatched(onScreenNumber);
    place.passage.letThrough(onFirstTrack(sound),
        songPlace,
        onScreen.sounds != nullptr ? onScreen.sounds->watchersOf(onScreenNumber) : SoundToScreen{},
        shown,
        isCompressorOnScreen ? onScreen.compressor : nullptr,
        shownDoors,
        peaks,
        shownRound,
        sidechains,
        shownEq);
}

bool EffectChain::isAnyDucking(HeardChain wanted) const
{
    return std::ranges::any_of(wanted, [](const HeardEffect& effect) { return duckOf(effect).now > 0; })
        || std::ranges::any_of(places, &Place::needsPlayed);
}

void EffectChain::follow(Place& place, const HeardEffect& wanted)
{
    const float opening = isSwitchedOn(wanted) ? 1.0f : 0.0f;
    if (isFirstBlock) {
        place.entrance.jumpTo(opening);
    } else if (wanted.index() != place.kind) {
        endEchoes(place);
        place.entrance.jumpTo(0);
    }
    place.kind = wanted.index();
    place.entrance.moveTo(opening, fadeFrames);
    if (startsAfresh && !place.hasEchoes())
        place.clearEchoes();
}

void EffectChain::addEchoes(Place& place,
    std::size_t onScreenNumber,
    const HeardEffect& wanted,
    StereoBlock sound,
    std::span<const float> playedHere,
    double stepFrames,
    WatchedSends* watched,
    float* loudestOfReverb,
    LoudnessOfSides* intoDelay)
{
    const bool isOnScreen = watched != nullptr && watched->isWatched(onScreenNumber);
    const auto addOf = [&](auto& echoes, const auto& settings, auto... loudest) {
        echoes.follow(settings, stepFrames);
        const bool isAsleep = place.isClosed() && echoes.isSilent();
        if (isAsleep && !isOnScreen && !echoes.needsPlayed())
            return;
        const StereoBlock in = goingInto(place, sound); // Silence while the place is closed.
        if (isOnScreen)
            showWhatGoesIn(*watched, in, zeroDecibels, stepFrames / sampleRate);
        if (intoDelay != nullptr)
            *intoDelay = in.loudestOfSides();
        if (!isAsleep || echoes.needsPlayed())
            echoes.addTo(sound, in, playedHere, loudest...);
    };
    DelayEffect* delay = place.delay.get();
    ReverbEffect* reverb = place.reverb.get();
    if (const auto* settings = std::get_if<HeardDelay>(&wanted); settings && delay)
        addOf(*delay, *settings);
    else if (const auto* room = std::get_if<HeardReverb>(&wanted); room && reverb)
        addOf(*reverb, *room, loudestOfReverb);
}

StereoBlock EffectChain::goingInto(Place& place, StereoBlock sound)
{
    const StereoBlock in = twoSides(incoming, sound.frames());
    for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
        const float now = place.entrance.next();
        in.left[frame] = now * sound.left[frame];
        in.right[frame] = now * sound.right[frame];
    }
    return in;
}

/// Works out at once how they go on without any new sound, and fades that.
void EffectChain::endEchoes(Place& place)
{
    if (!place.hasEchoes()) {
        place.clearEchoes();
        return;
    }
    const StereoBlock last = twoSides(ending, fadeFrames);
    last.clear();
    const auto endOne = [&](auto* echoes) {
        if (echoes == nullptr)
            return;
        echoes->addTo(last, {silence, silence});
        echoes->clear();
    };
    endOne(place.delay.get());
    endOne(place.reverb.get());
    place.entrance.jumpTo(0);
    fadeOut(last);
    add(place.leftovers.roomForAnother(), last);
}

void EffectChain::letThroughOfSongBefore(StereoBlock sound)
{
    for (Place& place : places) {
        place.endsGoingInOfSongBefore.addTo(sound);
        place.passageOfSongBefore.letThrough(onFirstTrack(sound), std::nullopt); // That song stands still.
        place.maximizerOfSongBefore.letThrough(sound, twoSides(incoming, sound.frames()));
    }
}

bool EffectChain::Place::takeEnd(StereoBlock last)
{
    if (!passage.needsWholeSound())
        return false;
    add(endsGoingIn.roomForAnother(), last);
    last.clear();
    return true;
}

bool EffectChain::end(StereoBlock last, bool isAnything)
{
    for (Place& place : places) {
        if (isAnything && place.takeEnd(last))
            isAnything = false; // It comes out with the sound that goes on.
        if (isAnything) {
            // What the place still holds goes on in there. This is only what the end adds to it.
            EffectRack::Passage passage = place.passage;
            passage.forgetSound();
            passage.letThrough(onFirstTrack(last), std::nullopt);
        }
        endEchoes(place);
        isAnything = isAnything || !place.leftovers.isEmpty();
        place.leftovers.addTo(last);
        if (isAnything && place.maximizer.takeEnd(last))
            isAnything = false; // It goes through the places after this one with the sound that still waits here.
        place.passage.beginSteps();
    }
    return isAnything;
}

bool EffectChain::leaveSong(StereoBlock last, bool isAnything, float gain)
{
    isAnything = end(last, isAnything);
    for (Place& place : places) {
        place.passage.transferTo(place.passageOfSongBefore, sampleRate, gain);
        place.endsGoingInOfSongBefore.clear();
        if (!place.endsGoingIn.isEmpty()) { // Or it would ring until somebody lets something through.
            const StereoBlock goingIn = twoSides(ending, fadeFrames);
            goingIn.clear();
            place.endsGoingIn.addTo(goingIn, gain);
            add(place.endsGoingInOfSongBefore.roomForAnother(), goingIn);
        }
        std::swap(place.maximizer, place.maximizerOfSongBefore);
        place.maximizerOfSongBefore.turnDown(gain);
        place.maximizer.clear();
    }
    isFirstBlock = true;
    return isAnything;
}

void EffectChain::startAfresh(bool ringsBefore)
{
    startsAfresh = true;
    soundRingsBefore = ringsBefore;
}

void EffectChain::beginAgain(bool isInMidSound)
{
    for (Place& place : places)
        place.maximizer.beginAgain(isInMidSound);
}

bool EffectChain::goesBySteps() const
{
    return std::ranges::any_of(places, [](const Place& place) { return place.passage.goesBySteps(); });
}

bool EffectChain::isRinging() const
{
    return std::ranges::any_of(places, &Place::isRinging);
}

bool EffectChain::isSilent() const
{
    return !isRinging() && std::ranges::none_of(places, &Place::isRingingOfSongBefore);
}

bool EffectChain::isAtRest() const
{
    return isSilent() && std::ranges::all_of(places, [](const Place& place) {
        return place.passage.isAtRest() && place.delay.isAtRest() && place.reverb.isAtRest()
            && place.maximizer.isAtRest();
    });
}

} // namespace iconsequence
