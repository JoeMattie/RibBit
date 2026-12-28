#include "synth/mix/EffectRack.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <variant>

namespace iconsequence {

namespace {

constexpr double fadeSeconds = 0.005; // As for a note that is cut off.
constexpr double moveSeconds = 0.02;  // As for a fader.

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

bool isSwitchedOn(const HeardEffect& effect)
{
    return std::visit([]([[maybe_unused]] const auto& kind) { return kind.isOn; }, effect); // NoEffect needs no object.
}

/// Whether the tracks send to it, and do not go through it themselves.
bool takesSends(const HeardEffect& effect)
{
    return std::holds_alternative<HeardDelay>(effect) || std::holds_alternative<HeardReverb>(effect);
}

/// Whether it turns down what goes through it, and has a picture of that.
bool squashes(const HeardEffect& effect)
{
    return std::holds_alternative<HeardCompressor>(effect) || std::holds_alternative<HeardPumper>(effect);
}

void showWhatGoesIn(WatchedSends& watched, StereoBlock in, double stepSeconds)
{
    for (std::size_t frame = 0; frame < in.left.size(); ++frame)
        watched.add({.left = std::abs(in.left[frame]) / fullLevel,
            .right = std::abs(in.right[frame]) / fullLevel,
            .stepSeconds = static_cast<float>(stepSeconds)});
}

template <typename Settings, typename Sound>
void followIfWanted(Sound& sound, const HeardEffect& wanted, const std::array<HeardValue, trackCount>& amounts)
{
    if (const auto* settings = std::get_if<Settings>(&wanted); settings && settings->isOn)
        sound.follow(*settings, amounts);
    else
        sound.leave();
}

} // namespace

EffectRack::EffectRack(double sampleRateToUse, int mostFrames)
    : sampleRate(sampleRateToUse)
    , fadeFrames(static_cast<int>(std::ceil(fadeSeconds * sampleRate)))
    , moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
{
    places.reserve(effectPlaceCount);
    for (int number = 0; number < effectPlaceCount; ++number)
        places.emplace_back(sampleRate);
    leftovers.prepare(fadeFrames);
    endsAfterMaster.prepare(fadeFrames);
}

void EffectRack::filter(const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    const HeardRack& wanted,
    const std::optional<PlaceInPattern>& place,
    WatchedEq* watchedEq,
    WatchedPlaces* watchedCompressors,
    WatchedCompressor* watchedCompressor)
{
    bool isQuiet = true; // Nothing rings yet up to here. What rings in one place goes into all after it.
    for (std::size_t number = 0; number < places.size(); ++number) {
        Passage& passage = places[number].passage;
        std::array<HeardValue, trackCount> amounts;
        for (std::size_t track = 0; track < amounts.size(); ++track)
            amounts[track] = shareOf(wanted.sends[track][number]);
        passage.follow(wanted.effects[number], amounts);
        if (startsAfresh)
            isQuiet = passage.arriveInSilence(isQuiet);
        const bool isEqOnScreen = watchedEq != nullptr && watchedEq->isWatched(number);
        const bool isCompressorOnScreen = watchedCompressor != nullptr && watchedCompressor->isWatched(number);
        // One that is switched off or taken out still lets go, but does nothing any more to what is heard.
        const bool showsSquash =
            watchedCompressors != nullptr && squashes(wanted.effects[number]) && isSwitchedOn(wanted.effects[number]);
        Squash squash;
        passage.letThrough(tracks,
            place,
            isEqOnScreen ? watchedEq : nullptr,
            showsSquash ? &squash : nullptr,
            isCompressorOnScreen ? watchedCompressor : nullptr);
        if (watchedCompressors != nullptr)
            watchedCompressors->show(number, squash.most, squash.last);
        places[number].passageOfSongBefore.letThrough(earlier, std::nullopt); // That song stands still.
    }
}

void EffectRack::Passage::follow(const HeardEffect& wanted, const std::array<HeardValue, trackCount>& amounts)
{
    followIfWanted<HeardFilter>(filter, wanted, amounts);
    followIfWanted<HeardEq>(eq, wanted, amounts);
    followIfWanted<HeardCompressor>(compressor, wanted, amounts);
    followIfWanted<HeardPumper>(pumper, wanted, amounts);
}

bool EffectRack::Passage::arriveInSilence(bool isQuiet)
{
    const auto arriveIfQuiet = [&](auto& effect) {
        if (isQuiet)
            effect.arrive();
    };
    isQuiet = isQuiet && filter.isSilent();
    arriveIfQuiet(filter);
    isQuiet = isQuiet && eq.isSilent();
    arriveIfQuiet(eq);
    if (isQuiet || compressor.hearsNothing())
        compressor.startAfresh();
    arriveIfQuiet(compressor);
    arriveIfQuiet(pumper);
    return isQuiet;
}

void EffectRack::Passage::letThrough(const TrackBlocks& tracks,
    const std::optional<PlaceInPattern>& place,
    WatchedEq* watchedEq,
    Squash* shown,
    WatchedCompressor* watchedCompressor)
{
    filter.letThrough(tracks);
    eq.letThrough(tracks, watchedEq);
    compressor.letThrough(tracks, shown, watchedCompressor);
    pumper.letThrough(tracks, place, shown);
}

/// A pumper goes by the song and not by the sound, so it stays as it is.
void EffectRack::Passage::turnDown(float gain)
{
    filter.turnDown(gain);
    eq.turnDown(gain);
    compressor.turnDown(gain);
}

void EffectRack::addTo(StereoBlock out,
    const TrackBlocks& heard,
    const HeardRack& wanted,
    double stepFrames,
    WatchedPlaces* watchedReverbs,
    WatchedSends* watchedSends)
{
    for (std::size_t number = 0; number < places.size(); ++number) {
        Place& place = places[number];
        follow(place, wanted.effects[number]);
        followSends(place, number, wanted);
        // One that is switched off rings out, but its picture shows that it is off.
        const bool showsLoudness = watchedReverbs != nullptr && std::holds_alternative<HeardReverb>(place.effect)
            && isSwitchedOn(place.effect);
        float loudest = 0;
        const bool isOnScreen = watchedSends != nullptr && watchedSends->isWatched(number);
        if (takesSends(place.effect)) {
            const StereoBlock in = twoSides(incoming, out.frames());
            const bool isUsed = collect(place, heard, in);
            if (isOnScreen)
                showWhatGoesIn(*watchedSends, in, stepFrames / sampleRate);
            if (isUsed || !place.isSilent())
                place.addTo(out, in, stepFrames, showsLoudness ? &loudest : nullptr);
        }
        if (watchedReverbs != nullptr)
            watchedReverbs->show(number, loudest / fullLevel, loudest / fullLevel);
    }
    leftovers.addTo(out);
    isFirstBlock = false;
    startsAfresh = false;
}

void EffectRack::Place::addTo(StereoBlock out, StereoBlock in, double stepFrames, float* loudestOfReverb)
{
    if (const auto* settings = std::get_if<HeardDelay>(&effect)) {
        delay.follow(*settings, stepFrames);
        delay.addTo(out, in);
    } else if (const auto* room = std::get_if<HeardReverb>(&effect)) {
        reverb.follow(*room, stepFrames);
        reverb.addTo(out, in, loudestOfReverb);
    }
}

void EffectRack::Place::addLastTo(StereoBlock out, StereoBlock nothing)
{
    delay.addTo(out, nothing);
    delay.clear();
    reverb.addTo(out, nothing);
    reverb.clear();
}

void EffectRack::follow(Place& place, const HeardEffect& wanted)
{
    const float opening = isSwitchedOn(wanted) ? 1.0f : 0.0f;
    if (isFirstBlock) {
        place.entrance.jumpTo(opening);
    } else if (wanted.index() != place.effect.index()) {
        end(place);
        place.entrance.jumpTo(0);
    }
    place.effect = wanted;
    place.entrance.moveTo(opening, fadeFrames);
}

void EffectRack::followSends(Place& place, std::size_t number, const HeardRack& wanted)
{
    for (std::size_t track = 0; track < place.sends.size(); ++track) {
        const HeardValue amount = shareOf(wanted.sends[track][number]);
        // Nobody hears a jump while the place is closed, and later nothing may be left of the way there.
        if (isFirstBlock || startsAfresh || place.isClosed())
            place.sends[track].jumpTo(amount.now);
        else
            place.sends[track].follow(amount, moveFrames);
    }
}

/// Adds up what the tracks send to this place. False when none of them sends anything.
bool EffectRack::collect(Place& place, const TrackBlocks& heard, StereoBlock in)
{
    in.clear();
    if (place.isClosed())
        return false;
    bool isUsed = false;
    for (std::size_t track = 0; track < heard.size(); ++track) {
        SmoothGain& send = place.sends[track];
        if (send.isStill() && send.now() == 0)
            continue;
        isUsed = true;
        for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
            const float now = send.next();
            in.left[frame] += now * heard[track].left[frame];
            in.right[frame] += now * heard[track].right[frame];
        }
    }
    if (place.entrance.isStill())
        return isUsed;
    for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
        const float now = place.entrance.next();
        in.left[frame] *= now;
        in.right[frame] *= now;
    }
    return isUsed;
}

void EffectRack::end(float masterGain)
{
    for (Place& place : places) {
        end(place);
        place.passage.beginSteps();
    }
    if (!leftovers.isEmpty())
        leftovers.addTo(endsAfterMaster.roomForAnother(), masterGain);
}

void EffectRack::leaveSong(float masterGain)
{
    end(masterGain);
    for (Place& place : places) {
        place.passageOfSongBefore = place.passage;
        place.passageOfSongBefore.turnDown(masterGain); // The faders are already in the notes that ring on.
        place.passage = Passage(sampleRate);
    }
    isFirstBlock = true;
}

/// Works out at once how the place goes on without any new sound, and fades that.
void EffectRack::end(Place& place)
{
    if (place.isSilent())
        return;
    const StereoBlock last = twoSides(ending, fadeFrames);
    last.clear();
    place.addLastTo(last, {silence, silence});
    place.entrance.jumpTo(0);

    const StereoBlock room = leftovers.roomForAnother();
    for (std::size_t frame = 0; frame < last.left.size(); ++frame) {
        const float share = 1 - static_cast<float>(frame + 1) / static_cast<float>(fadeFrames);
        room.left[frame] += share * last.left[frame];
        room.right[frame] += share * last.right[frame];
    }
}

bool EffectRack::goesBySteps() const
{
    return std::ranges::any_of(places, [](const Place& place) { return place.passage.pumper.hasTracks(); });
}

bool EffectRack::isRinging() const
{
    return !leftovers.isEmpty()
        || std::ranges::any_of(places,
            [](const Place& place) { return !place.isSilent() || !place.passage.isSilent(); });
}

bool EffectRack::isSilent() const
{
    return !isRinging() && endsAfterMaster.isEmpty()
        && std::ranges::all_of(places, [](const Place& place) { return place.passageOfSongBefore.isSilent(); });
}

bool EffectRack::isAtRest() const
{
    return isSilent() && std::ranges::all_of(places, [](const Place& place) { return place.passage.isAtRest(); });
}

} // namespace iconsequence
