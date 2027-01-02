#include "Places.h"

namespace iconsequence::songs {

PatternBlock PatternBlock::movedTo(OrderSlot newCorner) const
{
    return {.places = {newCorner.place, newCorner.place + places.last - places.first},
            .firstRow = newCorner.row,
            .lastRow = newCorner.row + lastRow - firstRow,
            .cells = cells ? std::optional(cells->translated(newCorner.place - places.first, newCorner.row - firstRow))
                           : std::nullopt};
}

bool PatternBlock::contains(OrderSlot slot) const
{
    if (cells)
        return cells->contains(slot.place, slot.row);
    return slot.place >= places.first && slot.place <= places.last && slot.row >= firstRow && slot.row <= lastRow;
}

std::vector<Column> rotatedOrder(const std::vector<Column>& order, CellSelection::Box box, int steps)
{
    auto preview = order;
    if (box.getHeight() == rowCount) {
        const auto first = preview.begin() + box.getX();
        const int offset = (box.getWidth() - steps) % box.getWidth();
        std::rotate(first, first + offset, first + box.getWidth());
        return preview;
    }
    for (int place = box.getX(); place < box.getRight(); ++place) {
        const int to = box.getX() + (place - box.getX() + steps + box.getWidth()) % box.getWidth();
        auto& column = preview.at(static_cast<std::size_t>(to));
        for (int row = box.getY(); row < box.getBottom(); ++row)
            column.at(row) = order.at(static_cast<std::size_t>(place)).at(row);
        // A blank column cannot be saved. Never close the gap by moving unselected patterns.
        if (column.isEmpty()) {
            preview.clear();
            break;
        }
    }
    return preview;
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
            if (block.contains({place, row}) && order.at(static_cast<std::size_t>(place)).at(row))
                patterns.push_back({place, row});
    return patterns;
}

std::vector<Column> columnsOf(const std::vector<Column>& order, const PatternBlock& block)
{
    std::vector<Column> columns(static_cast<std::size_t>(block.places.last - block.places.first + 1));
    for (const auto slot : patternsIn(order, block))
        columns.at(static_cast<std::size_t>(slot.place - block.places.first)).at(slot.row) =
            order.at(static_cast<std::size_t>(slot.place)).at(slot.row);
    return columns;
}

DroppedBlock moveBlock(std::vector<Column> order, const PatternBlock& block, const DropTarget& to)
{
    auto columns = columnsOf(order, block);
    for (const auto slot : patternsIn(order, block)) {
        auto& column = order.at(static_cast<std::size_t>(slot.place));
        column.at(slot.row).reset();
        if (column.isEmpty()) // It moves as a whole, so the music in it goes on.
            std::swap(column.identity, columns.at(static_cast<std::size_t>(slot.place - block.places.first)).identity);
    }
    return dropBlock(std::move(order), block, columns, to);
}

DroppedBlock dropBlock(std::vector<Column> order, const PatternBlock& block, const std::vector<Column>& columns,
                       const DropTarget& to)
{
    const auto first = static_cast<std::size_t>(to.slot.place);
    if (to.isNewColumn)
        for (std::size_t i = 0; i < columns.size(); ++i)
            order.insert(order.begin() + to.slot.place, Column{});
    order.resize(std::max(order.size(), first + columns.size()));
    for (std::size_t i = 0; i < columns.size(); ++i) {
        auto& column = order.at(first + i);
        if (column.isEmpty())
            column.identity = columns[i].identity;
        for (int row = block.firstRow; row <= block.lastRow; ++row)
            if (const auto pattern = columns[i].at(row))
                column.at(row - block.firstRow + to.slot.row) = pattern;
    }

    auto landed = block.movedTo(to.slot);
    for (int place = static_cast<int>(order.size()) - 1; place >= 0; --place) {
        if (!order.at(static_cast<std::size_t>(place)).isEmpty())
            continue;
        if (landed.cells && place >= landed.places.first && place <= landed.places.last)
            continue;
        order.erase(order.begin() + place);
        landed.places.first -= place < landed.places.first ? 1 : 0;
        landed.places.last -= place <= landed.places.last ? 1 : 0;
    }
    if (landed.cells)
        landed = block.movedTo(landed.corner());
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
