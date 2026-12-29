#include "synth/mix/EffectWays.h"

#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <span>

namespace iconsequence {

EffectWays::EffectWays(int mostFramesToUse, int moveFramesToUse, int endFrames)
    : mostFrames(mostFramesToUse)
    , moveFrames(moveFramesToUse)
    , ways(effectPlaceCount)
    , ends(effectPlaceCount + 1)
    , sounds(2 * static_cast<std::size_t>(effectPlaceCount) * static_cast<std::size_t>(mostFrames))
{
    for (Leftovers& end : ends)
        end.prepare(endFrames);
}

std::size_t EffectWays::indexOf(const EffectGoal& goal)
{
    const auto place = placeOf(goal);
    return place ? static_cast<std::size_t>(*place) : master;
}

void EffectWays::jumpTo(const EffectGoals& goals)
{
    for (std::size_t place = 0; place < ways.size(); ++place)
        for (std::size_t way = 0; way < ways[place].size(); ++way)
            ways[place][way].jumpTo(way == indexOf(goals[place]) ? 1.0f : 0.0f);
}

int EffectWays::follow(const EffectGoals& goals, const Places& silentEffects)
{
    for (std::size_t place = 0; place < ways.size(); ++place) {
        const std::size_t goal = indexOf(goals[place]);
        if (ways[place][goal].target() == 1)
            continue;
        if (goal != master && !goesTo(place, goal) && leadsTo(goal, place))
            continue;
        for (std::size_t way = 0; way < ways[place].size(); ++way)
            ways[place][way].moveTo(way == goal ? 1.0f : 0.0f, moveFrames);
        if (isQuiet(place, silentEffects))
            std::ranges::for_each(ways[place], &SmoothGain::arrive);
    }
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
    if (!silentEffects[place] || !ends[place].isEmpty())
        return false;
    for (std::size_t from = 0; from < ways.size(); ++from)
        if (goesTo(from, place) && !isQuiet(from, silentEffects))
            return false;
    return true;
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

void EffectWays::begin(int framesOfBlock)
{
    frames = framesOfBlock;
    for (std::size_t place = 0; place < ways.size(); ++place) {
        getsOthers[place] = hasOthers(place);
        const SmoothGain& toMaster = ways[place][master];
        passesOn[place] = getsOthers[place] || !toMaster.isStill() || toMaster.now() < 1;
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

void EffectWays::sendOn(std::size_t place, StereoBlock out)
{
    if (!passesOn[place])
        return;
    const StereoBlock sound = passing(place);
    for (std::size_t way = 0; way < ways[place].size(); ++way) {
        SmoothGain& gain = ways[place][way];
        if (!isOpen(gain))
            continue;
        const StereoBlock goal = way == master ? out : passing(way);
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

void EffectWays::end(std::size_t place, StereoBlock last)
{
    for (std::size_t way = 0; way < ways[place].size(); ++way)
        if (const float share = ways[place][way].now(); share > 0)
            add(ends[way].roomForAnother(), last, share);
}

void EffectWays::takeEnds(StereoBlock last)
{
    for (Leftovers& end : ends)
        end.addTo(last);
}

bool EffectWays::hasEnds() const
{
    return !std::ranges::all_of(ends, &Leftovers::isEmpty);
}

} // namespace iconsequence
