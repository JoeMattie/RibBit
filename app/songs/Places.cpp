#include "Places.h"

namespace iconsequence::songs {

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
