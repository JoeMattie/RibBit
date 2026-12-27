#include "Places.h"

namespace iconsequence::songs {

PatternBlock PatternBlock::movedTo(OrderSlot newCorner) const
{
    return {.places = {newCorner.place, newCorner.place + places.last - places.first},
            .firstRow = newCorner.row,
            .lastRow = newCorner.row + lastRow - firstRow};
}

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

MovedBlock moveBlock(std::vector<Column> order, const PatternBlock& block, const DropTarget& to)
{
    struct Lifted {
        Column column;               // Its patterns that are in the box, in the rows where they land
        std::optional<Identity> own; // If the box holds all patterns of the column
    };
    std::vector<Lifted> lifted;
    for (int place = block.places.first; place <= block.places.last; ++place) {
        auto& column = order.at(static_cast<std::size_t>(place));
        auto& taken = lifted.emplace_back();
        for (int row = block.firstRow; row <= block.lastRow; ++row)
            taken.column.at(row - block.firstRow + to.slot.row) = std::exchange(column.at(row), std::nullopt);
        if (column.isEmpty())
            taken.own = std::exchange(column.identity, Identity());
    }

    if (to.isNewColumn)
        for (std::size_t i = 0; i < lifted.size(); ++i)
            order.insert(order.begin() + to.slot.place, Column{});
    order.resize(std::max(order.size(), static_cast<std::size_t>(to.slot.place) + lifted.size()));
    for (std::size_t i = 0; i < lifted.size(); ++i) {
        auto& column = order.at(static_cast<std::size_t>(to.slot.place) + i);
        if (lifted[i].own && column.isEmpty())
            column.identity = *lifted[i].own; // It has moved as a whole, so the music in it goes on.
        for (int row = 0; row < rowCount; ++row)
            if (const auto pattern = lifted[i].column.at(row))
                column.at(row) = pattern;
    }

    auto landed = block.movedTo(to.slot);
    for (int place = static_cast<int>(order.size()) - 1; place >= 0; --place) {
        if (!order.at(static_cast<std::size_t>(place)).isEmpty())
            continue;
        order.erase(order.begin() + place);
        landed.places.first -= place < landed.places.first ? 1 : 0;
        landed.places.last -= place <= landed.places.last ? 1 : 0;
    }
    return {std::move(order), landed};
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
