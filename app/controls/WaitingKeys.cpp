#include "WaitingKeys.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace iconsequence {

bool WaitingKeys::press(const Key& key, Time when, bool areOthersHeld, bool firstWaits)
{
    const bool isTogether = isTogetherWithLast(when);
    lastPress = when;
    if (areOthersHeld ? waiting.empty() && isTogether : !firstWaits)
        return false;
    waiting.push_back({.key = key,
                       .cameAt = when,
                       .isFirstOfGroup = !areOthersHeld || !isTogether,
                       .followsOthers = areOthersHeld});
    return true;
}

void WaitingKeys::pressTime(Time when)
{
    lastPress = when;
}

WaitingKeys::Answer WaitingKeys::letGo(Press press, Time when)
{
    lift(press); // Before it can settle, or it would sound on.
    Answer answer{.sameChord = takeSettled(when)};
    const auto own = std::ranges::find_if(waiting, [press](const auto& one) { return one.key.press == press; });
    const auto start = own != waiting.end() ? endOfGroup(own) : waiting.begin();
    const auto isDown = [](const auto& one) { return one.key.isDown; };
    auto next = waiting.end();
    for (auto group = start; group != waiting.end();) {
        const auto end = endOfGroup(group);
        if (std::any_of(group, end, isDown)) {
            next = group;
            break;
        }
        group = end;
    }
    if (next != waiting.end()) {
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

std::optional<WaitingKeys::Key> WaitingKeys::take(Press press)
{
    const auto own = std::ranges::find_if(waiting, [press](const auto& one) { return one.key.press == press; });
    if (own == waiting.end())
        return std::nullopt;
    const Key taken = own->key;
    const bool wasFirst = own->isFirstOfGroup;
    const auto next = waiting.erase(own);
    if (wasFirst && next != waiting.end())
        next->isFirstOfGroup = true;
    return taken;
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
    while (end != waiting.end() && isSettled(end, now))
        end = endOfGroup(end);
    return takeUntil(end);
}

bool WaitingKeys::isSettled(Place group, Time now)
{
    return group->followsOthers ? now - group->cameAt > longestOverlap
                                : now - std::prev(endOfGroup(group))->cameAt > longestBetweenKeys;
}

WaitingKeys::Keys WaitingKeys::takeAll()
{
    return takeUntil(waiting.end());
}

void WaitingKeys::lift(Press press)
{
    for (auto& one : waiting)
        if (one.key.press == press)
            one.key.isDown = false;
}

WaitingKeys::Keys WaitingKeys::takeFirst(Time now, bool areOlderHeld)
{
    if (waiting.empty())
        return {};
    const auto first = waiting.begin();
    const auto end = endOfGroup(first);
    const bool isNext = first->followsOthers && !areOlderHeld;
    const bool isAnyDown = std::any_of(first, end, [](const auto& one) { return one.key.isDown; });
    return isNext || !isAnyDown || isSettled(first, now) ? takeUntil(end) : Keys{};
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

bool WaitingKeys::waitsWithoutTrack(Press press) const
{
    return std::ranges::any_of(waiting, [press](const auto& one) {
        return one.key.press == press && !one.key.hasTrack;
    });
}

Press WaitingKeys::keyWith(Pitch pitch) const
{
    const auto found = std::ranges::find_if(waiting, [pitch](const auto& one) {
        return one.key.isDown && one.key.note.pitch == pitch;
    });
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
