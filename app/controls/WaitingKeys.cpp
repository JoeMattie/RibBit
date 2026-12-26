#include "WaitingKeys.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace iconsequence {

bool WaitingKeys::press(const Key& key, Time when, bool areOthersHeld)
{
    const bool isTogether = isTogetherWithLast(when);
    lastPress = when;
    if (!areOthersHeld || (waiting.empty() && isTogether))
        return false;
    waiting.push_back({.key = key, .cameAt = when, .isFirstOfGroup = !isTogether});
    return true;
}

WaitingKeys::Answer WaitingKeys::letGo(Press press, Time when)
{
    const auto isOwn = [press](const auto& one) { return one.key.press == press; };
    if (const auto own = std::ranges::find_if(waiting, isOwn); own != waiting.end())
        own->key.isDown = false; // Before it can settle, or it would sound on.
    Answer answer{.sameChord = takeSettled(when)};
    const auto own = std::ranges::find_if(waiting, isOwn);
    const auto next = own != waiting.end() ? endOfGroup(own) : waiting.begin();
    const auto isDown = [](const auto& one) { return one.key.isDown; };
    if (std::any_of(next, waiting.end(), isDown)) {
        const auto before = takeUntil(next);
        answer.sameChord.insert(answer.sameChord.end(), before.begin(), before.end());
        answer.next = takeUntil(endOfGroup(waiting.begin()));
        return answer;
    }
    // Keys that were only tapped while others are held belong to them.
    while (!waiting.empty()) {
        const auto end = endOfGroup(waiting.begin());
        if (std::any_of(waiting.begin(), end, isDown))
            break;
        const auto tapped = takeUntil(end);
        answer.sameChord.insert(answer.sameChord.end(), tapped.begin(), tapped.end());
    }
    return answer;
}

WaitingKeys::Answer WaitingKeys::takeAllBefore(Time nextKey)
{
    auto lastGroup = waiting.end();
    if (isTogetherWithLast(nextKey))
        for (auto place = waiting.begin(); place != waiting.end(); ++place)
            if (place->isFirstOfGroup)
                lastGroup = place;
    auto older = takeUntil(lastGroup);
    return {.sameChord = std::move(older), .next = takeAll()};
}

WaitingKeys::Keys WaitingKeys::takeSettled(Time now)
{
    auto end = waiting.begin();
    while (end != waiting.end() && now - end->cameAt > longestOverlap)
        end = endOfGroup(end);
    return takeUntil(end);
}

WaitingKeys::Keys WaitingKeys::takeAll()
{
    return takeUntil(waiting.end());
}

void WaitingKeys::giveTracks(const std::function<bool(const Key&)>& give)
{
    for (auto& one : waiting)
        one.key.hasTrack = one.key.hasTrack || give(one.key);
}

bool WaitingKeys::contains(Press press) const
{
    return std::ranges::any_of(waiting, [press](const auto& one) { return one.key.press == press; });
}

Press WaitingKeys::keyWith(Pitch pitch) const
{
    const auto found = std::ranges::find(waiting, pitch, [](const auto& one) { return one.key.note.pitch; });
    return found != waiting.end() ? found->key.press : Press::none;
}

std::vector<Pitch> WaitingKeys::pitches() const
{
    std::vector<Pitch> all;
    for (const auto& one : waiting)
        if (one.key.hasTrack && std::ranges::find(all, one.key.note.pitch) == all.end())
            all.push_back(one.key.note.pitch);
    return all;
}

bool WaitingKeys::isWholeHeld() const
{
    return std::ranges::all_of(pitches(), [this](Pitch pitch) {
        return std::ranges::any_of(waiting,
                                   [pitch](const auto& one) { return one.key.isDown && one.key.note.pitch == pitch; });
    });
}

bool WaitingKeys::isTogetherWithLast(Time when) const
{
    return lastPress && when - *lastPress <= longestBetweenKeys;
}

WaitingKeys::Place WaitingKeys::endOfGroup(Place inGroup)
{
    return std::find_if(std::next(inGroup), waiting.end(), [](const auto& one) { return one.isFirstOfGroup; });
}

WaitingKeys::Keys WaitingKeys::takeUntil(Place end)
{
    Keys taken;
    std::transform(waiting.begin(), end, std::back_inserter(taken), [](const auto& one) { return one.key; });
    waiting.erase(waiting.begin(), end);
    return taken;
}

} // namespace iconsequence
