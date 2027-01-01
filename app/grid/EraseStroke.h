#pragma once

#include <cmath>
#include <optional>
#include <set>
#include <utility>
#include <variant>

namespace iconsequence {

// Points are in cells, with the top left corner at (0, 0).
struct EraseStroke {
    std::set<std::pair<int, int>> cells;

    void setBox(juce::Rectangle<int> relativeToPress, juce::Rectangle<int> grid)
    {
        footprint = relativeToPress;
        bounds = grid;
    }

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
        cover(x, y);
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
            cover(x, y);
        }
    }

private:
    void cover(int x, int y)
    {
        if (footprint.isEmpty()) {
            cells.emplace(x, y);
            return;
        }
        const auto box = footprint.translated(x, y).getIntersection(bounds);
        for (int column = box.getX(); column < box.getRight(); ++column)
            for (int row = box.getY(); row < box.getBottom(); ++row)
                cells.emplace(column, row);
    }

    juce::Rectangle<int> footprint, bounds;
    std::optional<juce::Point<float>> previous;
};

struct BoxRepeats {
    juce::Rectangle<int> source;
    int end;

    void extend(int column)
    {
        if (column >= end)
            end = column + source.getWidth() - (column - source.getX()) % source.getWidth();
    }

    int sourceColumn(int column) const
    {
        return source.getX() + (column - source.getX()) % source.getWidth();
    }
};

using RightStroke = std::variant<EraseStroke, BoxRepeats>;

inline RightStroke boxStroke(juce::Rectangle<int> box, juce::Point<int> press, juce::Rectangle<int> grid)
{
    if (box.contains(press))
        return BoxRepeats{box, box.getRight()};
    EraseStroke erase;
    erase.setBox(box.withPosition(0, 0), grid);
    return erase;
}

} // namespace iconsequence
