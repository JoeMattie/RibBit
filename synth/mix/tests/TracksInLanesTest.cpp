#include "synth/mix/TracksInLanes.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/tests/ThroughTracks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

/// Turns what goes through upside down, and lets it out at once. No other sound is as far from the one that came in.
struct UpsideDown {
    static constexpr std::size_t mostFrames = 32;

    struct Knobs {};
    struct Rates {
        explicit Rates(double) {}
    };
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> amounts{};
    };

    void letThrough(Stretch& stretch, std::span<const Knobs> knobs, const Rates&)
    {
        for (std::size_t frame = 0; frame < knobs.size(); ++frame)
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                stretch.sounds[frame][lane] *= 1 - 2 * stretch.amounts[frame][lane];
    }

    bool isSilent(const Rates&) const
    {
        ++timesAsked;
        return true;
    }

    static inline int timesAsked = 0; ///< All of them together.
};

struct Turner {
    TracksInLanes<UpsideDown> way{usualRate, fullLevel};

    void letThrough(const TrackBlocks& tracks)
    {
        way.letThrough(tracks, [] { return UpsideDown::Knobs{}; });
    }
};

} // namespace

TEST_CASE("an effect that is not late gets the share of each track, and the others keep their samples")
{
    Tracks tracks(1000);
    tracks.fillWithNoise(0.3f);
    const Sound before = tracks.everything();
    Amounts amounts = onlyTrack(0);
    amounts[5] = {0.25f};
    Turner turner;
    run(turner, tracks, [&](int) { turner.way.follow(amounts); });
    const Sound after = tracks.everything();

    for (std::size_t sample = 0; sample < before.size(); ++sample) {
        const std::size_t track = sample / 2000;
        const float wanted = before[sample] * (1 - 2 * amounts[track].now);
        const float mayDiffer = amounts[track].now == 0 ? 0.0f : 1e-6f;
        REQUIRE(std::abs(after[sample] - wanted) <= mayDiffer);
    }
}

TEST_CASE("an effect that is not late comes in and goes out without a click")
{
    float before = 0;
    float afterwards = 0;
    bool isSliding = false;
    SUBCASE("put in") { afterwards = all; }
    SUBCASE("put in while its amount slides") { afterwards = all, isSliding = true; }
    SUBCASE("taken out") { before = all; }
    SUBCASE("half of it") { before = all, afterwards = 0.5f; }

    // A straight way of 20 ms from one end to the other has a small corner where it begins and where it ends.
    constexpr int framesOfMove = 960;
    const Sound sound = tone(Wave::sine, 1, 480, 0, 40);
    const float cornerAllowed = 1.1f * (sharpest(sound) + 2 * fullLevel / static_cast<float>(framesOfMove));
    for (const int when : {4800, 4920, 5040, 5160}) { // At different moments of the wave.
        CAPTURE(when);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        Turner turner;
        const auto follow = [&](int frame) {
            const float amount = frame < when ? before : afterwards;
            Amounts amounts = onlyTrack(0, amount);
            amounts[0].slides = isSliding;
            if (amount == 0)
                turner.way.leave();
            else
                turner.way.follow(amounts);
        };
        run(turner, tracks, follow, 120);
        CHECK(sharpest(tracks.left(0)) < cornerAllowed);

        // And it is there after these 20 ms, not later.
        const float wanted = 1 - 2 * afterwards;
        const auto arrived = static_cast<std::size_t>(when + framesOfMove);
        const std::span<const float> end = tracks.left(0).subspan(arrived);
        const std::span<const float> endBefore = std::span(sound).subspan(arrived);
        CHECK(std::ranges::equal(
            end, endBefore, [&](float now, float then) { return std::abs(now - wanted * then) < 1e-6f; }));
    }
}

TEST_CASE("an effect that no track goes through looks only once at a block, however long it is")
{
    // Every place holds each kind of effect, and nearly all of them wait there unused.
    const auto timesAskedIn = [](int frames) {
        Tracks tracks(frames);
        Turner turner;
        turner.way.leave();
        const int before = UpsideDown::timesAsked;
        turner.letThrough(tracks.blocks());
        return UpsideDown::timesAsked - before;
    };
    CHECK(timesAskedIn(1024) == timesAskedIn(1));
}

TEST_CASE("an effect that is not late makes the same samples in blocks of any size")
{
    const auto inBlocksOf = [](int block) {
        Tracks tracks(2000);
        tracks.fillWithNoise(0.3f);
        Turner turner;
        turner.way.follow(allTracks(0.25f));
        turner.way.follow(allTracks(all));
        run(turner, tracks, [](int) {}, block);
        return tracks.everything();
    };
    const Sound usual = inBlocksOf(480);
    for (const int block : {1, 31, 32, 33, 2000}) {
        CAPTURE(block);
        CHECK(inBlocksOf(block) == usual);
    }
}
