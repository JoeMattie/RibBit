#pragma once

#include <optional>

namespace iconsequence {

// Columns are steps or song places. Rows are tracks or pattern rows.
class CellSelection {
public:
    using Box = juce::Rectangle<int>;
    using Cell = juce::Point<int>;

    explicit CellSelection(Box box = {0, 0, 1, 1}) : anchor(box.getPosition()), active(box), boxes(box) {}

    CellSelection translated(int columns, int rows) const
    {
        auto result = *this;
        result.anchor += Cell{columns, rows};
        result.active.translate(columns, rows);
        result.boxes.offsetAll(columns, rows);
        return result;
    }

    std::optional<CellSelection> clippedTo(Box limit) const
    {
        auto result = *this;
        if (!result.boxes.clipTo(limit))
            return std::nullopt;
        result.active = active.getIntersection(limit);
        if (result.active.isEmpty())
            result.active = result.boxes.getRectangle(0);
        if (!limit.contains(anchor))
            result.anchor = result.active.getPosition();
        result.consolidate();
        return result;
    }

    bool contains(int column, int row) const { return boxes.containsPoint(column, row); }
    const auto& rectangles() const { return boxes; }
    Box bounds() const { return boxes.getBounds(); }
    // Rectangular commands must never reach across a gap.
    Box activeBox() const { return active; }
    bool hasGaps() const { return active != bounds(); }

    void click(Cell cell, bool extend, bool add, bool rotating = false)
    {
        if (extend) {
            const auto span = Box{anchor.x, anchor.y, 1, 1}.getUnion({cell.x, cell.y, 1, 1});
            select(span, anchor, add);
            return;
        }
        const Box one{cell.x, cell.y, 1, 1};
        // Toggling an isolated cell during Rotate keeps the box that can still rotate.
        const bool keepBox = rotating && add && !active.contains(cell);
        anchor = cell;
        if (!boxes.containsPoint(cell) || bounds() == one) {
            if (!keepBox)
                return select(one, cell, add);
            boxes.add(one);
        } else {
            boxes.subtract(one);
            if (!keepBox)
                active = boxes.getRectangle(0);
        }
        consolidate();
    }

    void select(Box box, Cell from, bool add)
    {
        anchor = from;
        active = box;
        if (!add)
            boxes.clear();
        boxes.add(box);
        consolidate();
    }

    friend bool operator==(const CellSelection& a, const CellSelection& b)
    {
        return a.anchor == b.anchor && a.active == b.active &&
               std::equal(a.boxes.begin(), a.boxes.end(), b.boxes.begin(), b.boxes.end());
    }

private:
    void consolidate()
    {
        boxes.consolidate();
        if (boxes.containsRectangle(bounds()))
            active = bounds();
    }

    Cell anchor;
    Box active;
    juce::RectangleList<int> boxes;
};

} // namespace iconsequence
