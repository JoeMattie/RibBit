#include "synth/mix/GroupEffects.h"

#include "synth/mix/Limiter.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <span>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

bool hasEffect(HeardChain chain)
{
    return std::ranges::any_of(
        chain, [](const HeardEffect& effect) { return !std::holds_alternative<NoEffect>(effect); });
}

std::span<const StereoBlock> tracksOf(std::size_t group, const TrackBlocks& tracks)
{
    return std::span(tracks).subspan(group * tracksInPattern, tracksInPattern);
}

void addUp(StereoBlock sum, std::span<const StereoBlock> tracks)
{
    sum.clear();
    for (const StereoBlock& track : tracks)
        add(sum, track);
}

StereoBlock twoSides(std::span<float> samples)
{
    return {samples.first(samples.size() / 2), samples.last(samples.size() / 2)};
}

void turnDown(StereoBlock sound, float gain)
{
    for (const std::span<float> side : {sound.left, sound.right})
        for (float& sample : side)
            sample *= gain;
}

} // namespace

GroupEffects::Waiting::Waiting(double sampleRate, int longestEnd, int places)
    : delay(sampleRate, std::max(mostDelayFrames(sampleRate), places * FlangerEffect::throughZeroDelayFrames(sampleRate)))
{
    ends.prepare(longestEnd);
}

void GroupEffects::Waiting::beginAgain(bool isInMidSound)
{
    if (isInMidSound)
        delay.beginInMidSound();
    else
        delay.clear();
}

void GroupEffects::Waiting::letThrough(StereoBlock sound)
{
    ends.addTo(sound, gainOfEnds);
    delay.letThrough(sound);
}

bool GroupEffects::Waiting::takeEnd(StereoBlock last)
{
    if (!delay.isInUse())
        return false;
    add(ends.roomForAnother(), last);
    last.clear();
    return true;
}

void GroupEffects::Waiting::leaveSong(Waiting& before, float gain)
{
    std::swap(*this, before);
    before.delay.turnDown(gain);
    before.gainOfEnds *= gain;
    delay.clear();
    ends.clear();
    gainOfEnds = 1;
}

GroupEffects::Group::Group(double sampleRate, int mostFrames, int longestEnd, Rack rack)
    : waitingForRack(sampleRate, longestEnd, effectPlaceCount)
    , waitingForRackOfSongBefore(sampleRate, longestEnd, effectPlaceCount)
    , effects(sampleRate, mostFrames, Limiter::ceiling, rack) // As on the meter of the group.
    , waiting(sampleRate, longestEnd)
    , waitingOfSongBefore(sampleRate, longestEnd)
{
}

GroupEffects::GroupEffects(double sampleRate, int mostFrames)
    : sums(2 * static_cast<std::size_t>(mostFrames) * rowCount)
    , others(sampleRate, shortFadeFrames(sampleRate))
    , othersOfSongBefore(sampleRate, shortFadeFrames(sampleRate))
{
    for (int group = 0; group < rowCount; ++group)
        groups.emplace_back(sampleRate, mostFrames, shortFadeFrames(sampleRate), rackOfGroup(group));
}

void GroupEffects::makeRoomFor(const Song& song)
{
    for (std::size_t group = 0; group < groups.size(); ++group)
        groups[group].effects.makeRoomFor(song.trackGroups[group].effects);
}

int GroupEffects::delayFrames(const HeardGroups& wanted) const
{
    int latest = 0;
    for (std::size_t group = 0; group < groups.size(); ++group)
        latest = std::max(latest, groups[group].effects.delayFrames(wanted[group]));
    return latest;
}

StereoBlock GroupEffects::roomFor(std::size_t group, int frames)
{
    const std::size_t each = sums.size() / groups.size();
    return twoSides(std::span(sums).subspan(group * each, each)).part(0, frames);
}

void GroupEffects::beginUse()
{
    isUsed = true;
    const bool isInMidSound = !others.delay.isSilent();
    others.beginAgain(isInMidSound); // All tracks went into it so far. That must not come once more.
    for (Group& group : groups) {
        group.waitingForRack.beginAgain(isInMidSound);
        group.waiting.beginAgain(isInMidSound);
        group.effects.beginAgain(isInMidSound);
    }
}

void GroupEffects::begin(const TrackBlocks& tracks, const HeardGroups& wanted, bool getsMore, int framesLate)
{
    blockFrames = tracks.front().frames();
    isWanted = getsMore || framesLate > 0 || std::ranges::any_of(wanted, hasEffect);
    if (isWanted && !isUsed)
        beginUse();
    if (!isUsed)
        return;
    for (std::size_t number = 0; number < groups.size(); ++number) {
        addUp(soundOf(number), tracksOf(number, tracks));
        groups[number].waitingForRack.delay.waitFor(framesLate);
        groups[number].waitingForRack.letThrough(soundOf(number));
    }
}

void GroupEffects::letThrough(const HeardGroups& wanted,
    double stepFrames,
    const std::optional<PlaceInPattern>& place,
    const EffectsOnScreen& onScreen,
    const Sidechains& sidechains)
{
    const int latest = delayFrames(wanted);
    others.delay.waitFor(latest);
    for (std::size_t number = 0; number < groups.size(); ++number) {
        Group& group = groups[number];
        // Also without a sound, or an effect that comes later would begin with a jump, as at the start of a song.
        const StereoBlock sound = soundOf(number).part(0, isUsed ? blockFrames : 0);
        group.effects.letThrough(sound, wanted[number], stepFrames, place, onScreen, sidechains);
        group.waiting.delay.waitFor(latest - group.effects.delayFrames(wanted[number]));
    }
}

void GroupEffects::addTo(StereoBlock mix)
{
    others.letThrough(mix);
    if (!isUsed)
        return;
    for (std::size_t number = 0; number < groups.size(); ++number) {
        const StereoBlock sound = soundOf(number);
        groups[number].waiting.letThrough(sound);
        add(mix, sound);
    }
}

void GroupEffects::addUpSongBefore(const TrackBlocks& earlier)
{
    const StereoBlock all = earlier.front();
    if (!isUsedBySongBefore) {
        for (std::size_t track = 1; track < earlier.size(); ++track)
            add(all, earlier[track]);
        return;
    }
    for (std::size_t number = 0; number < groups.size(); ++number) {
        const StereoBlock sound = roomFor(number, all.frames());
        addUp(sound, tracksOf(number, earlier));
        groups[number].waitingForRackOfSongBefore.letThrough(sound);
        groups[number].effects.letThroughOfSongBefore(sound);
        groups[number].waitingOfSongBefore.letThrough(sound);
    }
    all.clear();
    othersOfSongBefore.letThrough(all);
    for (std::size_t number = 0; number < groups.size(); ++number)
        add(all, roomFor(number, all.frames()));
}

/// `endOfGroup` works out the end of one group from what goes into it, and says whether there is anything in it.
template <typename EndOfGroup>
bool GroupEffects::addEnds(
    StereoBlock last, bool isAnything, const GroupBlocks& lastOfGroups, const Gains& volumes, EndOfGroup endOfGroup)
{
    if (isAnything && others.takeEnd(last))
        isAnything = false; // It joins the mix with the sound that still waits here.
    for (std::size_t number = 0; number < groups.size(); ++number) {
        const StereoBlock lastOfGroup = lastOfGroups[number];
        if (!endOfGroup(number, lastOfGroup, lastOfGroup.loudest() > 0))
            continue;
        turnDown(lastOfGroup, volumes[number]);
        if (groups[number].waiting.takeEnd(lastOfGroup))
            continue;
        add(last, lastOfGroup);
        isAnything = true;
    }
    return isAnything;
}

bool GroupEffects::end(StereoBlock last, bool isAnything, const GroupBlocks& lastOfGroups, const Gains& volumes)
{
    const auto endOf = [this](std::size_t number, StereoBlock lastOfGroup, bool isAnythingInIt) {
        return groups[number].effects.end(lastOfGroup, isAnythingInIt);
    };
    return addEnds(last, isAnything, lastOfGroups, volumes, endOf);
}

bool GroupEffects::leaveSong(
    StereoBlock last, bool isAnything, const GroupBlocks& lastOfGroups, const Gains& volumes, float gain)
{
    const auto endOf = [&](std::size_t number, StereoBlock lastOfGroup, bool isAnythingInIt) {
        return groups[number].effects.leaveSong(lastOfGroup, isAnythingInIt, volumes[number] * gain);
    };
    isAnything = addEnds(last, isAnything, lastOfGroups, volumes, endOf);
    others.leaveSong(othersOfSongBefore, gain);
    for (std::size_t number = 0; number < groups.size(); ++number) {
        Group& group = groups[number];
        group.waitingForRack.leaveSong(group.waitingForRackOfSongBefore, volumes[number] * gain);
        group.waiting.leaveSong(group.waitingOfSongBefore, gain);
    }
    isUsedBySongBefore = std::exchange(isUsed, false);
    return isAnything;
}

/// Without any effects, the use ends here and not as soon as the last one is silent. That depends on the size of the
/// blocks, and adding the tracks in another order changes their last digits.
void GroupEffects::startAfresh(const std::array<bool, rowCount>& ringBefore)
{
    const bool isAnythingLeft = others.isInUse() || std::ranges::any_of(groups, [](const Group& group) {
        return !group.waitingForRack.isAtRest() || !group.effects.isAtRest() || !group.waiting.isAtRest();
    });
    isUsed = isUsed && (isWanted || isAnythingLeft);
    for (std::size_t number = 0; number < groups.size(); ++number)
        groups[number].effects.startAfresh(ringBefore[number]);
}

bool GroupEffects::goesBySteps() const
{
    return std::ranges::any_of(groups, [](const Group& group) { return group.effects.goesBySteps(); });
}

bool GroupEffects::isRinging() const
{
    return others.hasMore() || std::ranges::any_of(groups, [](const Group& group) {
        return group.isRinging() || group.waiting.hasMore();
    });
}

bool GroupEffects::isSilent() const
{
    return !isRinging() && !othersOfSongBefore.hasMore() && std::ranges::all_of(groups, [](const Group& group) {
        return group.effects.isSilent() && !group.waitingForRackOfSongBefore.hasMore()
            && !group.waitingOfSongBefore.hasMore();
    });
}

bool GroupEffects::isAtRest() const
{
    return others.isAtRest() && !othersOfSongBefore.hasMore() && std::ranges::all_of(groups, [](const Group& group) {
        return group.waitingForRack.isAtRest() && !group.waitingForRackOfSongBefore.hasMore()
            && group.effects.isAtRest() && group.waiting.isAtRest() && !group.waitingOfSongBefore.hasMore();
    });
}

} // namespace iconsequence
