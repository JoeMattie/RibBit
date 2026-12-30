#include "synth/mix/EffectWays.h"

#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <span>
#include <variant>

namespace iconsequence {

EffectWays::EffectWays(int mostFramesToUse, int endFrames)
    : mostFrames(mostFramesToUse)
    , ways(effectPlaceCount)
    , ends(goalCount)
    , ending(2 * static_cast<std::size_t>(endFrames))
    , sounds(2 * static_cast<std::size_t>(effectPlaceCount) * static_cast<std::size_t>(mostFrames))
{
    for (Leftovers& end : ends)
        end.prepare(endFrames);
}

std::size_t EffectWays::indexOf(const EffectGoal& goal)
{
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return firstGroup + static_cast<std::size_t>(group->group);
    const auto place = placeOf(goal);
    return place ? static_cast<std::size_t>(*place) : master;
}

/// How much of the sound takes each way, once it is there.
std::array<float, EffectWays::goalCount> EffectWays::openWays(const EffectGoal& goal, const Groups& mutedGroups)
{
    std::array<float, goalCount> open{};
    const std::size_t index = indexOf(goal);
    open[index] = index >= firstGroup && mutedGroups[index - firstGroup] ? 0.0f : 1.0f;
    return open;
}

void EffectWays::jumpTo(const EffectGoals& goals, const Groups& mutedGroups)
{
    for (std::size_t place = 0; place < ways.size(); ++place) {
        const auto open = openWays(goals[place], mutedGroups);
        for (std::size_t way = 0; way < goalCount; ++way)
            ways[place][way].jumpTo(open[way]);
    }
}

int EffectWays::follow(
    const EffectGoals& goals, const Groups& mutedGroups, const Places& silentEffects, int moveFrames)
{
    bool arrived = false;
    do {
        arrived = false;
        for (std::size_t place = 0; place < ways.size(); ++place) {
            const auto open = openWays(goals[place], mutedGroups);
            if (std::ranges::equal(ways[place], open, {}, &SmoothGain::target))
                continue;
            const std::size_t goal = indexOf(goals[place]);
            if (goal < effectPlaceCount && !goesTo(place, goal) && leadsTo(goal, place))
                continue;
            for (std::size_t way = 0; way < goalCount; ++way)
                ways[place][way].moveTo(open[way], moveFrames);
            if (isQuiet(place, silentEffects)) {
                std::ranges::for_each(ways[place], &SmoothGain::arrive);
                arrived = true;
            }
        }
    } while (arrived);
    return framesToNextChange();
}

/// Until a way has arrived, or an end that goes into a place has run out.
int EffectWays::framesToNextChange() const
{
    int fewest = mostFrames;
    const auto lookAt = [&](int framesLeft) {
        if (framesLeft > 0)
            fewest = std::min(fewest, framesLeft);
    };
    for (std::size_t place = 0; place < ways.size(); ++place) {
        lookAt(ends[place].frames());
        for (const SmoothGain& way : ways[place])
            lookAt(way.framesToGo());
    }
    return fewest;
}

/// Goes along all open ways, which are never a circle.
bool EffectWays::leadsTo(std::size_t from, std::size_t to) const
{
    if (from == to)
        return true;
    for (std::size_t next = 0; next < ways.size(); ++next)
        if (goesTo(from, next) && leadsTo(next, to))
            return true;
    return false;
}

/// Whether nothing comes out of this place, neither from its effect nor from others before it.
bool EffectWays::isQuiet(std::size_t place, const Places& silentEffects) const
{
    return silentEffects[place] && isQuietBefore(place, silentEffects);
}

bool EffectWays::isQuietBefore(std::size_t place, const Places& silentEffects) const
{
    if (!ends[place].isEmpty())
        return false;
    for (std::size_t from = 0; from < ways.size(); ++from)
        if (goesTo(from, place) && !isQuiet(from, silentEffects))
            return false;
    return true;
}

bool EffectWays::goesToGroup(std::size_t group) const
{
    const std::size_t way = firstGroup + group;
    return !ends[way].isEmpty() || std::ranges::any_of(ways, [&](const Ways& from) { return isOpen(from[way]); });
}

bool EffectWays::ringsIntoGroup(std::size_t group, const Places& silentEffects) const
{
    const std::size_t way = firstGroup + group;
    for (std::size_t place = 0; place < ways.size(); ++place)
        if (goesTo(place, way) && !isQuiet(place, silentEffects))
            return true;
    return !ends[way].isEmpty();
}

bool EffectWays::hasOthers(std::size_t place) const
{
    return !ends[place].isEmpty() || std::ranges::any_of(ways, [&](const Ways& from) { return isOpen(from[place]); });
}

StereoBlock EffectWays::passing(std::size_t place)
{
    const auto most = static_cast<std::size_t>(mostFrames);
    const auto ofPlace = std::span(sounds).subspan(2 * place * most, 2 * most);
    return StereoBlock{ofPlace.first(most), ofPlace.last(most)}.part(0, frames);
}

void EffectWays::begin(int framesOfBlock, const Places& change)
{
    frames = framesOfBlock;
    for (std::size_t place = 0; place < ways.size(); ++place) {
        getsOthers[place] = hasOthers(place);
        const SmoothGain& toMaster = ways[place][master];
        passesOn[place] = getsOthers[place] || change[place] || !toMaster.isStill() || toMaster.now() < 1;
        if (!passesOn[place])
            continue;
        passing(place).clear();
        ends[place].addTo(passing(place));
    }
}

std::array<std::size_t, effectPlaceCount> EffectWays::order() const
{
    std::array<std::size_t, effectPlaceCount> order{};
    Places isDone{};
    for (std::size_t& next : order) {
        const auto isReady = [&](std::size_t place) {
            for (std::size_t from = 0; from < ways.size(); ++from)
                if (!isDone[from] && goesTo(from, place))
                    return false;
            return !isDone[place];
        };
        while (!isReady(next)) // One always is, because no ways are a circle.
            ++next;
        isDone[next] = true;
    }
    return order;
}

std::optional<StereoBlock> EffectWays::others(std::size_t place)
{
    return getsOthers[place] ? std::optional(passing(place)) : std::nullopt;
}

StereoBlock EffectWays::soundOf(std::size_t place, StereoBlock out)
{
    return passesOn[place] ? passing(place) : out;
}

void EffectWays::sendOn(std::size_t place, StereoBlock out, const GroupBlocks& groups)
{
    if (!passesOn[place])
        return;
    const StereoBlock sound = passing(place);
    for (std::size_t way = 0; way < goalCount; ++way) {
        SmoothGain& gain = ways[place][way];
        if (!isOpen(gain))
            continue;
        const StereoBlock goal = way == master ? out : way < master ? passing(way) : groups[way - firstGroup];
        if (gain.isStill()) {
            add(goal, sound, gain.now());
            continue;
        }
        for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
            const float now = gain.next();
            goal.left[frame] += now * sound.left[frame];
            goal.right[frame] += now * sound.right[frame];
        }
    }
}

void EffectWays::addEndsTo(StereoBlock out, const GroupBlocks& groups)
{
    ends[master].addTo(out);
    for (std::size_t group = 0; group < groups.size(); ++group)
        ends[firstGroup + group].addTo(groups[group]);
}

void EffectWays::end(std::size_t place, StereoBlock last)
{
    for (std::size_t way = 0; way < goalCount; ++way)
        if (const float share = ways[place][way].now(); share > 0)
            add(ends[way].roomForAnother(), last, share);
}

void EffectWays::takeEnds(StereoBlock last, const GroupBlocks& lastOfGroups, const Places& goesOn)
{
    const std::span<float> both(ending);
    const StereoBlock goingIn{both.first(both.size() / 2), both.last(both.size() / 2)};
    for (const std::size_t place : order()) {
        if (ends[place].isEmpty() || goesOn[place])
            continue;
        goingIn.clear();
        ends[place].addTo(goingIn);
        end(place, goingIn);
    }
    addEndsTo(last, lastOfGroups);
}

bool EffectWays::hasEnds() const
{
    return !std::ranges::all_of(ends, &Leftovers::isEmpty);
}

} // namespace iconsequence
