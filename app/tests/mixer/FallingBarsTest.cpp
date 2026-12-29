// The bars and dots of the spectrum on the screen of a pumper, by numbers and point by point.

#include "../controls/Rig.h"
#include "mixer/FallingBars.h"
#include "mixer/pedals/SpectrumView.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::FallingBars;
using mixer::HeardTones;
using mixer::PointScreen;

namespace {
HeardTones::Levels tones(std::initializer_list<std::pair<double, float>> hertzAndDecibels)
{
    HeardTones::Levels levels;
    levels.fill(HeardTones::silence);
    for (const auto& [hertz, decibels] : hertzAndDecibels)
        levels[static_cast<size_t>(HeardTones::columnCount * std::log10(hertz / 20) / 3)] = decibels;
    return levels;
}

double middleOf(int bar)
{
    return 40 * std::pow(400, (bar + 0.5) / FallingBars::count);
}

struct Watching {
    const FallingBars::Picture& look(const HeardTones::Levels& levels, std::chrono::milliseconds later = 50ms)
    {
        bars.update(levels, now += later, isLessMovement);
        return bars.picture();
    }
    const FallingBars::Picture& lookFor(std::chrono::milliseconds time, const HeardTones::Levels& levels = tones({}))
    {
        for (const auto end = now + time; now < end;)
            look(levels);
        return bars.picture();
    }

    FallingBars bars;
    FallingBars::Clock::time_point now{};
    bool isLessMovement = false;
};

constexpr int highest = FallingBars::highest;
} // namespace

TEST_CASE("each tone from 40 Hz to 16 kHz stands in its bar of the spectrum, and no other one does")
{
    for (int bar = 0; bar < FallingBars::count; ++bar) {
        CAPTURE(bar);
        FallingBars::Picture expected;
        expected.bars[static_cast<size_t>(bar)] = expected.dots[static_cast<size_t>(bar)] = highest;
        CHECK(Watching{}.look(tones({{middleOf(bar), -20.0f}})) == expected);
    }
    CHECK(Watching{}.look(tones({{30, -20.0f}, {18000, -20.0f}})) == FallingBars::Picture{});
}

TEST_CASE("three decibels are a row of the spectrum, and a quiet track fills the height as well after a few seconds")
{
    const auto two = [](float louder) { return tones({{middleOf(3), louder}, {middleOf(9), louder - 15}}); };
    Watching screen;
    screen.look(two(-10));
    CHECK(screen.bars.picture().bars[3] == highest);
    CHECK(screen.bars.picture().bars[9] == highest - 5);
    screen.look(two(-40), 1s);
    CHECK(screen.bars.picture().bars[3] == highest - 9); // The top has begun to come down.
    screen.look(two(-40), 9s);
    CHECK(screen.bars.picture().bars[3] == highest);
    CHECK(screen.bars.picture().bars[9] == highest - 5);
    // What nobody hears does not fill it, whatever comes.
    CHECK(screen.look(two(-90), 60s).bars[3] == highest - 10);
}

TEST_CASE("a bar of the spectrum jumps up at once and falls evenly, and its dot floats before it falls")
{
    Watching screen;
    const auto loud = tones({{100, -10.0f}});
    constexpr size_t bar = 2;
    screen.look(loud);
    CHECK(screen.bars.picture().bars[bar] == highest);
    CHECK(screen.bars.picture().dots[bar] == highest);

    CHECK(screen.lookFor(500ms).bars[bar] == highest - 11); // 22 rows in a second.
    CHECK(screen.bars.picture().dots[bar] == highest);
    screen.lookFor(600ms); // Half a second after the dot has begun to fall, by 14 rows in a second.
    CHECK(screen.bars.picture().bars[bar] == 0);
    CHECK(screen.bars.picture().dots[bar] == doctest::Approx(highest - 7).epsilon(0.1));

    SUBCASE("until nothing is left")
    {
        CHECK(screen.lookFor(1s) == FallingBars::Picture{});
    }
    SUBCASE("until it meets its bar")
    {
        const auto softer = tones({{100, -50.0f}});
        CHECK(screen.lookFor(100ms, softer).dots[bar] > screen.bars.picture().bars[bar]);
        screen.lookFor(1s, softer);
        CHECK(screen.bars.picture().bars[bar] > 5);
        CHECK(screen.bars.picture().dots[bar] == screen.bars.picture().bars[bar]);
    }
    SUBCASE("until the next sound takes it up again")
    {
        screen.look(loud);
        CHECK(screen.bars.picture().bars[bar] == highest);
        CHECK(screen.lookFor(500ms).dots[bar] == highest);
    }
}

TEST_CASE("with less movement, the spectrum has no dots and at most three pictures in a second, and ends empty")
{
    Watching screen;
    screen.isLessMovement = true;
    int pictures = 0;
    auto before = screen.bars.picture();
    for (int look = 0; look < 60; ++look) { // Three seconds, and each look has another sound.
        const auto shown = screen.look(tones({{100, look % 2 == 0 ? -10.0f : -25.0f}}));
        CHECK(shown.dots == FallingBars::Picture{}.dots);
        pictures += std::exchange(before, shown) == shown ? 0 : 1;
    }
    CHECK(pictures > 3);
    CHECK(pictures <= 9);
    CHECK(screen.lookFor(2s) == FallingBars::Picture{});
}

TEST_CASE("each bar of the spectrum is three points wide with a dark one beside it, and its dot is brighter")
{
    CHECK(mixer::spectrumView({}) == PointScreen::Points{});

    FallingBars::Picture picture;
    picture.bars.front() = 3;
    picture.dots.front() = 5;
    picture.bars.back() = picture.dots.back() = highest;
    const auto points = mixer::spectrumView(picture);
    const auto column = [&](int number) { // From the top.
        std::string lights;
        for (int row = 0; row < PointScreen::rows; ++row)
            lights += static_cast<char>('0' + points[static_cast<size_t>(row * PointScreen::columns + number)]);
        return lights;
    };
    for (const int first : {0, 1, 2})
        CHECK(column(first) == "00000000000000300222");
    for (const int last : {68, 69, 70})
        CHECK(column(last) == "32222222222222222222");
    for (const int dark : {3, 4, 67, 71})
        CHECK(column(dark) == std::string(20, '0'));
}
