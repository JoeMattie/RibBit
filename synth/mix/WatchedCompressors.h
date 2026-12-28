#pragma once

#include "core/model/Effects.h"

#include <array>
#include <atomic>
#include <cstddef>

namespace iconsequence {

/// How many decibels a compressor takes away. Its Gain does not count.
struct Squash {
    float most = 0; ///< While a block went through.
    float last = 0; ///< At its end.
};

/// For each place of the rack, how many decibels go away there. Never below 0, and 0 where no compressor is at work.
using SquashOfPlaces = std::array<float, effectPlaceCount>;

/// How much each compressor of the rack squashes at this moment. It is for a picture, so the sound thread writes on
/// without a look at who reads.
class WatchedCompressors {
public:
    /// Whether they are on screen from now on. It begins without any squashing. Screen's thread.
    void watch(bool areOnScreen);
    /// While they are not, all this costs the sound thread one look at one number in each block. Any thread.
    bool areWatched() const { return onScreen.load(std::memory_order_relaxed); }

    /// The most in each place since the last call. When no new sound was worked out since then, the last one still
    /// counts, because the squashing goes on. Screen's thread.
    SquashOfPlaces take();

    /// What a block did in one place. Sound thread, like clear().
    void show(std::size_t place, const Squash& squash);
    void clear();

private:
    struct Place {
        std::atomic<float> most{0}; ///< Since take().
        std::atomic<float> last{0};
    };

    std::array<Place, effectPlaceCount> places;
    std::atomic<bool> onScreen{false};
};

} // namespace iconsequence
