#include "Places.h"

namespace iconsequence::songs {

bool PatternBlock::contains(OrderSlot slot) const
{
    return slot.place >= places.first && slot.place <= places.last && slot.row >= firstRow && slot.row <= lastRow;
}

PatternBlock blockBetween(OrderSlot corner, OrderSlot opposite)
{
    const auto [first, last] = std::minmax(corner.place, opposite.place);
    const auto [top, bottom] = std::minmax(corner.row, opposite.row);
    return {.places = {first, last}, .firstRow = top, .lastRow = bottom};
}

std::vector<OrderSlot> patternsIn(const std::vector<Column>& order, const PatternBlock& block)
{
    std::vector<OrderSlot> patterns;
    for (int place = block.places.last; place >= block.places.first; --place)
        for (int row = block.firstRow; row <= block.lastRow; ++row)
            if (order.at(static_cast<std::size_t>(place)).at(row))
                patterns.push_back({place, row});
    return patterns;
}

bool isAlone(const std::vector<Column>& order, OrderSlot slot)
{
    const auto& column = order.at(static_cast<std::size_t>(slot.place));
    const auto pattern = column.at(slot.row);
    return pattern && column == Column::with(*pattern, slot.row);
}

int placeAfterMove(int place, int from, int to)
{
    if (place == from)
        return to;
    if (place > from && place <= to)
        return place - 1;
    if (place < from && place >= to)
        return place + 1;
    return place;
}

} // namespace iconsequence::songs
