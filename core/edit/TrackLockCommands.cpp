#include "core/edit/TrackLockCommands.h"

#include "core/edit/NewPattern.h"

#include <map>
#include <optional>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

/// Gives each row patterns of its own. The topmost row of a pattern keeps it.
Status separateRows(Song& song)
{
    std::map<PatternId, int> topmostRow;
    for (int row = 0; row < rowCount; ++row) {
        std::map<PatternId, PatternId> copies;
        for (Column& column : song.order) {
            auto& slot = column.at(row);
            if (!slot || topmostRow.try_emplace(*slot, row).first->second == row)
                continue;
            const PatternId original = *slot;
            if (const auto known = copies.find(original); known != copies.end()) {
                slot = known->second;
                continue;
            }
            if (const Status status = putCopy(song, slot, *song.findPattern(original)); !status)
                return status;
            copies.emplace(original, *slot);
        }
    }
    return Done{};
}

} // namespace

Command switchTrackLockOn(Instrument startingSound)
{
    return {"Instrument Track Lock Mode", std::nullopt,
        [startingSound = std::move(startingSound)](Song& song) -> Status {
            if (song.trackLock)
                return Done{};
            while (song.instruments.size() < trackCount) {
                Instrument& added = song.instruments.emplace_back(startingSound);
                added.name = "Instrument " + std::to_string(song.instruments.size());
                added.sound = Identity();
            }
            song.trackLock = true;
            song.trackLockSwitch = Identity();
            return Done{};
        }};
}

Command switchTrackLockOff()
{
    return {"Instrument Track Lock Mode off", std::nullopt, [](Song& song) -> Status {
                if (!song.trackLock)
                    return Done{};
                if (const Status status = separateRows(song); !status)
                    return status;
                storeTrackInstruments(song);
                song.trackLock = false;
                song.trackLockSwitch = Identity();
                return Done{};
            }};
}

} // namespace iconsequence
