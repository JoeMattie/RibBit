#include "synth/mix/RecentLevels.h"

#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {

constexpr int mostFrames = 8;
constexpr int mostFramesLate = 10;
constexpr std::size_t track = 6;

struct Listener {
    struct Both {
        std::vector<float> left;
        std::vector<float> right;
        friend bool operator==(const Both&, const Both&) = default;
    };

    /// The next block, in which the track falls on the left and rises on the right. What it was so many frames before.
    Both hear(int first, int frames, int framesLate, bool isWanted = true)
    {
        const TrackBlocks tracks = buffers.blocks(frames);
        for (int frame = 0; frame < frames; ++frame) {
            tracks[track].left[static_cast<std::size_t>(frame)] = -static_cast<float>(first + frame);
            tracks[track].right[static_cast<std::size_t>(frame)] = static_cast<float>(first + frame) * 0.5f;
        }
        RecentLevels::Wanted wanted{};
        wanted[track] = isWanted;
        const std::size_t before = allocationsOnThisThread();
        const Sidechains sidechains{levels.listenTo(tracks, wanted)};
        const auto heard = sidechains.later(framesLate).soundOf(track, static_cast<std::size_t>(frames));
        CHECK(allocationsOnThisThread() == before);
        return {{heard.left.begin(), heard.left.end()}, {heard.right.begin(), heard.right.end()}};
    }

    TrackBuffers buffers{mostFrames};
    RecentLevels levels{mostFrames, mostFramesLate};
};

} // namespace

TEST_CASE("the stereo sound of a track comes as late as it is wanted, over blocks of any size, and out of silence")
{
    Listener listener;
    CHECK(listener.hear(1, 4, 0) == Listener::Both{{-1, -2, -3, -4}, {0.5f, 1, 1.5f, 2}});
    CHECK(listener.hear(5, 3, 2) == Listener::Both{{-3, -4, -5}, {1.5f, 2, 2.5f}});
    CHECK(listener.hear(8, 8, 10)
        == Listener::Both{{0, 0, 0, -1, -2, -3, -4, -5}, {0, 0, 0, 0.5f, 1, 1.5f, 2, 2.5f}});
    CHECK(listener.hear(16, 1, 1) == Listener::Both{{-15}, {7.5f}});

    SUBCASE("after a new start") { listener.levels.forget(); }
    SUBCASE("after a time in which nothing listened") { CHECK(listener.hear(17, 5, 0, false).left.empty()); }
    CHECK(listener.hear(30, 4, 2) == Listener::Both{{0, 0, -30, -31}, {0, 0, 15, 15.5f}});
}
