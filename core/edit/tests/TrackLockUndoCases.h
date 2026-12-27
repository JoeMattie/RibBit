#pragma once

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <initializer_list>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace iconsequence {

/// Undo that goes back past a switch of Instrument Track Lock Mode while a column plays. A test in core looks at the notes
/// of these cases, and one in synth listens to their sound. Places and steps count from 0.
struct TrackLockUndoCase {
    std::string name;
    Song song;
    std::vector<Command> before{}; ///< Done before Play.
    std::vector<Command> during{}; ///< Done in step 1.
    int place = 0;                 ///< The column that plays from its first step.
    int nextPlace = 0;             ///< The one that plays after it, in the restored song.
    int undos = 2;
    int undoStep = 2; ///< The first Undo comes in this step. The others come with it, or each a step later.

    /// The column was heard with an edit of its notes, and one audio block undoes that together with the switch. The
    /// column goes on with the edit, so a note may ring on until the next note or stop on its track.
    bool isKnownLimit = false;
};

/// Plays the column and the next one. Every block is half a step long, so the edits and Undo come between two steps.
template <typename PlayHalfStep>
void playThrough(const TrackLockUndoCase& undoCase, Editor& editor, bool inOneBlock, PlayHalfStep playHalfStep)
{
    for (int half = 0; half < 2 * 2 * stepCount; ++half) {
        if (half == 3)
            for (const Command& command : undoCase.during)
                REQUIRE(editor.apply(command).ok());
        for (int undo = 0; undo < undoCase.undos; ++undo)
            if (half == 2 * (undoCase.undoStep + (inOneBlock ? 0 : undo)) + 1)
                REQUIRE(editor.undo());
        playHalfStep(half);
    }
}

namespace undo_cases {

using Slots = std::vector<std::pair<SlotPosition, Slot>>;

inline Note note(int pitch, int instrument = 1)
{
    return {.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument}};
}

inline Pattern pattern(int number, const Slots& slots)
{
    Pattern made{.id = patternWithNumber(number)};
    for (const auto& [position, slot] : slots)
        made.at(position) = slot;
    return made;
}

/// The pattern with the same on every step of a track.
inline Pattern withTrack(Pattern made, int track, const Slot& slot)
{
    made.slots.at(static_cast<std::size_t>(track)).fill(slot);
    return made;
}

inline Column column(std::initializer_list<std::pair<int, int>> rowsAndPatterns)
{
    Column made;
    for (const auto& [row, number] : rowsAndPatterns)
        made.at(row) = patternWithNumber(number);
    return made;
}

/// Each instrument holds its notes until their stop, and then ends them quickly.
inline Song song(std::vector<Pattern> patterns, std::vector<Column> order, int instruments = trackCount)
{
    Song made = makeNewSong();
    made.patterns = std::move(patterns);
    made.order = std::move(order);
    made.instruments.clear();
    for (int number = 1; number <= instruments; ++number)
        made.instruments.push_back({.name = "Sound", .controls = {{"sustain", 100.0}, {"release", 10.0}}});
    return made;
}

/// Pattern 0 leaves the first track alone and stands in every column. Pattern 1 holds a note there until its stop.
inline Song heldNoteSong(int columns, int stopStep)
{
    const Slots others{{{1, 0}, note(48)}, {{1, 20}, Stop{}}};
    Slots withHeldNote = others;
    withHeldNote.push_back({{0, 0}, note(60)});
    withHeldNote.push_back({{0, stopStep}, Stop{}});
    std::vector<Column> order;
    for (int place = 0; place < columns; ++place)
        order.push_back(column({{0, 0}}));
    return song({pattern(0, others), pattern(1, withHeldNote)}, order);
}

/// Pattern 0 stops the second track on every step. Pattern 1 begins a note there that it does not stop.
inline Song orderSong()
{
    return song({withTrack(withTrack(pattern(0, {}), 0, note(60)), 1, Stop{}),
                    withTrack(pattern(1, {{{1, 0}, note(74, 2)}}), 0, note(72, 2))},
        {column({{0, 0}})});
}

/// Two rows share a pattern, in two columns.
inline Song sharedPatternSong(int instruments = trackCount)
{
    return song({withTrack(pattern(0, {}), 0, note(60))},
        {column({{0, 0}, {2, 0}}), column({{0, 0}, {2, 0}})}, instruments);
}

} // namespace undo_cases

inline std::vector<TrackLockUndoCase> trackLockUndoCases()
{
    using namespace undo_cases;
    const Command on = switchTrackLockOn(song({}, {}, 1).instruments.front());
    const Command off = switchTrackLockOff();
    const Command putIn = insertInOrder(0, column({{0, 1}}));
    const Command replace = setInOrder({0, 0}, patternWithNumber(1));
    const Command takeStopOut = clearSlots(0, SlotRect::single({0, 8}));
    const Command writeNote = setSlot(0, {0, 12}, note(65));

    std::vector<TrackLockUndoCase> cases{
        {.name = "a column put in, whose pattern stood nowhere", .song = heldNoteSong(1, 4), .before = {putIn, on}},
        {.name = "the same with the mode on first and then off", .song = heldNoteSong(1, 4), .before = {on, putIn, off}},
        {.name = "another pattern in a column that stays",
            .song = heldNoteSong(2, 4),
            .before = {replace, on},
            .nextPlace = 1},
        {.name = "another pattern in a column that stays, with the mode on first and then off",
            .song = heldNoteSong(2, 4),
            .before = {on, replace, off},
            .nextPlace = 1},
        {.name = "a note written into the column before the switch",
            .song = heldNoteSong(2, 4),
            .before = {setSlot(0, {1, 12}, note(55)), on},
            .nextPlace = 1},
        {.name = "another pattern, with a held note that has no stop", .song = orderSong(), .before = {replace, on}},
        {.name = "a column put in, with a held note that has no stop",
            .song = orderSong(),
            .before = {insertInOrder(1, column({{0, 1}})), on},
            .place = 1},
        {.name = "two rows that share a pattern, after on and off",
            .song = sharedPatternSong(),
            .before = {on, off},
            .nextPlace = 1},
        {.name = "two rows that share a pattern, where the column began between on and off",
            .song = sharedPatternSong(),
            .before = {on},
            .during = {off},
            .nextPlace = 1},
        {.name = "an instrument taken out after the switch",
            .song = song({pattern(0, {{{3, 0}, note(60)}, {{3, 1}, Stop{}}, {{3, 3}, note(62)}, {{3, 9}, Stop{}}}),
                             pattern(1, {{{0, 0}, note(64)}})},
                {column({{3, 0}}), column({{0, 1}})}),
            .before = {on},
            .during = {off, removeInstrument(InstrumentNumber{trackCount})},
            .nextPlace = 1},
        {.name = "the instruments that the switch added go again",
            .song = sharedPatternSong(1),
            .before = {insertInOrder(0, column({{0, 0}, {2, 0}})), on}},
        {.name = "an empty pattern moved to another row, before a glide note in its old one",
            .song = song({pattern(0, {}),
                             pattern(1, {{{0, 0}, Note{.pitch = Pitch{72}, .glide = true}}, {{0, 8}, Stop{}}})},
                {column({{2, 0}}), column({{1, 0}, {2, 1}})}),
            .before = {on},
            .during = {movePattern({0, 2}, {0, 1}), off, setSlot(0, {4, stepCount - 1}, note(60))},
            .nextPlace = 1},
        {.name = "a held note that goes on into the next column",
            .song = song({pattern(0, {{{0, stepCount - 1}, note(60)}}), pattern(1, {{{0, stepCount - 1}, note(72)}}),
                             pattern(2, {{{1, 0}, note(48)}, {{1, 20}, Stop{}}})},
                {column({{0, 0}, {2, 0}}), column({{0, 2}})}),
            .before = {setInOrder({0, 2}, patternWithNumber(1)), on},
            .nextPlace = 1,
            .undoStep = stepCount - 1},
    };
    for (const auto& [name, before, edit] : {
             std::tuple{"a stop taken out of the column that plays", std::vector{putIn, on}, takeStopOut},
             std::tuple{"the same with the mode on first and then off", std::vector{on, putIn, off}, takeStopOut},
             std::tuple{"a note written into the column that plays", std::vector{putIn, on}, writeNote},
         })
        cases.push_back({.name = name,
            .song = heldNoteSong(1, 8),
            .before = before,
            .during = {edit},
            .undos = 3,
            .isKnownLimit = true});
    return cases;
}

} // namespace iconsequence
