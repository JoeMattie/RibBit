#include "synth/mix/WatchedCompressors.h"

#include <algorithm>

namespace iconsequence {

static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<bool>::is_always_lock_free);

void WatchedCompressors::watch(bool areOnScreen)
{
    if (areOnScreen == areWatched())
        return;
    clear();
    onScreen.store(areOnScreen, std::memory_order_relaxed);
}

SquashOfPlaces WatchedCompressors::take()
{
    SquashOfPlaces result{};
    if (areWatched())
        std::ranges::transform(places, result.begin(), [](Place& place) {
            const float most = place.most.exchange(0, std::memory_order_relaxed);
            return std::max(most, place.last.load(std::memory_order_relaxed));
        });
    return result;
}

void WatchedCompressors::show(std::size_t place, const Squash& squash)
{
    Place& shown = places[place];
    // When take() comes in between, a value counts for one picture more. Nobody sees that.
    shown.most.store(std::max(shown.most.load(std::memory_order_relaxed), squash.most), std::memory_order_relaxed);
    shown.last.store(squash.last, std::memory_order_relaxed);
}

void WatchedCompressors::clear()
{
    for (Place& place : places) {
        place.most.store(0, std::memory_order_relaxed);
        place.last.store(0, std::memory_order_relaxed);
    }
}

} // namespace iconsequence
