#include "export/render/HeardSong.h"

#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <map>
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

LeftOutInRow leftOutInRow(const Song& song, const std::array<bool, trackCount>& silent, int row)
{
    LeftOutInRow leftOut{};
    for (std::size_t track = 0; track < leftOut.size(); ++track) {
        const std::size_t inSong = static_cast<std::size_t>(row) * tracksInPattern + track;
        leftOut[track] = silent[inSong] || song.tracks[inSong].volume.value() == 0;
    }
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

PositionRange allOf(const Song& song)
{
    return {0, static_cast<int>(song.order.size()) - 1};
}

/// Whether the note is on a track that is not silent and has an instrument.
auto playsSound(const Song& song, const std::array<bool, trackCount>& silent)
{
    return [&song, silent](std::size_t track, const Note& note) {
        return !silent[track] && static_cast<std::size_t>(note.instrument.value()) <= song.instruments.size();
    };
}

Error because(std::string why)
{
    return {ErrorKind::refused, std::move(why)};
}

} // namespace

LeftOutTracks leftOutTracks(const Song& song)
{
    const auto silent = silentTracks(song.tracks);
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
    for (Effect& effect : song.effects)
        if (const auto* delay = std::get_if<Delay>(&effect); delay && delay->volume.value() == 0)
            effect = NoEffect{};

    // A pattern that stands in two rows can be silent in only one of them. So there is one of it for each way in which
    // its tracks are left out.
    const auto silent = silentTracks(song.tracks);
    std::map<std::pair<PatternId, LeftOutInRow>, PatternId> madeFrom;
    std::vector<Pattern> patterns;
    std::vector<Column> order = song.order;
    for (Column& column : order) {
        for (int row = 0; row < rowCount; ++row) {
            auto& id = column.at(row);
            if (!id)
                continue;
            const LeftOutInRow leftOut = leftOutInRow(song, silent, row);
            const auto [made, isNew] =
                madeFrom.try_emplace({*id, leftOut}, patternWithNumber(static_cast<int>(patterns.size())));
            if (isNew)
                patterns.push_back(withoutTracks(*song.findPattern(*id), leftOut, made->second));
            id = made->second;
        }
    }
    if (patterns.size() > mostPatterns)
        return song; // It sounds the same. Only the end may come later.
    song.patterns = std::move(patterns);
    song.order = std::move(order);
    return song;
}

std::optional<Error> whyNoNotesToExport(const Song& song, std::optional<PositionRange> positions)
{
    if (auto problem = findProblem(song))
        return because(*std::move(problem));
    const PositionRange all = allOf(song);
    const PositionRange range = positions.value_or(all);
    if (range.first < 0 || range.first > range.last || range.last > all.last)
        return because("There is no such position in the song.");

    // Each test asks for more than the one before.
    const auto silent = silentTracks(song.tracks);
    if (!hasNote(song, range, [](std::size_t, const Note&) { return true; }))
        return because("There are no notes to export.");
    if (!hasNote(song, range, [&](std::size_t track, const Note&) { return !silent[track]; }))
        return because("All tracks with notes are muted, or silent because of SOLO.");
    if (!hasNote(song, range, playsSound(song, silent)))
        return because("The notes have no instrument, so nothing can be heard.");
    return std::nullopt;
}

std::optional<Error> whyNothingToExport(const Song& song, std::optional<PositionRange> positions)
{
    if (auto why = whyNoNotesToExport(song, positions))
        return why;
    const auto silent = silentTracks(song.tracks);
    const auto isPlayed = playsSound(song, silent);
    const auto hasVolume = [&](std::size_t track, const Note& note) {
        return isPlayed(track, note) && song.tracks[track].volume.value() > 0 && song.masterVolume.value() > 0;
    };
    if (!hasNote(song, positions.value_or(allOf(song)), hasVolume))
        return because("The volume is at 0, so nothing can be heard.");
    return std::nullopt;
}

} // namespace iconsequence
