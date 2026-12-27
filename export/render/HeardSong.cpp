#include "export/render/HeardSong.h"

#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

/// `track` counts from 0.
using NoteTest = std::function<bool(std::size_t track, const Note& note)>;

bool hasNote(const SlotGrid& grid, const NoteTest& isMeant)
{
    const auto played = static_cast<std::size_t>(playedStepCount(grid));
    for (std::size_t track = 0; track < grid.slots.size(); ++track)
        for (std::size_t step = 0; step < played; ++step)
            if (const auto* note = std::get_if<Note>(&grid.slots[track][step]); note && isMeant(track, *note))
                return true;
    return false;
}

/// Whether a note like this plays in these positions.
bool hasNote(const Song& song, const PositionRange& range, const NoteTest& isMeant)
{
    for (int position = range.first; position <= range.last; ++position)
        if (hasNote(slotsOf(song, song.order.at(static_cast<std::size_t>(position))), isMeant))
            return true;
    return false;
}

using LeftOutInRow = std::array<bool, tracksInPattern>;

LeftOutInRow leftOutInRow(const std::array<bool, trackCount>& unheard, int row)
{
    LeftOutInRow leftOut{};
    std::copy_n(unheard.begin() + row * tracksInPattern, tracksInPattern, leftOut.begin());
    return leftOut;
}

Pattern withoutTracks(Pattern pattern, const LeftOutInRow& leftOut, PatternId newId)
{
    pattern.id = newId;
    pattern.identity = Identity();
    for (std::size_t track = 0; track < leftOut.size(); ++track)
        if (leftOut[track])
            std::ranges::replace_if(
                pattern.slots[track], [](const Slot& slot) { return !std::holds_alternative<PatternBreak>(slot); },
                Slot{Empty{}});
    return pattern;
}

/// The tracks that automation notes can make heard, although the song has them silent.
std::array<bool, trackCount> openedByAutomation(const Song& song)
{
    std::array<bool, trackCount> opened{};
    std::set<std::pair<PatternId, int>> seen;
    const auto look = [&](const std::string& control, int row) {
        const auto name = ControlName::from(control);
        if (!name)
            return;
        const ControlName inRow = name->inRow(row);
        if (inRow.owner != ControlName::Owner::track)
            return;
        if (inRow.setting == "solo")
            opened.fill(true);
        else if (inRow.setting == "mute" || inRow.setting == "volume")
            opened[static_cast<std::size_t>(inRow.number - 1)] = true;
    };
    for (const Column& column : song.order)
        for (int row = 0; row < rowCount; ++row)
            if (const auto& id = column.at(row); id && seen.emplace(*id, row).second)
                for (const auto& [position, note] : song.findPattern(*id)->automation)
                    for (const auto& [control, value] : note.changes)
                        look(control, row);
    return opened;
}

/// Whether automation notes change the master volume.
bool masterMoves(const Song& song)
{
    return std::ranges::any_of(song.patterns, [](const Pattern& pattern) {
        return std::ranges::any_of(
            pattern.automation, [](const auto& entry) { return entry.second.changes.contains("master.volume"); });
    });
}

/// The tracks that MUTE and SOLO silence from the first step to the last.
std::array<bool, trackCount> alwaysSilentTracks(const Song& song)
{
    auto silent = silentTracks(song.tracks);
    const auto opened = openedByAutomation(song);
    for (std::size_t track = 0; track < silent.size(); ++track)
        silent[track] = silent[track] && !opened[track];
    return silent;
}

/// The same for these and a volume of 0.
std::array<bool, trackCount> neverHeardTracks(const Song& song)
{
    auto unheard = alwaysSilentTracks(song);
    const auto opened = openedByAutomation(song);
    for (std::size_t track = 0; track < unheard.size(); ++track)
        unheard[track] = unheard[track] || (song.tracks[track].volume.value() == 0 && !opened[track]);
    return unheard;
}

PositionRange allOf(const Song& song)
{
    return {0, static_cast<int>(song.order.size()) - 1};
}

} // namespace

LeftOutTracks leftOutTracks(const Song& song)
{
    const auto silent = alwaysSilentTracks(song);
    LeftOutTracks leftOut;
    for (std::size_t track = 0; track < silent.size(); ++track) {
        const auto isOnIt = [track](std::size_t noteTrack, const Note&) { return noteTrack == track; };
        if (silent[track] && hasNote(song, allOf(song), isOnIt))
            (song.tracks[track].mute ? leftOut.muted : leftOut.throughSolo).push_back(static_cast<int>(track));
    }
    return leftOut;
}

Song withoutSilentTracks(Song song)
{
    // A pattern that stands in two rows can be silent in only one of them. So there is one of it for each way in which
    // its tracks are left out.
    const auto unheard = neverHeardTracks(song);
    std::map<std::pair<PatternId, LeftOutInRow>, PatternId> madeFrom;
    std::vector<Pattern> patterns;
    std::vector<Column> order = song.order;
    for (Column& column : order) {
        for (int row = 0; row < rowCount; ++row) {
            auto& id = column.at(row);
            if (!id)
                continue;
            const LeftOutInRow leftOut = leftOutInRow(unheard, row);
            const auto [made, isNew] =
                madeFrom.try_emplace({*id, leftOut}, patternWithNumber(static_cast<int>(patterns.size())));
            if (isNew)
                patterns.push_back(withoutTracks(*song.findPattern(*id), leftOut, made->second));
            id = made->second;
        }
    }
    Song shorter = song;
    shorter.patterns = std::move(patterns);
    shorter.order = std::move(order);
    // One pattern in two rows can become two, and so can its automation notes. When that is too much for a song, it stays
    // as it is, and sounds the same. Only the end may come later.
    return findProblem(shorter) ? song : shorter;
}

std::optional<Error> whyNothingToExport(const Song& song, std::optional<PositionRange> positions)
{
    const auto because = [](std::string why) { return Error{ErrorKind::refused, std::move(why)}; };
    if (auto problem = findProblem(song))
        return because(*std::move(problem));
    const PositionRange all = allOf(song);
    const PositionRange range = positions.value_or(all);
    if (range.first < 0 || range.first > range.last || range.last > all.last)
        return because("There is no such position in the song.");

    // Each test asks for more than the one before.
    const auto silent = alwaysSilentTracks(song);
    const auto unheard = neverHeardTracks(song);
    const bool isMasterDown = song.masterVolume.value() == 0 && !masterMoves(song);
    const auto isLeftIn = [&](std::size_t track, const Note&) { return !silent[track]; };
    const auto hasInstrument = [&](std::size_t track, const Note& note) {
        return isLeftIn(track, note) && static_cast<std::size_t>(note.instrument.value()) <= song.instruments.size();
    };
    const auto hasVolume = [&](std::size_t track, const Note& note) {
        return hasInstrument(track, note) && !unheard[track] && !isMasterDown;
    };
    if (!hasNote(song, range, [](std::size_t, const Note&) { return true; }))
        return because("There are no notes to export.");
    if (!hasNote(song, range, isLeftIn))
        return because("All tracks with notes are muted, or silent because of SOLO.");
    if (!hasNote(song, range, hasInstrument))
        return because("The notes have no instrument, so nothing can be heard.");
    if (!hasNote(song, range, hasVolume))
        return because("The volume is at 0, so nothing can be heard.");
    return std::nullopt;
}

} // namespace iconsequence
