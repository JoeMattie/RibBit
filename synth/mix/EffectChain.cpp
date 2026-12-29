#include "synth/mix/EffectChain.h"

#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <array>
#include <span>
#include <variant>

namespace iconsequence {

namespace {

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

/// What goes through a place is the first track here. Nothing goes through on any other one, so those have no samples.
TrackBlocks onFirstTrack(StereoBlock sound)
{
    TrackBlocks tracks;
    tracks.front() = sound;
    return tracks;
}

std::array<HeardValue, trackCount> allOfFirstTrack()
{
    std::array<HeardValue, trackCount> amounts;
    amounts.front() = {1};
    return amounts;
}

} // namespace

EffectChain::EffectChain(double sampleRateToUse, int mostFrames, float zeroDecibelsToUse)
    : sampleRate(sampleRateToUse)
    , zeroDecibels(zeroDecibelsToUse)
    , fadeFrames(shortFadeFrames(sampleRateToUse))
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
{
    for (int number = 0; number < chainPlaceCount; ++number)
        places.emplace_back(sampleRate, zeroDecibels, fadeFrames);
}

void EffectChain::makeRoomFor(const ChainPlaces& effects)
{
    for (std::size_t number = 0; number < effects.size(); ++number) {
        if (std::holds_alternative<Delay>(effects[number]))
            places[number].delay.make(sampleRate);
        else if (std::holds_alternative<Reverb>(effects[number]))
            places[number].reverb.make(sampleRate);
    }
}

void EffectChain::letThrough(StereoBlock sound,
    const HeardChain& wanted,
    double stepFrames,
    const std::optional<PlaceInPattern>& songPlace,
    const EffectsOnScreen& onScreen)
{
    bool isQuiet = !soundRingsBefore; // Nothing rings yet up to here. What rings in one place goes into all after it.
    for (std::size_t number = 0; number < places.size(); ++number) {
        Place& place = places[number];
        place.passage.follow(wanted[number], allOfFirstTrack());
        if (startsAfresh)
            isQuiet = place.passage.arriveInSilence(isQuiet) && !place.isRinging();
        const std::size_t onScreenNumber = effectPlaceCount + number;
        letThroughPassage(place, onScreenNumber, wanted[number], sound, songPlace, onScreen);

        follow(place, wanted[number]);
        // One that is switched off rings out, but its picture shows that it is off.
        const bool showsLoudness = onScreen.reverbs != nullptr && isSwitchedOn(wanted[number]);
        float loudest = 0;
        addEchoes(place, wanted[number], sound, stepFrames, showsLoudness ? &loudest : nullptr);
        if (onScreen.reverbs != nullptr)
            onScreen.reverbs->show(onScreenNumber, loudest / zeroDecibels, loudest / zeroDecibels);
        place.leftovers.addTo(sound);
    }
    isFirstBlock = false;
    startsAfresh = false;
}

void EffectChain::letThroughPassage(Place& place,
    std::size_t onScreenNumber,
    const HeardEffect& wanted,
    StereoBlock sound,
    const std::optional<PlaceInPattern>& songPlace,
    const EffectsOnScreen& onScreen)
{
    const bool isSoundOnScreen = onScreen.sound != nullptr && onScreen.sound->isWatched(onScreenNumber);
    const bool isCompressorOnScreen =
        onScreen.compressor != nullptr && onScreen.compressor->isWatched(onScreenNumber);
    const bool showsSquash = onScreen.compressors != nullptr && squashes(wanted) && isSwitchedOn(wanted);
    Squash squash;
    place.passage.letThrough(onFirstTrack(sound),
        songPlace,
        isSoundOnScreen ? onScreen.sound : nullptr,
        showsSquash ? &squash : nullptr,
        isCompressorOnScreen ? onScreen.compressor : nullptr);
    if (onScreen.compressors != nullptr)
        onScreen.compressors->show(onScreenNumber, squash.most, squash.last);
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
}

void EffectChain::addEchoes(
    Place& place, const HeardEffect& wanted, StereoBlock sound, double stepFrames, float* loudestOfReverb)
{
    const auto isAsleep = [&place](const auto& echoes) { return place.isClosed() && echoes.isSilent(); };
    DelayEffect* delay = place.delay.get();
    ReverbEffect* reverb = place.reverb.get();
    if (const auto* settings = std::get_if<HeardDelay>(&wanted); settings && delay) {
        delay->follow(*settings, stepFrames);
        if (!isAsleep(*delay))
            delay->addTo(sound, goingInto(place, sound));
    } else if (const auto* room = std::get_if<HeardReverb>(&wanted); room && reverb) {
        reverb->follow(*room, stepFrames);
        if (!isAsleep(*reverb))
            reverb->addTo(sound, goingInto(place, sound), loudestOfReverb);
    }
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
    if (!place.hasEchoes())
        return;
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
    for (Place& place : places)
        place.passageOfSongBefore.letThrough(onFirstTrack(sound), std::nullopt); // That song stands still.
}

bool EffectChain::end(StereoBlock last, bool isAnything)
{
    for (Place& place : places) {
        if (isAnything) {
            // What the place still holds goes on in there. This is only what the end adds to it.
            EffectRack::Passage passage = place.passage;
            passage.forgetSound();
            passage.letThrough(onFirstTrack(last), std::nullopt);
        }
        endEchoes(place);
        isAnything = isAnything || !place.leftovers.isEmpty();
        place.leftovers.addTo(last);
        place.passage.beginSteps();
    }
    return isAnything;
}

bool EffectChain::leaveSong(StereoBlock last, bool isAnything, float gain)
{
    isAnything = end(last, isAnything);
    for (Place& place : places) {
        place.passageOfSongBefore = place.passage;
        place.passageOfSongBefore.turnDown(gain); // It is already in the notes that ring on.
        place.passage = EffectRack::Passage(sampleRate, zeroDecibels);
    }
    isFirstBlock = true;
    return isAnything;
}

void EffectChain::startAfresh(bool ringsBefore)
{
    startsAfresh = true;
    soundRingsBefore = ringsBefore;
}

bool EffectChain::goesBySteps() const
{
    return std::ranges::any_of(places, [](const Place& place) { return place.passage.pumper.hasTracks(); });
}

bool EffectChain::isRinging() const
{
    return std::ranges::any_of(places, &Place::isRinging);
}

bool EffectChain::isSilent() const
{
    return !isRinging()
           && std::ranges::all_of(places, [](const Place& place) { return place.passageOfSongBefore.isSilent(); });
}

bool EffectChain::isAtRest() const
{
    return isSilent() && std::ranges::all_of(places, [](const Place& place) { return place.passage.isAtRest(); });
}

} // namespace iconsequence
