#include "FallingBars.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
using namespace std::chrono_literals;
constexpr float decibelsInRow = 3;
constexpr float barFalls = 22, dotFalls = 14; // Rows in a second.
constexpr float dotFloats = 0.6f;             // In seconds.
constexpr float topSinks = 3;                 // Decibels in a second. So the loudest of the last few fills the height.
constexpr float quietestAtTop = -60;          // Nobody hears much of what is softer, so it should not fill the screen.
constexpr auto betweenRarePictures = 334ms;

// All of them are as wide in octaves, up to the width of one column.
int firstColumnOf(int bar)
{
    const double share = static_cast<double>(bar) / FallingBars::count;
    const double hertz =
        FallingBars::lowestHertz * std::pow(FallingBars::highestHertz / FallingBars::lowestHertz, share);
    return juce::roundToInt(HeardTones::columnCount * std::log(hertz / HeardTones::lowestHertz) /
                            std::log(HeardTones::highestHertz / HeardTones::lowestHertz));
}

std::array<float, FallingBars::count> loudestOfBars(const HeardTones::Levels& levels)
{
    std::array<float, FallingBars::count> loudest;
    for (int bar = 0; bar < FallingBars::count; ++bar)
        loudest[static_cast<size_t>(bar)] =
            *std::max_element(levels.begin() + firstColumnOf(bar), levels.begin() + firstColumnOf(bar + 1));
    return loudest;
}
} // namespace

void FallingBars::update(const HeardTones::Levels& levels, Clock::time_point now, bool isLessMovement)
{
    move(levels, std::chrono::duration<float>(now - std::exchange(lastUpdate, now).value_or(now)).count());
    if (isLessMovement && lastPicture && now - *lastPicture < betweenRarePictures)
        return;
    lastPicture = now;
    std::ranges::transform(bars, shown.bars.begin(), [](const Bar& bar) { return juce::roundToInt(bar.height); });
    std::ranges::transform(bars, shown.dots.begin(),
                           [=](const Bar& bar) { return isLessMovement ? 0 : juce::roundToInt(bar.dot); });
}

void FallingBars::move(const HeardTones::Levels& levels, float seconds)
{
    const auto loudest = loudestOfBars(levels);
    loudestLately = std::max({quietestAtTop, *std::ranges::max_element(loudest), loudestLately - topSinks * seconds});
    for (size_t number = 0; number < bars.size(); ++number) {
        auto& bar = bars[number];
        const float heard = highest + (loudest[number] - loudestLately) / decibelsInRow;
        bar.height = std::max({0.0f, heard, bar.height - barFalls * seconds});
        if (bar.height >= bar.dot) {
            bar.dot = bar.height;
            bar.floats = dotFloats;
            continue;
        }
        bar.floats -= seconds;
        if (bar.floats < 0)
            bar.dot = std::max(bar.height, bar.dot - dotFalls * seconds);
    }
}

} // namespace iconsequence::mixer
