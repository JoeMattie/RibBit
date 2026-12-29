#include "mixer/SentHistory.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::SentHistory;

namespace {
using Pieces = std::vector<SentPiece>;

constexpr float usualStep = 0.125f; // In seconds, at 120 beats per minute.

Pieces loud(int count, float stepSeconds = usualStep)
{
    return Pieces(static_cast<size_t>(count), {.left = 0.5f, .right = 0.25f, .stepSeconds = stepSeconds});
}

Pieces silent(int count, float stepSeconds = usualStep)
{
    return Pieces(static_cast<size_t>(count), {.stepSeconds = stepSeconds});
}

/// Time goes by for it, with ten pieces in 50 ms.
struct Running {
    explicit Running(SentHistory::Unit unit = SentHistory::Unit::step) : history(unit)
    {
        history.update({}, now, 0, stepOfSong);
    }
    void hear(const Pieces& pieces)
    {
        for (size_t begin = 0; begin < pieces.size(); begin += 10) {
            const auto first = pieces.begin() + static_cast<std::ptrdiff_t>(begin);
            now += 50ms;
            history.update(Pieces(first, first + 10), now, 0, stepOfSong);
        }
    }
    /// Without any sound from the engine. Returns whether something still moved in the last one.
    bool rest(std::chrono::milliseconds time)
    {
        bool hasMoved = false;
        for (const auto end = now + time; now < end;) {
            now += 50ms;
            hasMoved = history.update({}, now, 0, stepOfSong);
        }
        return hasMoved;
    }

    bool isLoud(float stepsAgo) const { return history.at(stepsAgo).left > 0; }

    SentHistory history;
    SentHistory::Clock::time_point now{};
    double stepOfSong = 0.25;
};
} // namespace

TEST_CASE("a sound goes away from its place as fast as the steps go by, and slower when a step gets longer")
{
    for (const float step : {60.0f / 280 / 4, usualStep, 0.25f, 0.75f}) {
        CAPTURE(step);
        Running running;
        running.hear(silent(100, step));
        running.hear(loud(20, step));
        running.hear(silent(100, step));
        const float end = 0.5f / step, begin = 0.6f / step; // It ended half a second ago.
        CHECK(running.isLoud((begin + end) / 2));
        CHECK_FALSE(running.isLoud(end - 0.15f));
        CHECK_FALSE(running.isLoud(begin + 0.15f));
    }
    Running running;
    running.hear(silent(20));
    running.hear(loud(10));
    running.hear(silent(50));        // Two steps,
    running.hear(silent(50, 0.25f)); // and one more at half speed.
    CHECK(running.isLoud(3.2f));
    CHECK_FALSE(running.isLoud(2.8f));
    CHECK_FALSE(running.isLoud(3.6f));
}

TEST_CASE("each part of a step has a sound that goes on, at the slowest and at the fastest tempo")
{
    for (const float step : {60.0f / 280 / 4, 0.75f}) {
        CAPTURE(step);
        Running running;
        running.hear(loud(400, step)); // Two seconds.
        const auto& parts = running.history.parts();
        const auto isSilent = [](const auto& part) { return part.left < 0.5f || part.right < 0.25f; };
        const auto first = std::ranges::find_if(parts, isSilent);
        const auto parted = static_cast<double>(first - parts.begin()) / SentHistory::partsInStep;
        CHECK(parted == doctest::Approx(std::min(34.0, 2 / static_cast<double>(step))).epsilon(0.03));
    }
}

TEST_CASE("the left and the right side of the sound stay apart")
{
    Running running;
    running.hear(loud(20));
    CHECK(running.history.at(0.2f).left == 0.5f);
    CHECK(running.history.at(0.2f).right == 0.25f);
}

TEST_CASE("after the last sound of the engine it goes on with the steps of the song, until the picture is empty")
{
    Running running;
    running.hear(loud(40, 0.25f));
    CHECK(running.rest(2s));
    CHECK(running.isLoud(8.2f));
    CHECK_FALSE(running.isLoud(6.5f));
    CHECK_FALSE(running.rest(10s)); // 34 steps are over then.
    CHECK_FALSE(running.isLoud(34));
}

TEST_CASE("while no sound comes, another tempo of the song counts at once")
{
    Running running;
    running.hear(loud(40)); // Not quite two steps.
    CHECK(running.rest(1s));
    running.stepOfSong = 0.0625;
    CHECK(running.rest(1s));
    CHECK(running.isLoud(20.6f));
    CHECK_FALSE(running.isLoud(18.5f));
    CHECK_FALSE(running.isLoud(22.5f));
}

TEST_CASE("for another delay the picture of the sound begins empty")
{
    Running running;
    running.hear(loud(100));
    REQUIRE(running.isLoud(1));
    running.history.clear();
    CHECK_FALSE(running.isLoud(1));
    CHECK_FALSE(running.rest(200ms));
}

TEST_CASE("counted in seconds, a sound goes away as fast as time goes by, whatever the tempo is")
{
    Running running{SentHistory::Unit::second};
    running.hear(loud(20, 0.75f));
    running.hear(silent(200, 0.0625f));
    running.stepOfSong = 0.5;
    running.rest(4s);
    CHECK(running.isLoud(4.98f)); // At most a tenth of a second is lost while the sound could only be late.
    CHECK_FALSE(running.isLoud(4.85f));
    CHECK_FALSE(running.isLoud(5.15f));
    CHECK_FALSE(running.history.isSilent());
    running.rest(3s);
    CHECK(running.history.isSilent());
}

TEST_CASE("the loudest sound in a stretch of time counts, and between two parts the loudness has no steps")
{
    Running running{SentHistory::Unit::second};
    running.hear(silent(100));
    Pieces one(10);
    one[4] = {.left = 0.8f, .right = 0.4f};
    running.hear(one);
    running.hear(silent(100));
    const auto& history = running.history;
    CHECK(history.loudestBetween(0.4f, 0.6f).left == 0.8f);
    CHECK(history.loudestBetween(0.4f, 0.6f).right == 0.4f);
    CHECK(history.loudestBetween(0.4f, 0.5f).left == 0);
    CHECK(history.loudestBetween(0.56f, 0.7f).left == 0);
    float mostApart = 0, before = 0;
    for (int tenths = 5000; tenths < 5600; ++tenths) { // Of a millisecond.
        const auto time = static_cast<float>(tenths) / 10000;
        const auto now = history.loudestBetween(time, time).left;
        mostApart = std::max(mostApart, std::abs(now - before));
        before = now;
    }
    CHECK(mostApart > 0);
    CHECK(mostApart < 0.02f); // A part takes 50 of them.
}
