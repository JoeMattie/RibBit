#include "synth/mix/WatchedRounds.h"

#include <algorithm>
#include <cmath>
#include <variant>

namespace iconsequence {

static_assert(std::atomic<float>::is_always_lock_free && std::atomic<std::uint32_t>::is_always_lock_free);

WatchedRound::Seen WatchedRound::look() const
{
    Seen seen;
    std::ranges::transform(loudness, seen.loudness.begin(),
        [](const std::atomic<float>& there) { return there.load(std::memory_order_relaxed); });
    if (const float share = shareNow.load(std::memory_order_relaxed); share != nowhere)
        seen.share = share;
    seen.seconds = secondsOfRound.load(std::memory_order_relaxed);
    seen.hits = hits.load(std::memory_order_relaxed);
    return seen;
}

void WatchedRound::show(double share, double seconds, float loudnessThere)
{
    const auto inRound = static_cast<float>(share - std::floor(share));
    const int point = std::clamp(static_cast<int>(inRound * pointCount), 0, pointCount - 1);
    std::atomic<float>& there = loudness[static_cast<std::size_t>(point)];
    const float before = point == lastPoint ? there.load(std::memory_order_relaxed) : 0;
    there.store(std::max(before, loudnessThere), std::memory_order_relaxed);
    shareNow.store(inRound, std::memory_order_relaxed);
    secondsOfRound.store(static_cast<float>(seconds), std::memory_order_relaxed);
    lastPoint = point;
    isEmpty = false;
}

void WatchedRound::standStill()
{
    shareNow.store(nowhere, std::memory_order_relaxed);
    lastPoint = -1;
}

void WatchedRound::hit()
{
    hits.fetch_add(1, std::memory_order_relaxed);
    isEmpty = false;
}

void WatchedRound::clear()
{
    if (isEmpty)
        return;
    standStill();
    secondsOfRound.store(0, std::memory_order_relaxed);
    hits.store(0, std::memory_order_relaxed);
    for (std::atomic<float>& there : loudness)
        there.store(0, std::memory_order_relaxed);
    isEmpty = true;
}

void WatchedRounds::clear()
{
    for (WatchedRound& place : places)
        place.clear();
}

WatchedRound* roundToShow(WatchedRounds* watched, std::size_t place, const HeardEffect& effect)
{
    if (watched == nullptr)
        return nullptr;
    WatchedRound& round = watched->at(place);
    if (std::holds_alternative<HeardPumper>(effect))
        return watched->areWatched() ? &round : nullptr;
    round.clear();
    return nullptr;
}

} // namespace iconsequence
