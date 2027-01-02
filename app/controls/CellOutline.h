#pragma once

#include "CellSelection.h"

namespace iconsequence {

// Each shared edge disappears, including where two boxes meet along just part of a side.
template <typename CellBounds>
void paintCellOutline(juce::Graphics& g, const CellSelection& selection, CellBounds bounds, juce::Colour colour)
{
    constexpr float width = 3.0f;
    g.setColour(colour);
    for (const auto box : selection.rectangles()) {
        for (int row = box.getY(); row < box.getBottom(); ++row) {
            for (int column = box.getX(); column < box.getRight(); ++column) {
                const auto area = bounds(column, row);
                if (!g.clipRegionIntersects(area.getSmallestIntegerContainer()))
                    continue;
                if (!selection.contains(column - 1, row))
                    g.fillRect(area.withWidth(width));
                if (!selection.contains(column + 1, row))
                    g.fillRect(area.withLeft(area.getRight() - width));
                if (!selection.contains(column, row - 1))
                    g.fillRect(area.withHeight(width));
                if (!selection.contains(column, row + 1))
                    g.fillRect(area.withTop(area.getBottom() - width));

                // Join the two inset lines at a concave corner.
                for (const int dx : {-1, 1})
                    for (const int dy : {-1, 1})
                        if (selection.contains(column + dx, row) && selection.contains(column, row + dy) &&
                            !selection.contains(column + dx, row + dy))
                            g.fillRect(dx < 0 ? area.getX() : area.getRight() - width,
                                       dy < 0 ? area.getY() : area.getBottom() - width, width, width);
            }
        }
    }
}

} // namespace iconsequence
