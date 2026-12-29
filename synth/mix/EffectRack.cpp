#include "synth/mix/EffectRack.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <span>
#include <variant>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

/// The loudest sample that any track lets into a place with these amounts.
float loudestOf(const TrackBlocks& tracks, const std::array<HeardValue, trackCount>& amounts)
{
    float loudest = 0;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (amounts[track].now > 0)
            loudest = std::max(loudest, amounts[track].now * tracks[track].loudest());
    return loudest;
}

template <typename Settings, typename Sound, typename... More>
void followIfWanted(
    Sound& sound, const HeardEffect& wanted, const std::array<HeardValue, trackCount>& amounts, More... more)
{
    if (const auto* settings = std::get_if<Settings>(&wanted); settings && settings->isOn)
        sound.follow(*settings, amounts, more...);
    else
        sound.leave();
}

} // namespace

EffectRack::EffectRack(double sampleRateToUse, int mostFrames)
    : sampleRate(sampleRateToUse)
    , fadeFrames(shortFadeFrames(sampleRate))
    , moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , sent(2 * static_cast<std::size_t>(mostFrames))
    , played(static_cast<std::size_t>(effectPlaceCount) * static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
    , ways(mostFrames, fadeFrames)
{
    places.reserve(effectPlaceCount);
    for (int number = 0; number < effectPlaceCount; ++number)
        places.emplace_back(sampleRate);
}

void EffectRack::filter(const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    const HeardRack& wanted,
    const std::optional<PlaceInPattern>& place,
    double stepFrames,
    WatchedSounds* watchedSounds,
    WatchedPlaces* watchedCompressors,
    WatchedCompressor* watchedCompressor,
    WatchedPlaces* watchedGates,
    WatchedPlaces* watchedReverbs,
    WatchedPlaces* watchedLoudnessIn,
    WatchedRounds* watchedRounds,
    const Sidechains& sidechains)
{
    bool isQuiet = true; // Nothing rings yet up to here. What rings in one place goes into all after it.
    for (std::size_t number = 0; number < places.size(); ++number) {
        Passage& passage = places[number].passage;
        std::array<HeardValue, trackCount> amounts;
        for (std::size_t track = 0; track < amounts.size(); ++track)
            amounts[track] = shareOf(wanted.sends[track][number]);
        passage.follow(wanted.effects[number], amounts, stepFrames);
        if (startsAfresh)
            isQuiet = passage.arriveInSilence(isQuiet);
        const bool isCompressorOnScreen = watchedCompressor != nullptr && watchedCompressor->isWatched(number);
        // One that is switched off or taken out still lets go, but does nothing any more to what is heard.
        const bool showsSquash =
            watchedCompressors != nullptr && squashes(wanted.effects[number]) && isSwitchedOn(wanted.effects[number]);
        const bool showsDoors = watchedGates != nullptr && isGateOn(wanted.effects[number]);
        if (watchedLoudnessIn != nullptr) {
            const float loudest = showsLoudnessIn(wanted.effects[number]) ? loudestOf(tracks, amounts) : 0;
            watchedLoudnessIn->show(number, loudest / fullLevel, loudest / fullLevel);
        }
        const bool hasAmpOnScreen =
            watchedReverbs != nullptr && std::holds_alternative<HeardAmp>(wanted.effects[number]);
        Squash squash;
        Opening opening;
        float loudestOfAmp = 0;
        passage.letThrough(tracks,
            place,
            watchedSounds != nullptr ? watchedSounds->watchersOf(number) : SoundToScreen{},
            showsSquash ? &squash : nullptr,
            isCompressorOnScreen ? watchedCompressor : nullptr,
            showsDoors ? &opening : nullptr,
            hasAmpOnScreen && isSwitchedOn(wanted.effects[number]) ? &loudestOfAmp : nullptr,
            roundToShow(watchedRounds, number, wanted.effects[number]),
            sidechains);
        if (watchedCompressors != nullptr)
            watchedCompressors->show(number, squash.most, squash.last);
        if (watchedGates != nullptr)
            watchedGates->show(number, opening.most, opening.last);
        if (hasAmpOnScreen)
            watchedReverbs->show(number, loudestOfAmp / fullLevel, loudestOfAmp / fullLevel);
        places[number].passageOfSongBefore.letThrough(earlier, std::nullopt); // That song stands still.
    }
}

void EffectRack::Passage::follow(
    const HeardEffect& wanted, const std::array<HeardValue, trackCount>& amounts, double stepFrames)
{
    followIfWanted<HeardFilter>(filter, wanted, amounts);
    followIfWanted<HeardEq>(eq, wanted, amounts);
    followIfWanted<HeardCompressor>(compressor, wanted, amounts);
    followIfWanted<HeardTubeDrive>(tubeDrive, wanted, amounts);
    followIfWanted<HeardPumper>(pumper, wanted, amounts, stepFrames);
    followIfWanted<HeardGate>(gate, wanted, amounts);
    followIfWanted<HeardTremolo>(tremolo, wanted, amounts, stepFrames);
    followIfWanted<HeardAmp>(amp, wanted, amounts);
    followIfWanted<HeardFuzz>(fuzz, wanted, amounts);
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
    isQuiet = isQuiet && tubeDrive.isSilent();
    arriveIfQuiet(tubeDrive);
    isQuiet = isQuiet && pumper.isSilent();
    if (isQuiet)
        pumper.startAfresh();
    arriveIfQuiet(pumper);
    if (isQuiet)
        gate.startAfresh();
    arriveIfQuiet(gate);
    arriveIfQuiet(tremolo);
    isQuiet = isQuiet && amp.isSilent();
    arriveIfQuiet(amp);
    isQuiet = isQuiet && fuzz.isSilent();
    arriveIfQuiet(fuzz);
    return isQuiet;
}

void EffectRack::Passage::letThrough(const TrackBlocks& tracks,
    const std::optional<PlaceInPattern>& place,
    SoundToScreen soundToScreen,
    Squash* shown,
    WatchedCompressor* watchedCompressor,
    Opening* shownDoors,
    float* loudestOfAmp,
    WatchedRound* shownRound,
    const Sidechains& sidechains)
{
    // While one of these takes the place of another, both sound for a moment. The picture gets only the new one.
    const auto toScreenUnless = [&](bool isAnotherIn) { return isAnotherIn ? SoundToScreen{} : soundToScreen; };
    filter.letThrough(tracks, toScreenUnless(!eq.hasLeft() || !pumper.hasLeft()));
    eq.letThrough(tracks, toScreenUnless(!filter.hasLeft() || !pumper.hasLeft()));
    compressor.letThrough(tracks, shown, watchedCompressor, sidechains);
    tubeDrive.letThrough(tracks);
    pumper.letThrough(
        tracks, place, shown, shownRound, sidechains, toScreenUnless(!filter.hasLeft() || !eq.hasLeft()));
    gate.letThrough(tracks, shownDoors);
    tremolo.letThrough(tracks, place);
    amp.letThrough(tracks, loudestOfAmp);
    fuzz.letThrough(tracks);
}

/// A pumper and a tremolo go by the song or its notes and not by the sound, so their gain stays as it is. A compressor
/// goes by all tracks together. So where a group is quieter, it lets go a little, with its Release.
void EffectRack::Passage::turnDown(float gain, const std::array<float, rowCount>& groupGains)
{
    std::array<float, trackCount> gains{};
    for (std::size_t track = 0; track < gains.size(); ++track)
        gains[track] = gain * groupGains[track / tracksInPattern];
    filter.turnDown(gains);
    eq.turnDown(gains);
    compressor.turnDown(gain);
    tubeDrive.turnDown(gains);
    pumper.turnDown(gains);
    gate.turnDown(gains);
    amp.turnDown(gains);
    fuzz.turnDown(gains);
}

void EffectRack::Passage::forgetSound()
{
    filter.turnDown({});
    eq.turnDown({});
    pumper.turnDown({});
}

void EffectRack::addTo(StereoBlock out,
    const TrackBlocks& heard,
    const HeardRack& wanted,
    double stepFrames,
    WatchedPlaces* watchedReverbs,
    WatchedSends* watchedSends,
    WatchedDelays* watchedDelays,
    const GroupsInMix& groups)
{
    for (std::size_t number = 0; number < places.size(); ++number) {
        follow(number, wanted.effects[number]);
        followSends(places[number], number, wanted);
    }
    for (int done = 0; done < out.frames();) {
        const int count = std::min(out.frames() - done, followGoals(wanted));
        const auto partOf = [&](StereoBlock whole) {
            return whole.frames() == 0 ? whole : whole.part(done, count);
        };
        TrackBlocks part;
        std::ranges::transform(heard, part.begin(), partOf);
        GroupsInMix partOfGroups;
        std::ranges::transform(groups.into, partOfGroups.into.begin(), partOf);
        std::ranges::transform(groups.tracks, partOfGroups.tracks.begin(), partOf);
        addPartTo(
            out.part(done, count), part, stepFrames, watchedReverbs, watchedSends, watchedDelays, partOfGroups);
        done += count;
        isFirstBlock = false;
    }
    startsAfresh = false;
}

void EffectRack::addPartTo(StereoBlock out,
    const TrackBlocks& heard,
    double stepFrames,
    WatchedPlaces* watchedReverbs,
    WatchedSends* watchedSends,
    WatchedDelays* watchedDelays,
    const GroupsInMix& groups)
{
    ways.begin(out.frames());
    const bool isAnyDucking = std::ranges::any_of(places, &Place::needsPlayed);
    for (std::size_t number = 0; isAnyDucking && number < places.size(); ++number)
        std::ranges::fill(playedInto(number, out.frames()), 0.0f);
    for (const std::size_t number : ways.order()) {
        Place& place = places[number];
        const std::span<float> playedHere = isAnyDucking ? playedInto(number, out.frames()) : std::span<float>{};
        // What is played into an effect that adds nothing is not heard in the next one either.
        const bool isPlayedHeard = addsSound(place.effect);
        if (isAnyDucking && !isPlayedHeard)
            passPlayedOn(number, out.frames());
        // One that is switched off rings out, but its picture shows that it is off.
        const bool showsLoudness = watchedReverbs != nullptr && std::holds_alternative<HeardReverb>(place.effect)
            && isSwitchedOn(place.effect);
        float loudest = 0;
        const bool isOnScreen = watchedSends != nullptr && watchedSends->isWatched(number);
        LoudnessOfSides intoDelay;
        if (takesSends(place.effect)) {
            const StereoBlock in = twoSides(incoming, out.frames());
            const bool isUsed = collect(place, heard, groups.tracks, ways.others(number), in, playedHere);
            if (isOnScreen)
                showWhatGoesIn(*watchedSends, in, fullLevel, stepFrames / sampleRate);
            if (watchedDelays != nullptr && std::holds_alternative<HeardDelay>(place.effect))
                intoDelay = in.loudestOfSides();
            if (isUsed || !place.isSilent() || place.needsPlayed())
                place.addTo(
                    ways.soundOf(number, out), in, playedHere, stepFrames, showsLoudness ? &loudest : nullptr);
        }
        if (isAnyDucking && isPlayedHeard)
            passPlayedOn(number, out.frames());
        ways.sendOn(number, out, groups.into);
        if (watchedReverbs != nullptr && !std::holds_alternative<HeardAmp>(place.effect))
            watchedReverbs->show(number, loudest / fullLevel, loudest / fullLevel);
        if (watchedDelays != nullptr)
            watchedDelays->show(number, intoDelay / fullLevel, place.delay.heldBack());
    }
    ways.addEndsTo(out, groups.into);
}

/// How loud each frame is that somebody plays into this place, also through others. A reverb that rings into a delay is
/// not played, or the echoes would never come up over it.
std::span<float> EffectRack::playedInto(std::size_t place, int frames)
{
    const std::size_t most = played.size() / places.size();
    return std::span(played).subspan(place * most, static_cast<std::size_t>(frames));
}

void EffectRack::passPlayedOn(std::size_t from, int frames)
{
    for (std::size_t to = 0; to < places.size(); ++to)
        if (ways.goesTo(from, to))
            keepLouder(playedInto(to, frames), playedInto(from, frames));
}

void EffectRack::Place::addTo(StereoBlock out,
    StereoBlock in,
    std::span<const float> playedHere,
    double stepFrames,
    float* loudestOfReverb)
{
    if (const auto* settings = std::get_if<HeardDelay>(&effect)) {
        delay.follow(*settings, stepFrames);
        delay.addTo(out, in, playedHere);
    } else if (const auto* room = std::get_if<HeardReverb>(&effect)) {
        reverb.follow(*room, stepFrames);
        reverb.addTo(out, in, playedHere, loudestOfReverb);
    }
}

/// Also when Duck only begins now.
bool EffectRack::Place::needsPlayed() const
{
    return duckOf(effect).now > 0 || delay.needsPlayed() || reverb.needsPlayed();
}

void EffectRack::Place::addLastTo(StereoBlock out, StereoBlock nothing)
{
    delay.addTo(out, nothing);
    delay.clear();
    reverb.addTo(out, nothing);
    reverb.clear();
}

void EffectRack::follow(std::size_t number, const HeardEffect& wanted)
{
    Place& place = places[number];
    const float opening = isSwitchedOn(wanted) ? 1.0f : 0.0f;
    if (isFirstBlock) {
        place.entrance.jumpTo(opening);
    } else if (wanted.index() != place.effect.index()) {
        end(number);
        place.entrance.jumpTo(0);
    }
    place.effect = wanted;
    place.entrance.moveTo(opening, fadeFrames);
    if (startsAfresh && place.isSilent()) {
        place.delay.clear();
        place.reverb.clear();
    }
}

void EffectRack::followSends(Place& place, std::size_t number, const HeardRack& wanted)
{
    const auto follow = [&](SmoothGain& send, HeardValue amount) {
        // Nobody hears a jump while the place is closed, and later nothing may be left of the way there.
        if (isFirstBlock || startsAfresh || place.isClosed())
            send.jumpTo(amount.now);
        else
            send.follow(amount, wanted.sendsAreQuick ? fadeFrames : moveFrames);
    };
    const std::optional<int> group = groupAtTheEnd(wanted.goals, static_cast<int>(number));
    for (std::size_t track = 0; track < place.sends.size(); ++track) {
        const HeardValue amount = shareOf(wanted.sends[track][number]);
        const bool comesBack = group == rowOf(static_cast<int>(track));
        follow(place.sends[track], comesBack ? HeardValue{} : amount);
        follow(place.sendsToOwnGroup[track], comesBack ? amount : HeardValue{});
    }
}

/// The answer is as for EffectWays::follow().
int EffectRack::followGoals(const HeardRack& wanted)
{
    if (isFirstBlock)
        ways.jumpTo(wanted.goals, wanted.mutedGroups);
    return ways.follow(
        wanted.goals, wanted.mutedGroups, silentPlaces(), wanted.sendsAreQuick ? fadeFrames : moveFrames);
}

EffectWays::Places EffectRack::silentPlaces() const
{
    EffectWays::Places silent{};
    std::ranges::transform(places, silent.begin(), &Place::isSilent);
    return silent;
}

bool EffectRack::goesToGroups(const EffectGoals& goals) const
{
    for (std::size_t group = 0; group < rowCount; ++group)
        if (ways.goesToGroup(group))
            return true;
    return std::ranges::any_of(goals, [](const EffectGoal& goal) { return std::holds_alternative<ToGroup>(goal); });
}

/// Adds up what the tracks send to this place and what comes from other effects. False when nobody sends anything.
/// `playedHere` is empty when no Duck wants it. It gets what the tracks send also while the place is closed, so that
/// echoes that ring out do not come up.
bool EffectRack::collect(Place& place,
    const TrackBlocks& heard,
    const TrackBlocks& beforeGroups,
    std::optional<StereoBlock> others,
    StereoBlock in,
    std::span<float> playedHere)
{
    in.clear();
    const bool isListening = !playedHere.empty();
    if (place.isClosed() && !isListening)
        return false;
    const StereoBlock ofTracks = twoSides(sent, in.frames());
    if (isListening)
        ofTracks.clear();
    bool isUsed = others.has_value();
    if (others)
        add(in, *others);
    const auto addFrom = [&](const StereoBlock& track, SmoothGain& send) {
        if (send.isStill() && send.now() == 0)
            return;
        isUsed = true;
        for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
            const float now = send.next();
            in.left[frame] += now * track.left[frame];
            in.right[frame] += now * track.right[frame];
            if (isListening) {
                ofTracks.left[frame] += now * track.left[frame];
                ofTracks.right[frame] += now * track.right[frame];
            }
        }
    };
    for (std::size_t track = 0; track < heard.size(); ++track) {
        addFrom(heard[track], place.sends[track]);
        addFrom(beforeGroups[track], place.sendsToOwnGroup[track]);
    }
    if (isListening)
        keepLouder(playedHere, ofTracks);
    if (place.isClosed()) {
        in.clear();
        return false;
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

bool EffectRack::end(StereoBlock last, const GroupBlocks& lastOfGroups)
{
    for (std::size_t number = 0; number < places.size(); ++number) {
        end(number);
        places[number].passage.beginSteps();
    }
    const bool isAnything = ways.hasEnds();
    ways.takeEnds(last, lastOfGroups);
    return isAnything;
}

bool EffectRack::leaveSong(StereoBlock last,
    float masterGain,
    const std::array<float, rowCount>& groupGains,
    const GroupBlocks& lastOfGroups)
{
    const bool isAnything = end(last, lastOfGroups);
    for (Place& place : places) {
        place.passageOfSongBefore = place.passage;
        place.passageOfSongBefore.turnDown(masterGain, groupGains); // They are already in the notes that ring on.
        place.passage = Passage(sampleRate);
    }
    isFirstBlock = true;
    return isAnything;
}

/// Works out at once how the place goes on without any new sound, and fades that.
void EffectRack::end(std::size_t number)
{
    Place& place = places[number];
    if (place.isSilent()) {
        place.delay.clear();
        place.reverb.clear();
        return;
    }
    const StereoBlock last = twoSides(ending, fadeFrames);
    last.clear();
    place.addLastTo(last, {silence, silence});
    place.entrance.jumpTo(0);
    fadeOut(last);
    ways.end(number, last);
}

bool EffectRack::goesBySteps() const
{
    return std::ranges::any_of(places, [](const Place& place) { return place.passage.goesBySteps(); });
}

bool EffectRack::isRingingInTracks() const
{
    return std::ranges::any_of(places, [](const Place& place) { return !place.passage.isSilent(); });
}

bool EffectRack::isRinging() const
{
    return ways.hasEnds() || isRingingInTracks()
        || std::ranges::any_of(places, [](const Place& place) { return !place.isSilent(); });
}

bool EffectRack::isSilent() const
{
    return !isRinging()
        && std::ranges::all_of(places, [](const Place& place) { return place.passageOfSongBefore.isSilent(); });
}

bool EffectRack::isAtRest() const
{
    return isSilent() && std::ranges::all_of(places, [](const Place& place) {
        return place.passage.isAtRest() && place.delay.isAtRest() && place.reverb.isAtRest();
    });
}

} // namespace iconsequence
