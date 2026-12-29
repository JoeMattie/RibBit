#include "synth/mix/RecentLevels.h"

#include "synth/mix/Headroom.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {

constexpr int mostFrames = 8;
constexpr int mostFramesLate = 10;
constexpr std::size_t track = 6;

struct Listener {
    /// The next block, in which the track rises from `first` by 1 in each frame. What it was so many frames before.
    std::vector<float> hear(int first, int frames, int framesLate, bool isWanted = true)
    {
        const TrackBlocks tracks = buffers.blocks(frames);
        for (int frame = 0; frame < frames; ++frame) {
            tracks[track].left[static_cast<std::size_t>(frame)] = -fullLevel * static_cast<float>(first + frame);
            tracks[track].right[static_cast<std::size_t>(frame)] = 0;
        }
        RecentLevels::Wanted wanted{};
        wanted[track] = isWanted;
        const std::size_t before = allocationsOnThisThread();
        const Sidechains sidechains{levels.listenTo(tracks, wanted)};
        const auto heard = sidechains.later(framesLate).levelsOf(track, static_cast<std::size_t>(frames));
        CHECK(allocationsOnThisThread() == before);
        return {heard.begin(), heard.end()};
    }

    TrackBuffers buffers{mostFrames};
    RecentLevels levels{mostFrames, mostFramesLate};
};

} // namespace

TEST_CASE("the level of a track comes as late as it is wanted, over blocks of any size, and out of silence")
{
    Listener listener;
    CHECK(listener.hear(1, 4, 0) == std::vector<float>{1, 2, 3, 4});
    CHECK(listener.hear(5, 3, 2) == std::vector<float>{3, 4, 5});
    CHECK(listener.hear(8, 8, 10) == std::vector<float>{0, 0, 0, 1, 2, 3, 4, 5});
    CHECK(listener.hear(16, 1, 1) == std::vector<float>{15});

    SUBCASE("after a new start") { listener.levels.forget(); }
    SUBCASE("after a time in which nothing listened") { CHECK(listener.hear(17, 5, 0, false).empty()); }
    CHECK(listener.hear(30, 4, 2) == std::vector<float>{0, 0, 30, 31});
}
