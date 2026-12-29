#include "core/model/SendsInUse.h"

#include "core/model/Automation.h"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>
#include <variant>

namespace iconsequence {

std::array<bool, trackCount> tracksThatUse(const Song& song, int place)
{
    std::array<bool, trackCount> users{};
    std::ranges::transform(song.tracks, users.begin(), [&](const TrackSettings& track) {
        return track.sends.at(static_cast<std::size_t>(place)).value() > 0;
    });
    const std::string setting = nameOfSend(place);
    const auto look = [&](const std::string& control, const ControlValue& value, int row) {
        const auto* amount = std::get_if<double>(&value);
        if (amount == nullptr || *amount <= 0 || !control.ends_with(setting))
            return;
        const auto name = ControlName::from(control);
        if (!name)
            return;
        const ControlName inRow = name->inRow(row);
        if (inRow.owner == ControlName::Owner::track && inRow.setting == setting)
            users.at(static_cast<std::size_t>(inRow.number - 1)) = true;
    };
    std::set<std::pair<PatternId, int>> seen;
    for (const Column& column : song.order)
        for (int row = 0; row < rowCount; ++row)
            if (const auto& id = column.at(row); id && seen.emplace(*id, row).second)
                for (const auto& [position, note] : song.findPattern(*id)->automation)
                    for (const auto& [control, value] : note.changes)
                        look(control, value, row);
    return users;
}

} // namespace iconsequence
