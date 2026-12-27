#pragma once

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// Instrument Track Lock Mode is switched while a column plays. The tests in core look at the notes, and those in synth
// listen to the sound. Both compare the song with the same song without the mode. Places, tracks and steps count from
// 0.

namespace iconsequence {

/// Gives the songs of one editor as they would be if the mode did not exist. There, each row has patterns of its own
/// from the start. So nothing happens when a switch gives a row a copy, or when Undo takes the copy away: it is one
/// pattern all the time. A pattern that somebody puts into the slot of another one is another pattern here too.
class WithoutTrackLock {
public:
    Song of(const Song& song)
    {
        for (const Pattern& pattern : song.patterns) {
            known.try_emplace(pattern.identity, Known{shownNumber(pattern.id), pattern.beganEmpty});
            if (pattern.split)
                splits.try_emplace(pattern.identity, *pattern.split);
        }

        Song plain = song;
        plain.trackLock = false;
        plain.trackLockSwitch = std::optional<Identity>{};
        plain.patterns.clear();
        for (const Pattern& pattern : song.patterns)
            for (int row = 0; row < rowCount; ++row)
                plain.patterns.push_back(ownPattern(song, pattern, row));
        std::ranges::sort(plain.patterns, {}, &Pattern::id);
        for (Column& column : plain.order)
            for (int row = 0; row < rowCount; ++row)
                if (auto& id = column.at(row))
                    id = ownPattern(song, *song.findPattern(*id), row).id;
        return plain;
    }

private:
    /// The pattern that this one goes back to when no switch had ever made a copy.
    Identity originOf(Identity identity) const
    {
        for (auto split = splits.find(identity); split != splits.end(); split = splits.find(identity))
            identity = split->second.from;
        return identity;
    }

    /// Whether the switches so far gave the row this pattern, and not a newer copy or none.
    bool belongsToRow(const Song& song, const Pattern& pattern, int row) const
    {
        const auto isNewerCopy = [&](const Pattern& other) {
            return other.split && other.split->row == row && originOf(other.identity) == originOf(pattern.identity)
                && other.identity > pattern.identity;
        };
        return (!pattern.split || pattern.split->row == row) && std::ranges::none_of(song.patterns, isNewerCopy);
    }

    /// The pattern as this row has it for itself. In the numbers, a copy that the switch made stands for its origin. So
    /// a new pattern that takes over the number of an empty one does so here too.
    Pattern ownPattern(const Song& song, const Pattern& pattern, int row) const
    {
        const bool belongs = belongsToRow(song, pattern, row);
        Pattern own = pattern;
        own.split.reset();
        own.identity = belongs ? originOf(pattern.identity) : pattern.identity;
        own.beganEmpty = known.at(own.identity).beganEmpty;
        const int number = known.at(own.identity).number + (belongs ? 0 : mostPatterns);
        own.id = patternWithNumber(rowCount * number + row);
        return own;
    }

    struct Known {
        int number;
        bool beganEmpty;
    };
    std::map<Identity, Known> known;
    std::map<Identity, PatternSplit> splits;
};

struct UndoOne {};
struct RedoOne {};

/// What a person does.
using Act = std::variant<Command, UndoOne, RedoOne>;

inline void carryOut(const Act& act, Editor& editor)
{
    if (const auto* command = std::get_if<Command>(&act))
        REQUIRE(editor.apply(*command).ok());
    else
        REQUIRE((std::holds_alternative<UndoOne>(act) ? editor.undo() : editor.redo()));
}

/// What a person does while a step plays: all of it in one audio block, or one block for each.
struct Moment {
    int step;
    std::vector<Act> acts;
};

struct TrackLockCase {
    std::string name;
    Song song;
    std::vector<Act> before{};    ///< Done before Play.
    std::vector<Moment> during{}; ///< Done while the first column plays.
    int place = 0;                ///< The column that plays first, from its first step.

    /// The tracks that sound in the middle of the next column, and those that are silent there. The test looks at them
    /// before a later note or stop could hide something.
    std::vector<int> goOn{};
    std::vector<int> haveEnded{};

    /// Tracks whose note goes on without the mode, but ends with the column here, because its pattern does not stand in
    /// its place any more. Some need it only when everything happens in one block.
    std::vector<int> endWithColumn{};
    std::vector<int> endWithColumnInOneBlock{};
};

inline bool contains(const std::vector<int>& tracks, int track)
{
    return std::ranges::find(tracks, track) != tracks.end();
}

inline bool endsWithColumn(const TrackLockCase& lockCase, int track, bool inOneBlock)
{
    return contains(lockCase.endWithColumn, track) || (inOneBlock && contains(lockCase.endWithColumnInOneBlock, track));
}

/// Plays two columns. `play` gets the number of samples and the step that they are in, from 0 to 63. Each step begins
/// with a block of its own. The rest of it follows what happens in the step, so all of that comes before the next one
/// begins.
template <typename Play>
void playThrough(const TrackLockCase& lockCase, Editor& editor, bool inOneBlock, Play play)
{
    constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.
    constexpr int between = 100;
    for (int step = 0; step < 2 * stepCount; ++step) {
        int left = stepFrames - 1000;
        play(stepFrames - left, step);
        for (const Moment& moment : lockCase.during) {
            if (moment.step != step)
                continue;
            for (const Act& act : moment.acts) {
                carryOut(act, editor);
                if (inOneBlock)
                    continue;
                play(between, step);
                left -= between;
            }
        }
        play(left, step);
    }
}

namespace lock_cases {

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

/// The first column plays these slots, and the next one is empty.
inline Song thenNothing(const Slots& slots)
{
    return song({pattern(0, slots), pattern(1, {})}, {column({{0, 0}}), column({{0, 1}})});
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

/// Rows 0, 2 and 3 share pattern 0 with these slots, and the next column is empty. When the mode goes off, row 2 gets
/// pattern 2 and row 3 gets pattern 3.
inline Song sharedThenNothing(const Slots& slots)
{
    return song({pattern(0, slots), pattern(1, {})}, {column({{0, 0}, {2, 0}, {3, 0}}), column({{0, 1}})});
}

/// Undo or Redo several times.
template <typename One>
std::vector<Act> times(int count, One one)
{
    return std::vector<Act>(static_cast<std::size_t>(count), one);
}

inline SlotRect slot(int track, int step)
{
    return SlotRect::single({track, step});
}

/// Undo past a switch, back into another order or other notes.
inline std::vector<TrackLockCase> undoCases(const Command& on, const Command& off)
{
    const Command putIn = insertInOrder(0, column({{0, 1}}));
    const Command replace = setInOrder({0, 0}, patternWithNumber(1));
    const Command takeStopOut = clearSlots(0, slot(0, 8));
    const Command writeNote = setSlot(0, {0, 12}, note(65));
    const std::vector<Act> undoTwice = times(2, UndoOne{});
    const std::vector<Act> undoThrice = times(3, UndoOne{});
    return {
        {.name = "a column put in, whose pattern stood nowhere",
            .song = heldNoteSong(1, 4),
            .before = {putIn, on},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "the same with the mode on first and then off",
            .song = heldNoteSong(1, 4),
            .before = {on, putIn, off},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "another pattern in a column that stays",
            .song = heldNoteSong(2, 4),
            .before = {replace, on},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "the same with the mode on first and then off",
            .song = heldNoteSong(2, 4),
            .before = {on, replace, off},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "another pattern, with a held note that has no stop",
            .song = orderSong(),
            .before = {replace, on},
            .during = {{2, undoTwice}},
            .haveEnded = {1}},
        {.name = "a column put in, with a held note that has no stop",
            .song = orderSong(),
            .before = {insertInOrder(1, column({{0, 1}})), on},
            .during = {{2, undoTwice}},
            .place = 1,
            .haveEnded = {1}},
        {.name = "a held note without a stop, whose column goes",
            .song = song({pattern(0, {{{0, 0}, note(60)}}), pattern(1, {})}, {column({{0, 1}})}),
            .before = {insertInOrder(0, column({{0, 0}})), on},
            .during = {{2, undoTwice}},
            .haveEnded = {0},
            .endWithColumn = {0}},
        {.name = "a held note in the last step, whose pattern another one takes the place of",
            .song = song({pattern(0, {{{0, stepCount - 1}, note(60)}}), pattern(1, {{{0, stepCount - 1}, note(72)}}),
                             pattern(2, {{{1, 0}, note(48)}, {{1, 20}, Stop{}}})},
                {column({{0, 0}, {2, 0}}), column({{0, 2}})}),
            .before = {setInOrder({0, 2}, patternWithNumber(1)), on},
            .during = {{stepCount - 1, undoTwice}},
            .goOn = {0},
            .haveEnded = {8},
            .endWithColumn = {8}},
        {.name = "the instruments that the switch added go again",
            .song = sharedPatternSong(1),
            .before = {insertInOrder(0, column({{0, 0}, {2, 0}})), on},
            .during = {{2, undoTwice}},
            .goOn = {0, 8}},
        {.name = "a stop taken out before Play",
            .song = thenNothing({{{0, 0}, note(60)}, {{0, 8}, Stop{}}}),
            .before = {takeStopOut, on},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "the same with the mode on first and then off",
            .song = thenNothing({{{0, 0}, note(60)}, {{0, 8}, Stop{}}}),
            .before = {on, takeStopOut, off},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "the same with on, off and one Undo before Play",
            .song = thenNothing({{{0, 0}, note(60)}, {{0, 8}, Stop{}}}),
            .before = {takeStopOut, on, off, UndoOne{}},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "a stop taken out of the column that plays",
            .song = heldNoteSong(1, 8),
            .before = {putIn, on},
            .during = {{1, {takeStopOut}}, {2, undoThrice}},
            .haveEnded = {0}},
        {.name = "the same with the mode on first and then off",
            .song = heldNoteSong(1, 8),
            .before = {on, putIn, off},
            .during = {{1, {takeStopOut}}, {2, undoThrice}},
            .haveEnded = {0}},
        {.name = "a stop and the mode undone before Play, and both back with Redo",
            .song = thenNothing({{{0, 0}, note(60)}}),
            .before = {setSlot(0, {0, 8}, Stop{}), on, UndoOne{}, UndoOne{}},
            .during = {{2, times(2, RedoOne{})}},
            .haveEnded = {0}},
        {.name = "a note written into the column that plays",
            .song = heldNoteSong(1, 8),
            .before = {putIn, on},
            .during = {{1, {writeNote}}, {2, undoThrice}},
            .haveEnded = {0}},
        {.name = "a note written into the column before the switch",
            .song = heldNoteSong(2, 4),
            .before = {setSlot(0, {1, 12}, note(55)), on},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "a note ahead, written before the switch",
            .song = thenNothing({}),
            .before = {setSlot(0, {0, 8}, note(60)), on},
            .during = {{2, undoTwice}},
            .haveEnded = {0}},
        {.name = "a note ahead, written after the switch",
            .song = thenNothing({}),
            .before = {on},
            .during = {{1, {setSlot(0, {0, 8}, note(60))}}, {2, undoTwice}},
            .haveEnded = {0}},
        {.name = "a copy of a pattern goes, and with it the stop that Undo has just brought back",
            .song = song({pattern(0, {{{0, 0}, note(60)}, {{0, 8}, Stop{}}}), pattern(1, {})},
                {column({{0, 0}}), column({{1, 1}}), column({{0, 1}})}),
            .before = {copyPatternTo({0, 0}, {1, 0}, CopyOfPattern::withNewNumber), clearSlots(1, slot(0, 8)), on},
            .during = {{2, undoThrice}},
            .place = 1,
            .haveEnded = {0},
            .endWithColumnInOneBlock = {0}},
    };
}

/// Edits after a switch, which count as without one.
inline std::vector<TrackLockCase> editCases(const Command& on, const Command& off)
{
    const Song held = thenNothing({{{0, 0}, note(60, 5)}});
    const Song heldUntilStop = thenNothing({{{0, 0}, note(60, 5)}, {{0, 8}, Stop{}}});
    const Song ahead = thenNothing({{{0, 8}, note(60, 5)}});
    const Song aheadUntilStop = thenNothing({{{0, 8}, note(60, 5)}, {{0, 12}, Stop{}}});
    const Command writeStop = setSlot(0, {0, 8}, Stop{});
    const Command clear = clearSlots(0, slot(0, 8));
    return {
        {.name = "on", .song = held, .during = {{1, {on}}}, .goOn = {0}},
        {.name = "on, then a stop is written", .song = held, .during = {{1, {on, writeStop}}}, .haveEnded = {0}},
        {.name = "off, then a stop is written",
            .song = held,
            .before = {on},
            .during = {{1, {off, writeStop}}},
            .haveEnded = {0}},
        {.name = "a stop is written, then on", .song = held, .during = {{1, {writeStop, on}}}, .haveEnded = {0}},
        {.name = "on, then the note ahead is cleared", .song = ahead, .during = {{1, {on, clear}}}, .haveEnded = {0}},
        {.name = "off, then the note ahead is cleared",
            .song = ahead,
            .before = {on},
            .during = {{1, {off, clear}}},
            .haveEnded = {0}},
        {.name = "on, then the note ahead is cleared and comes back with Undo",
            .song = ahead,
            .during = {{1, {on, clear, UndoOne{}}}},
            .goOn = {0}},
        {.name = "on, then the notes are rotated and come back with Undo",
            .song = aheadUntilStop,
            .during = {{1, {on, rotateSlots(0, SlotRect::wholeTrack(0), 2), UndoOne{}}}},
            .haveEnded = {0}},
        {.name = "on, then a new note and another pitch",
            .song = aheadUntilStop,
            .during = {{1, {on, setSlot(0, {0, 5}, note(64)), setSlot(0, {0, 8}, note(65))}}},
            .haveEnded = {0}},
        {.name = "on, then a new note in a row that was empty",
            .song = held,
            .during = {{1, {on, setSlot(0, {4, 8}, note(64))}}},
            .goOn = {0, 4}},
        {.name = "on, then a break before the stop",
            .song = heldUntilStop,
            .during = {{1, {on, setSlot(0, {3, 6}, PatternBreak{})}}},
            .goOn = {0}},
        // A stop that comes back after its step has passed. The switch makes no difference to it.
        {.name = "a stop taken out, and back after its step",
            .song = heldUntilStop,
            .during = {{1, {clear}}, {10, {UndoOne{}}}},
            .goOn = {0}},
        {.name = "on, then a stop taken out, and back after its step",
            .song = heldUntilStop,
            .during = {{1, {on, clear}}, {10, {UndoOne{}}}},
            .goOn = {0}},
        {.name = "an instrument taken out after the switch",
            .song = song({pattern(0, {{{3, 0}, note(60)}, {{3, 1}, Stop{}}, {{3, 3}, note(62)}, {{3, 9}, Stop{}}}),
                             pattern(1, {{{0, 0}, note(64)}})},
                {column({{3, 0}}), column({{0, 1}})}),
            .before = {on},
            .during = {{1, {off, removeInstrument(InstrumentNumber{trackCount})}}},
            .goOn = {0},
            .haveEnded = {15}},
        {.name = "an empty pattern moved to another row, before a glide note in its old one",
            .song = song({pattern(0, {}),
                             pattern(1, {{{0, 0}, Note{.pitch = Pitch{72}, .glide = true}}, {{0, 8}, Stop{}}})},
                {column({{2, 0}}), column({{1, 0}, {2, 1}})}),
            .before = {on},
            .during = {{1, {movePattern({0, 2}, {0, 1}), off, setSlot(0, {4, stepCount - 1}, note(60))}}},
            .haveEnded = {8}},
        {.name = "a pattern put in and taken out with Undo while its column plays, then on and another one there",
            .song = held,
            .during = {{1, {addPatternIn({0, 1}), setSlot(0, {4, 3}, note(64))}},
                {5, {UndoOne{}, UndoOne{}, on, addPatternIn({0, 1})}}},
            .goOn = {0},
            .haveEnded = {4},
            .endWithColumn = {4}},
        // Without the mode at any time.
        {.name = "a clone put into the slot of its original",
            .song = held,
            .before = {copyPatternTo({0, 0}, {1, 1}, CopyOfPattern::withNewNumber), setSlot(1, {4, 6}, Stop{})},
            .during = {{2, {setInOrder({0, 0}, patternWithNumber(2))}}},
            .goOn = {0}},
    };
}

/// A pattern in several rows, which the mode splits.
inline std::vector<TrackLockCase> splitCases(const Command& on, const Command& off)
{
    const Song held = sharedThenNothing({{{0, 0}, note(60)}});
    const Song ahead = sharedThenNothing({{{0, 8}, note(60)}});
    const Song heldUntilStop = sharedThenNothing({{{0, 0}, note(60)}, {{0, 8}, Stop{}}});
    const Command stopAbove = setSlot(0, {0, 8}, Stop{});
    const Command stopBelow = setSlot(0, {8, 8}, Stop{});
    const Command copyOfRow3IntoRow2 = setInOrder({0, 2}, patternWithNumber(3));
    return {
        {.name = "on and off, both undone",
            .song = sharedPatternSong(),
            .before = {on, off},
            .during = {{2, times(2, UndoOne{})}},
            .goOn = {0, 8}},
        {.name = "on before Play and then off, both undone",
            .song = sharedPatternSong(),
            .before = {on},
            .during = {{1, {off}}, {2, times(2, UndoOne{})}},
            .goOn = {0, 8}},
        {.name = "off, then a stop in a lower row",
            .song = held,
            .before = {on},
            .during = {{1, {off, stopBelow}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "off, then a stop in the top row",
            .song = held,
            .before = {on},
            .during = {{1, {off, stopAbove}}},
            .goOn = {8, 12},
            .haveEnded = {0}},
        {.name = "off, then the note ahead is cleared in a lower row",
            .song = ahead,
            .before = {on},
            .during = {{1, {off, clearSlots(0, slot(8, 8))}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "off, then the note ahead is cleared in the top row",
            .song = ahead,
            .before = {on},
            .during = {{1, {off, clearSlots(0, slot(0, 8))}}},
            .goOn = {8, 12},
            .haveEnded = {0}},
        {.name = "off, then the stop taken out of a lower row, and back with Undo",
            .song = heldUntilStop,
            .before = {on},
            .during = {{1, {off, clearSlots(0, slot(8, 8)), UndoOne{}}}},
            .haveEnded = {0, 8, 12}},
        {.name = "off and Undo, then a stop: the rows share it again",
            .song = held,
            .before = {on},
            .during = {{1, {off, UndoOne{}, stopBelow}}},
            .haveEnded = {0, 8, 12}},
        {.name = "off and Undo: the held notes go on",
            .song = held,
            .before = {on},
            .during = {{1, {off, UndoOne{}}}},
            .goOn = {0, 8, 12}},
        {.name = "off, Undo and Redo, then a stop in a lower row",
            .song = held,
            .before = {on},
            .during = {{1, {off, UndoOne{}, RedoOne{}, stopBelow}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "off, Undo and off again, then a stop in a lower row",
            .song = held,
            .before = {on},
            .during = {{1, {off}}, {2, {UndoOne{}, off, stopBelow}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "on and off before Play, then Undo and a stop: the rows share it again",
            .song = held,
            .before = {on, off},
            .during = {{1, {UndoOne{}, stopBelow}}},
            .haveEnded = {0, 8, 12}},
        {.name = "on and off before Play, then Undo and Redo, and a stop in a lower row",
            .song = held,
            .before = {on, off},
            .during = {{1, {UndoOne{}}}, {2, {RedoOne{}, stopBelow}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "the column that plays is taken out, then off, then a stop in a lower row",
            .song = song({pattern(0, {{{0, 0}, note(60)}}), pattern(1, {})},
                {column({{0, 0}, {2, 0}, {3, 0}}), column({{0, 1}}), column({{0, 0}, {2, 0}, {3, 0}})}),
            .before = {on},
            .during = {{1, {removeFromOrder(0), off, setSlot(1, {8, 8}, Stop{})}}},
            .haveEnded = {0, 8, 12},
            .endWithColumn = {0, 12}},
        {.name = "on and off undone, then on again, the column that plays taken out, and a stop",
            .song = song({pattern(0, {{{0, 0}, note(60)}}), pattern(1, {})},
                {column({{0, 0}, {2, 0}, {3, 0}}), column({{0, 1}}), column({{0, 0}, {2, 0}, {3, 0}})}),
            .before = {on, off},
            .during = {{1, {UndoOne{}, UndoOne{}, on, removeFromOrder(0), setSlot(1, {8, 8}, Stop{})}}},
            .haveEnded = {0, 8, 12}},
        {.name = "the same, and a new pattern gets the number of the copy",
            .song = song({pattern(0, {{{0, 0}, note(60)}}), pattern(1, {})},
                {column({{0, 0}, {2, 0}, {3, 0}}), column({{0, 1}}), column({{0, 0}, {2, 0}, {3, 0}})}),
            .before = {on},
            .during = {{1, {off}},
                {2, {UndoOne{}, removeFromOrder(0), addPatternIn({0, 1}), setSlot(1, {8, 8}, Stop{})}}},
            .haveEnded = {0, 8, 12}},
        {.name = "off and on undone, then on again, a new pattern with the number of the copy, and a stop",
            .song = held,
            .before = {on},
            .during = {{1, {off}}, {2, {UndoOne{}, UndoOne{}, on, addPatternIn({1, 1}), stopBelow}}},
            .haveEnded = {0, 8, 12}},
        {.name = "off, a stop in a lower row, then somebody puts the shared pattern back there, and on",
            .song = held,
            .before = {on},
            .during = {{1, {off, stopBelow, setInOrder({0, 2}, patternWithNumber(0))}}, {2, {on}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "a pattern put into two rows before Play, then off, and all of it undone",
            .song = thenNothing({{{0, 0}, note(60)}}),
            .before =
                {on, addPatternIn({0, 1}), setInOrder({0, 3}, patternWithNumber(2)), setSlot(0, {4, 8}, note(64))},
            .during = {{1, {off}}, {2, times(4, UndoOne{})}},
            .goOn = {0},
            .haveEnded = {4, 12}},
        {.name = "a pattern put in and taken out with Undo while its column plays, then off: a copy gets its number",
            .song = held,
            .before = {on},
            .during = {{1, {addPatternIn({0, 1}), setSlot(0, {4, 8}, note(64))}}, {2, {UndoOne{}, UndoOne{}, off}}},
            .goOn = {0, 8, 12},
            .haveEnded = {4}},
        {.name = "a pattern put into an empty row while it plays in another one, then off",
            .song = song({pattern(0, {{{0, 8}, note(60)}}), pattern(1, {})}, {column({{2, 0}}), column({{0, 1}})}),
            .before = {on},
            .during = {{1, {setInOrder({0, 0}, patternWithNumber(0)), off}}},
            .goOn = {8},
            .haveEnded = {0}},
        {.name = "a pattern put into two empty rows while it plays in another one, then off",
            .song = song({pattern(0, {{{0, 8}, note(60)}}), pattern(1, {})}, {column({{1, 0}}), column({{0, 1}})}),
            .before = {on, setInOrder({1, 0}, patternWithNumber(0)), clearSlots(1, SlotRect::wholeTrack(1))},
            .during = {{1, {setInOrder({0, 3}, patternWithNumber(0)), off}}},
            .goOn = {4},
            .haveEnded = {12}},
        {.name = "off, then somebody puts the copy of row 3 into row 2",
            .song = held,
            .before = {on},
            .during = {{1, {off, copyOfRow3IntoRow2, setSlot(0, {12, 8}, Stop{})}}},
            .goOn = {0},
            .haveEnded = {8, 12},
            .endWithColumn = {8}},
        {.name = "off, then somebody puts the copy of row 2 into the top row",
            .song = held,
            .before = {on},
            .during = {{1, {off, setSlot(0, {8, 8}, Stop{}), setInOrder({0, 0}, patternWithNumber(2))}}},
            .goOn = {12},
            .haveEnded = {0, 8},
            .endWithColumn = {0}},
        {.name = "somebody puts an old copy into the top row, and no switch waits",
            .song = held,
            .before = {on, off, stopBelow},
            .during = {{1, {setInOrder({0, 0}, patternWithNumber(2))}}},
            .goOn = {0, 12},
            .haveEnded = {8}},
        {.name = "somebody puts an old copy back into its row, and no switch waits",
            .song = held,
            .before = {on, off, stopBelow, setInOrder({0, 2}, patternWithNumber(0))},
            .during = {{1, {setInOrder({0, 2}, patternWithNumber(2))}}},
            .goOn = {0, 8, 12}},
        {.name = "somebody puts an old copy back into its row, and a switch waits",
            .song = held,
            .before = {on, off, stopBelow, setInOrder({0, 2}, patternWithNumber(0))},
            .during = {{1, {on, setInOrder({0, 2}, patternWithNumber(2))}}},
            .goOn = {0, 12},
            .haveEnded = {8},
            .endWithColumn = {8}},
    };
}

} // namespace lock_cases

inline std::vector<TrackLockCase> trackLockCases()
{
    const Command on = switchTrackLockOn(lock_cases::song({}, {}, 1).instruments.front());
    const Command off = switchTrackLockOff();
    std::vector<TrackLockCase> cases;
    for (const auto& group :
        {lock_cases::undoCases(on, off), lock_cases::editCases(on, off), lock_cases::splitCases(on, off)})
        cases.insert(cases.end(), group.begin(), group.end());
    return cases;
}

} // namespace iconsequence
