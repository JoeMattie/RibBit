#include "export/render/HeardSong.h"

#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

/// `track` counts from 0.
using NoteTest = std::function<bool(std::size_t track, const Note& note)>;

bool hasNote(const Pattern& pattern, const NoteTest& isMeant)
{
    const auto played = static_cast<std::size_t>(playedStepCount(pattern));
    for (std::size_t track = 0; track < pattern.slots.size(); ++track)
        for (std::size_t step = 0; step < played; ++step)
            if (const auto* note = std::get_if<Note>(&pattern.slots[track][step]); note && isMeant(track, *note))
                return true;
    return false;
}

/// Whether a note like this plays in these positions.
bool hasNote(const Song& song, const PositionRange& range, const NoteTest& isMeant)
{
    for (int position = range.first; position <= range.last; ++position) {
        const Pattern* pattern = song.findPattern(song.order.at(static_cast<std::size_t>(position)));
        if (pattern && hasNote(*pattern, isMeant))
            return true;
    }
    return false;
}

PositionRange allOf(const Song& song)
{
    return {0, static_cast<int>(song.order.size()) - 1};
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
    const auto silent = silentTracks(song.tracks);
    for (Pattern& pattern : song.patterns)
        for (std::size_t track = 0; track < silent.size(); ++track)
            if (silent[track] || song.tracks[track].volume.value() == 0)
                std::ranges::replace_if(
                    pattern.slots[track], [](const Slot& slot) { return !std::holds_alternative<PatternBreak>(slot); },
                    Slot{Empty{}});
    return song;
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
    const auto silent = silentTracks(song.tracks);
    const auto isLeftIn = [&](std::size_t track, const Note&) { return !silent[track]; };
    const auto hasInstrument = [&](std::size_t track, const Note& note) {
        return isLeftIn(track, note) && static_cast<std::size_t>(note.instrument.value()) <= song.instruments.size();
    };
    const auto hasVolume = [&](std::size_t track, const Note& note) {
        return hasInstrument(track, note) && song.tracks[track].volume.value() > 0 && song.masterVolume.value() > 0;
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
