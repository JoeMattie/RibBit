#pragma once

#include <cmath>
#include <optional>
#include <set>
#include <utility>

namespace iconsequence {

// Points are in cells, with the top left corner at (0, 0).
struct EraseStroke {
    std::set<std::pair<int, int>> cells;

    void extend(juce::Point<float> point)
    {
        const auto start = previous.value_or(point);
        previous = point;
        auto [x, y] = start.toInt();
        const auto end = point.toInt();
        const int across = end.x > x ? 1 : -1;
        const int down = end.y > y ? 1 : -1;
        const auto width = std::abs(point.x - start.x);
        const auto height = std::abs(point.y - start.y);
        cells.emplace(x, y);
        while (x != end.x || y != end.y) {
            // Cross the nearer boundary first. At a corner step over both at once.
            const auto nextX = static_cast<float>(across > 0 ? x + 1 : x);
            const auto nextY = static_cast<float>(down > 0 ? y + 1 : y);
            const auto vertical = std::abs(nextX - start.x) * height;
            const auto horizontal = std::abs(nextY - start.y) * width;
            const bool stepX = x != end.x && (y == end.y || vertical <= horizontal);
            const bool stepY = y != end.y && (x == end.x || horizontal <= vertical);
            if (stepX)
                x += across;
            if (stepY)
                y += down;
            cells.emplace(x, y);
        }
    }

private:
    std::optional<juce::Point<float>> previous;
};

} // namespace iconsequence
