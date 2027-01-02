// The wave that one stroke of the mouse or of a finger makes.

#include "SynthRig.h"
#include "synth/WaveStroke.h"

#include <algorithm>

using namespace iconsequence;

namespace {
using Place = juce::Point<float>;

WaveStroke strokeThrough(std::initializer_list<Place> places)
{
    WaveStroke stroke{*places.begin()};
    for (const auto place : places)
        stroke.goTo(place);
    return stroke;
}

// The height at a part of the cycle, where the lowest is -1 and the highest is 1.
double heightAt(const std::vector<std::int16_t>& wave, double part)
{
    return wave.at(static_cast<size_t>(std::lround(part * static_cast<double>(wave.size() - 1)))) / 10'000.0;
}
} // namespace

TEST_CASE("the quickest stroke leaves no gaps between its points")
{
    const auto wave = strokeThrough({{0, 0}, {1, 1}}).wave(); // The mouse reported only its start and its end.
    REQUIRE(wave.size() == WaveStroke::columns);
    for (size_t point = 0; point < wave.size(); ++point)
        CHECK(std::abs(wave[point] - (-10'000 + 20'000.0 * static_cast<double>(point) / 511)) < 1);

    const auto line = strokeThrough({{0.2f, 0.5f}, {0.7f, 0.1f}, {0.4f, 0.9f}}).line();
    for (size_t point = 1; point < line.size(); ++point)
        CHECK(line[point].x - line[point - 1].x == doctest::Approx(1.0 / 511));
    CHECK(line.front().x == doctest::Approx(0.2).epsilon(0.01));
    CHECK(line.back().x == doctest::Approx(0.7).epsilon(0.01));
}

TEST_CASE("a stroke in either direction makes the same wave, and what was drawn last counts")
{
    const auto toTheRight = strokeThrough({{0, 0}, {0.5f, 1}, {1, 0}}).wave();
    CHECK(strokeThrough({{1, 0}, {0.5f, 1}, {0, 0}}).wave() == toTheRight);

    const auto back = strokeThrough({{0, 0}, {1, 0}, {0.5f, 1}, {0.25f, 0}}).wave();
    CHECK(heightAt(back, 0.1) == -1);
    CHECK(heightAt(back, 0.375) == doctest::Approx(0).epsilon(0.02));
    CHECK(heightAt(back, 0.5) == doctest::Approx(1).epsilon(0.02));
    CHECK(heightAt(back, 0.75) == doctest::Approx(0).epsilon(0.02));
}

TEST_CASE("a stroke that leaves an edge open is closed with a straight line over it")
{
    // From the end at 0.75 it is as far to the start at 0.25 as the stroke is long.
    const auto middle = strokeThrough({{0.25f, 0}, {0.75f, 1}}).wave();
    CHECK(heightAt(middle, 0.25) == doctest::Approx(-1).epsilon(0.02));
    CHECK(heightAt(middle, 0.75) == doctest::Approx(1).epsilon(0.02));
    CHECK(heightAt(middle, 0.875) == doctest::Approx(0.5).epsilon(0.02));
    CHECK(heightAt(middle, 0.125) == doctest::Approx(-0.5).epsilon(0.02));
    CHECK(middle.front() == middle.back());
    CHECK(std::abs(middle.front()) < 200);

    const auto fromLeft = strokeThrough({{0, 0}, {0.5f, 1}}).wave();
    CHECK(fromLeft.front() == -10'000);
    CHECK(fromLeft.back() == -10'000);
    CHECK(heightAt(fromLeft, 0.75) == doctest::Approx(0).epsilon(0.02));

    const auto toRight = strokeThrough({{0.5f, 0}, {1, 1}}).wave();
    CHECK(toRight.front() == 10'000);
    CHECK(toRight.back() == 10'000);
    CHECK(heightAt(toRight, 0.25) == doctest::Approx(0).epsilon(0.02));
}

TEST_CASE("a stroke from edge to edge keeps its jump")
{
    const auto saw = strokeThrough({{-0.2f, 0.2f}, {0, 0.2f}, {1, 0.8f}, {1.3f, 0.8f}}).wave(); // Also from beside it.
    CHECK(saw.front() == -10'000);
    CHECK(saw.back() == 10'000);
}

TEST_CASE("a small stroke becomes as high as a large one, wherever it is, and beside the display counts as its edge")
{
    const auto large = strokeThrough({{0, 0}, {0.5f, 1}, {1, 0}}).wave();
    const auto small = strokeThrough({{0, 0.5f}, {0.5f, 0.5625f}, {1, 0.5f}}).wave();
    REQUIRE(small.size() == large.size());
    for (size_t point = 0; point < large.size(); ++point)
        CHECK(std::abs(small[point] - large[point]) <= 1);
    CHECK(strokeThrough({{0, 0}, {0.5f, 1}, {1, 0}, {1, -3}}).wave() == large);
}

TEST_CASE("a click and a flat stroke make no wave")
{
    CHECK(WaveStroke{{0.5f, 0.5f}}.wave().empty());
    CHECK(strokeThrough({{0.5f, 0.2f}, {0.5f, 0.9f}}).wave().empty()); // One place has one height.
    CHECK(strokeThrough({{0, 0.3f}, {1, 0.3f}}).wave().empty());
    CHECK(strokeThrough({{0.3f, 0.3f}, {0.9f, 0.3f}}).wave().empty());
}

TEST_CASE("moving up or down outside the display leaves the wave at the edge alone")
{
    for (const auto outside : {-0.1f, 1.1f}) {
        const auto wave = strokeThrough({{0.5f, 0}, {outside, 1}}).wave();
        REQUIRE_FALSE(wave.empty());
        CHECK(strokeThrough({{0.5f, 0}, {outside, 1}, {outside, 0}}).wave() == wave);
    }
}
