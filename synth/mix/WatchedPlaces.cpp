#include "synth/mix/WatchedPlaces.h"

#include <algorithm>

namespace iconsequence {

static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<bool>::is_always_lock_free);
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
static_assert(std::atomic<std::int32_t>::is_always_lock_free);

void WatchedPlaces::watch(bool areOnScreen)
{
    if (areOnScreen == areWatched())
        return;
    clear();
    onScreen.store(areOnScreen, std::memory_order_relaxed);
}

std::array<float, allEffectPlaceCount> WatchedPlaces::take()
{
    std::array<float, allEffectPlaceCount> result{};
    if (areWatched())
        std::ranges::transform(places, result.begin(), [](Place& place) {
            const float most = place.most.exchange(0, std::memory_order_relaxed);
            return std::max(most, place.last.load(std::memory_order_relaxed));
        });
    return result;
}

std::array<float, allEffectPlaceCount> WatchedPlaces::look() const
{
    std::array<float, allEffectPlaceCount> result{};
    if (areWatched())
        std::ranges::transform(places, result.begin(),
            [](const Place& place) { return place.last.load(std::memory_order_relaxed); });
    return result;
}

void WatchedPlaces::show(std::size_t place, float mostOfBlock, float lastOfBlock)
{
    Place& shown = places[place];
    // When take() comes in between, a value counts for one picture more. Nobody sees that.
    shown.most.store(std::max(shown.most.load(std::memory_order_relaxed), mostOfBlock), std::memory_order_relaxed);
    shown.last.store(lastOfBlock, std::memory_order_relaxed);
}

void WatchedPlaces::clear()
{
    for (Place& place : places) {
        place.most.store(0, std::memory_order_relaxed);
        place.last.store(0, std::memory_order_relaxed);
    }
}

void WatchedDelays::watch(bool areOnScreen)
{
    left.watch(areOnScreen);
    right.watch(areOnScreen);
    heldBack.watch(areOnScreen);
}

void WatchedDelays::show(std::size_t place, LoudnessOfSides loudestOfBlock, float heldBackNow)
{
    left.show(place, loudestOfBlock.left, loudestOfBlock.left);
    right.show(place, loudestOfBlock.right, loudestOfBlock.right);
    heldBack.show(place, heldBackNow, heldBackNow);
}

void WatchedDelays::clear()
{
    left.clear();
    right.clear();
    heldBack.clear();
}

void WatchedEqs::watch(bool areOnScreen)
{
    for (WatchedPlaces& band : bands)
        band.watch(areOnScreen);
}

EqReactionsOfPlaces WatchedEqs::take()
{
    EqReactionsOfPlaces result{};
    if (!areWatched())
        return result;
    for (std::size_t band = 0; band < bands.size(); ++band) {
        const auto taken = bands[band].take();
        for (std::size_t place = 0; place < result.size(); ++place)
            result[place][band] = taken[place];
    }
    return result;
}

void WatchedEqs::show(std::size_t place, const EqReaction& reaction)
{
    for (std::size_t band = 0; band < bands.size(); ++band)
        bands[band].show(place, reaction.most[band], reaction.last[band]);
}

void WatchedEqs::clear()
{
    for (WatchedPlaces& band : bands)
        band.clear();
}

WatchedLufs::WatchedLufs()
{
    clear();
}

void WatchedLufs::watch(bool areOnScreen)
{
    if (areOnScreen == areWatched())
        return;
    clear();
    onScreen.store(areOnScreen, std::memory_order_relaxed);
}

void WatchedBumperHits::watch(bool areOnScreen)
{
    if (areOnScreen == areWatched())
        return;
    clear();
    onScreen.store(areOnScreen, std::memory_order_relaxed);
}

LufsOfPlaces WatchedLufs::look() const
{
    LufsOfPlaces result;
    result.fill(lufsSilent);
    if (areWatched())
        std::ranges::transform(places, result.begin(),
            [](const std::atomic<float>& place) { return place.load(std::memory_order_relaxed); });
    return result;
}

void WatchedLufs::show(std::size_t place, float lufs)
{
    places[place].store(lufs, std::memory_order_relaxed);
}

void WatchedLufs::clear()
{
    for (std::atomic<float>& place : places)
        place.store(lufsSilent, std::memory_order_relaxed);
}

static_assert(std::atomic<BallPosition>::is_always_lock_free);

BumperHitsOfPlaces WatchedBumperHits::look() const
{
    BumperHitsOfPlaces result{};
    if (!areWatched())
        return result;
    for (std::size_t i = 0; i < places.size(); ++i) {
        const auto read = [](const auto& value) { return value.load(std::memory_order_relaxed); };
        std::ranges::transform(places[i].balls, result[i].balls.begin(), read);
        std::ranges::transform(places[i].hits, result[i].hits.begin(), read);
    }
    return result;
}

void WatchedBumperHits::show(std::size_t place, const PinballFrame& frame)
{
    auto& seen = places[place];
    for (std::size_t i = 0; i < frame.balls.size(); ++i)
        seen.balls[i].store(frame.balls[i], std::memory_order_relaxed);
    for (std::size_t i = 0; i < frame.hits.size(); ++i)
        seen.hits[i].store(frame.hits[i], std::memory_order_relaxed);
}

void WatchedBumperHits::clear()
{
    for (std::size_t i = 0; i < places.size(); ++i)
        show(i, {});
}

WatchedTremoloSteps::WatchedTremoloSteps()
{
    clear();
}

void WatchedTremoloSteps::watch(bool areOnScreen)
{
    if (areOnScreen == areWatched())
        return;
    clear();
    onScreen.store(areOnScreen, std::memory_order_relaxed);
}

TremoloStepsOfPlaces WatchedTremoloSteps::look() const
{
    TremoloStepsOfPlaces result;
    result.fill(tremoloStepInactive);
    if (areWatched())
        std::ranges::transform(places, result.begin(),
            [](const std::atomic<std::int32_t>& place) { return place.load(std::memory_order_relaxed); });
    return result;
}

void WatchedTremoloSteps::show(std::size_t place, std::int32_t step)
{
    places[place].store(step, std::memory_order_relaxed);
}

void WatchedTremoloSteps::clear()
{
    for (std::atomic<std::int32_t>& place : places)
        place.store(tremoloStepInactive, std::memory_order_relaxed);
}

} // namespace iconsequence
