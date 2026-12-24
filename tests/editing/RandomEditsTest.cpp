// Long random runs of edits, undo and redo, compared slot by slot with a grid kept by hand.

#include "core/edit/Editor.h"
#include "core/edit/NoteLengths.h"
#include "core/edit/SlotCommands.h"
#include "tests/editing/PaperGrid.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr PatternId editedPattern{1};
constexpr int drumKit = 2;

using DragCommand = Command (*)(PatternId, const SlotRect&, SlotDistance);
constexpr DragCommand copyByDragging = copySlots;

/// One person at work: the real editor, and the same grid and undo list on paper.
class Session {
public:
    explicit Session(unsigned seed) : dice(seed), editor(songWithDrums()), grid(PaperGrid::from(pattern())) {}

    void step()
    {
        const int choice = between(0, 19);
        if (choice < 15)
            edit();
        else if (choice < 18)
            undo();
        else
            redo();
        REQUIRE(PaperGrid::from(pattern()) == grid);
        REQUIRE(restOfSong() == restAtFirst);
        REQUIRE(editor.canUndo() == !older.empty());
        REQUIRE(editor.canRedo() == !newer.empty());
    }

    void undoEverythingAndRedoIt()
    {
        while (!older.empty()) {
            undo();
            REQUIRE(PaperGrid::from(pattern()) == grid);
        }
        CHECK_FALSE(editor.canUndo());
        while (!newer.empty()) {
            redo();
            REQUIRE(PaperGrid::from(pattern()) == grid);
        }
        CHECK_FALSE(editor.canRedo());
    }

private:
    static Song songWithDrums()
    {
        Song song = makeNewSong();
        song.instruments.push_back({.name = "Drums", .isDrum = true, .controls = {}});
        song.instruments.push_back({.name = "Lead", .controls = {}});
        Pattern other;
        other.id = PatternId{2};
        writeTrack(other, 5, "= = . G2"); // Goes on with the notes at the end of the pattern before.
        writeTrack(other, 6, "C2 . stop D2~ break");
        song.patterns.push_back(other);
        return song;
    }

    const Pattern& pattern() const { return editor.song().patterns[0]; }
    /// The song without the slots that this test edits.
    Song restOfSong() const
    {
        Song rest = editor.song();
        rest.patterns[0].slots = {};
        return rest;
    }

    int between(int low, int high) { return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1)); }
    bool coin() { return between(0, 1) == 1; }
    SlotPosition anywhere() { return {between(0, 7), between(0, 31)}; }
    /// Empty when a few tries find none.
    template <typename Content>
    std::optional<SlotPosition> anySlotWith()
    {
        for (int tries = 0; tries < 50; ++tries)
            if (const SlotPosition slot = anywhere(); std::holds_alternative<Content>(pattern().at(slot)))
                return slot;
        return std::nullopt;
    }

    /// Often right after the slot before, so that notes get long tails.
    SlotPosition whereToType()
    {
        const bool goesOn = between(0, 3) > 0 && typedLast.step < 31;
        typedLast = goesOn ? SlotPosition{typedLast.track, typedLast.step + 1} : anywhere();
        return typedLast;
    }

    SlotRect anyRect()
    {
        if (between(0, 9) == 0)
            return SlotRect::wholePattern();
        const SlotPosition corner = anywhere();
        return {.track = corner.track, .step = corner.step, .tracks = between(1, 8 - corner.track),
            .steps = between(1, between(0, 2) == 0 ? 32 - corner.step : std::min(6, 32 - corner.step))};
    }

    Slot anySlot()
    {
        const int kind = between(0, 19);
        if (kind < 11)
            return Hold{};
        if (kind == 11)
            return PatternBreak{};
        if (kind < 14)
            return Empty{};
        return Note{Pitch{between(36, 120)}, InstrumentNumber{between(1, 3)}, Velocity{between(1, 127)}, coin()};
    }

    /// Makes the same change in both. `allowed` says whether the spec lets it happen.
    void change(const Command& command, const PaperGrid& next, bool allowed = true)
    {
        const Status status = editor.apply(command);
        const std::string message = status.ok() ? "" : status.error().message;
        CAPTURE(command.label);
        CAPTURE(message);
        CHECK(status.ok() == allowed);
        if (next == grid)
            return;
        older.push_back(grid);
        if (older.size() > 100)
            older.erase(older.begin());
        newer.clear();
        grid = next;
    }

    /// Fills the clipboard. It is checked here, because both grids paste from it later.
    void copy(const SlotRect& rect)
    {
        clipboard = copySlots(pattern(), rect);
        REQUIRE(grid.isCopiedBy(clipboard, rect));
    }

    void edit()
    {
        PaperGrid next = grid;
        const SlotRect rect = anyRect();
        const SlotPosition position = anywhere();
        switch (between(0, 29)) {
        case 0: {
            copy(rect);
            next.clear(rect);
            return change(cutSlots(editedPattern, rect), next);
        }
        case 1: {
            next.clear(rect);
            return change(clearSlots(editedPattern, rect), next);
        }
        case 2: return copy(rect);
        case 3: {
            if (clipboard.slots.empty())
                return;
            const bool gapsErase = coin();
            next.paste(position, clipboard, gapsErase);
            return change(
                pasteSlots(editedPattern, position, clipboard, {.gaps = gapsErase ? Gaps::erase : Gaps::keep}), next);
        }
        case 4: {
            const SlotDistance distance{between(-9, 9), between(-40, 40)}; // Often past an edge.
            const bool copies = coin();
            next.drag(rect, distance.tracks, distance.steps, copies);
            return change((copies ? copyByDragging : moveSlots)(editedPattern, rect, distance), next);
        }
        case 5: {
            const int semitones = between(-5, 5);
            const bool includeDrums = coin();
            const bool allowed = next.transpose(rect, semitones, includeDrums ? 0 : drumKit);
            return change(transposeSlots(editedPattern, rect, semitones, {.includeDrums = includeDrums}), next, allowed);
        }
        case 6: {
            const int presses = between(-40, 40);
            for (int press = 0; press < presses; ++press)
                next.rotateRight(rect);
            for (int press = 0; press > presses; --press)
                next.rotateLeft(rect);
            return change(rotateSlots(editedPattern, rect, presses), next);
        }
        case 7: {
            const int velocity = between(1, 127);
            next.setVelocity(rect, velocity);
            return change(setVelocity(editedPattern, rect, Velocity{velocity}), next);
        }
        case 8: {
            const bool glide = coin();
            next.setGlide(rect, glide);
            return change(setGlide(editedPattern, rect, glide), next);
        }
        case 9: {
            const int instrument = between(1, 3);
            next.setInstrument(rect, instrument);
            return change(setInstrumentOfNotes(editedPattern, rect, InstrumentNumber{instrument}), next);
        }
        case 10:
        case 11: {
            const SlotPosition cursor = coin() ? position : typedLast;
            const bool allowed = next.hold(cursor);
            return change(addHold(editedPattern, cursor), next, allowed);
        }
        case 12:
        case 13: {
            const auto note = anySlotWith<Note>();
            if (!note)
                return;
            const int steps = between(-3, 12); // Dragged to the left of the note, or far to the right.
            next.setLength(*note, steps);
            return change(setNoteLength(editedPattern, *note, steps), next);
        }
        case 14: {
            const auto note = anySlotWith<Note>();
            const auto emptySlot = anySlotWith<Empty>();
            if (!note || !emptySlot)
                return;
            next.copyWithTail(*note, *emptySlot);
            return change(copyNoteWithTail(editedPattern, *note, *emptySlot), next);
        }
        default: {
            const SlotPosition typed = whereToType();
            const Slot slot = anySlot();
            next.write(typed, slot);
            return change(setSlot(editedPattern, typed, slot), next);
        }
        }
    }

    void undo()
    {
        REQUIRE(editor.undo().has_value() == !older.empty());
        if (older.empty())
            return;
        newer.push_back(grid);
        grid = older.back();
        older.pop_back();
    }

    void redo()
    {
        REQUIRE(editor.redo().has_value() == !newer.empty());
        if (newer.empty())
            return;
        older.push_back(grid);
        grid = newer.back();
        newer.pop_back();
    }

    std::mt19937 dice;
    Editor editor;
    SlotBlock clipboard;
    SlotPosition typedLast;
    PaperGrid grid;
    Song restAtFirst = restOfSong();
    std::vector<PaperGrid> older;
    std::vector<PaperGrid> newer;
};

} // namespace

TEST_CASE("random edits with undo and redo always leave the grid the spec describes")
{
    for (unsigned seed = 1; seed <= 100; ++seed) {
        CAPTURE(seed);
        Session session(seed);
        for (int step = 0; step < 400; ++step)
            session.step();
        session.undoEverythingAndRedoIt();
    }
}
