#include "WaveStroke.h"
#include "core/model/DrawnWave.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr int lastOfAll = WaveStroke::columns - 1;
constexpr float flattest = 0.001f; // Of the whole height, far less than a mouse can move.

juce::Point<float> inColumns(juce::Point<float> place)
{
    return {juce::jlimit(0.0f, 1.0f, place.x) * lastOfAll, juce::jlimit(0.0f, 1.0f, place.y)};
}
} // namespace

WaveStroke::WaveStroke(juce::Point<float> start)
    : last(inColumns(start)),
      heights(columns),
      firstColumn(juce::roundToInt(last.x)),
      lastColumn(firstColumn)
{
    put(firstColumn, last.y);
}

void WaveStroke::goTo(juce::Point<float> place)
{
    const auto next = inColumns(place);
    if (next.x == last.x && (place.x < 0 || place.x > 1))
        return;
    const auto from = static_cast<int>(std::ceil(std::min(last.x, next.x)));
    const auto to = static_cast<int>(std::floor(std::max(last.x, next.x)));
    for (int column = from; column <= to && next.x != last.x; ++column)
        put(column, juce::jmap(static_cast<float>(column), last.x, next.x, last.y, next.y));
    if (from > to || next.x == last.x) // Up or down, or by less than a column.
        put(juce::roundToInt(next.x), next.y);
    last = next;
}

void WaveStroke::put(int column, float height)
{
    heights[static_cast<size_t>(column)] = height;
    firstColumn = std::min(firstColumn, column);
    lastColumn = std::max(lastColumn, column);
}

std::vector<juce::Point<float>> WaveStroke::line() const
{
    std::vector<juce::Point<float>> places;
    for (int column = firstColumn; column <= lastColumn; ++column)
        places.emplace_back(static_cast<float>(column) / lastOfAll, heightAt(column));
    return places;
}

std::vector<std::int16_t> WaveStroke::wave() const
{
    auto closed = heights;
    // The last column and the first one are the same moment, so a line that comes to one goes on from the other.
    const auto open = firstColumn + lastOfAll - lastColumn;
    for (int step = 0; open > 0 && step <= open; ++step) {
        const auto height = juce::jmap(static_cast<float>(step) / static_cast<float>(open), heightAt(lastColumn),
                                       heightAt(firstColumn));
        if (const auto column = lastColumn + step; column <= lastOfAll)
            closed[static_cast<size_t>(column)] = height;
        if (const auto column = lastColumn + step - lastOfAll; column >= 0)
            closed[static_cast<size_t>(column)] = height;
    }

    const auto [lowest, highest] = std::ranges::minmax(closed);
    if (highest - lowest < flattest)
        return {};
    std::vector<std::int16_t> points;
    for (const auto height : closed)
        points.push_back(static_cast<std::int16_t>(
            juce::roundToInt(juce::jmap(height, lowest, highest, float{-DrawnWave::highest}, float{DrawnWave::highest}))));
    return points;
}

} // namespace iconsequence
