// Long random runs of edits, undo and redo, compared slot by slot with a grid kept by hand.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "tests/editing/PaperGrid.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int editedPlace = 0;
constexpr int drumKit = 2;

using DragCommand = Command (*)(int, const SlotRect&, SlotDistance);
constexpr DragCommand copyByDragging = copySlots;

/// One person at work: the real editor, and the same grid and undo list on paper.
class Session {
public:
    explicit Session(unsigned seed) : dice(seed), editor(songWithDrums()), grid(PaperGrid::from(slots())) {}

    void step()
    {
        const int choice = between(0, 19);
        if (choice < 15)
            edit();
        else if (choice < 18)
            undo();
        else
            redo();
        REQUIRE(PaperGrid::from(slots()) == grid);
        REQUIRE(restOfSong() == restAtFirst);
        REQUIRE(editor.canUndo() == !older.empty());
        REQUIRE(editor.canRedo() == !newer.empty());
    }

    void undoEverythingAndRedoIt()
    {
        while (!older.empty()) {
            undo();
            REQUIRE(PaperGrid::from(slots()) == grid);
        }
        CHECK_FALSE(editor.canUndo());
        while (!newer.empty()) {
            redo();
            REQUIRE(PaperGrid::from(slots()) == grid);
        }
        CHECK_FALSE(editor.canRedo());
    }

private:
    static Song songWithDrums()
    {
        Song song = songWithFourPatterns();
        song.instruments.push_back({.name = "Drums", .isDrum = true, .controls = {}});
        song.instruments.push_back({.name = "Lead", .controls = {}});
        song.patterns.push_back({.id = PatternId{5}});
        song.order.push_back(Column::with(PatternId{5}, 2));
        writeTrack(song, 1, 8, "C2 . stop D2~ break");
        return song;
    }

    SlotGrid slots() const { return slotsOf(editor.song(), editor.song().order[editedPlace]); }
    /// The song without the slots that this test edits.
    Song restOfSong() const
    {
        Song rest = editor.song();
        for (const auto& pattern : rest.order[editedPlace].patterns)
            rest.findPattern(*pattern)->slots = {};
        return rest;
    }

    int between(int low, int high) { return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1)); }
    bool coin() { return between(0, 1) == 1; }
    SlotPosition anywhere() { return {between(0, 15), between(0, 31)}; }

    SlotRect anyRect()
    {
        if (between(0, 9) == 0)
            return SlotRect::wholeGrid();
        const SlotPosition corner = anywhere();
        return {.track = corner.track, .step = corner.step, .tracks = between(1, 16 - corner.track),
            .steps = between(1, between(0, 2) == 0 ? 32 - corner.step : std::min(6, 32 - corner.step))};
    }

    Slot anySlot()
    {
        const int kind = between(0, 9);
        if (kind == 0)
            return Stop{};
        if (kind == 1)
            return PatternBreak{};
        if (kind == 2)
            return Empty{};
        return Note{Pitch{between(36, 120)}, InstrumentNumber{between(1, 3)}, Velocity{between(1, 127)}, coin()};
    }

    /// Makes the same change in both. `allowed` says whether the spec lets it happen.
    void change(const Command& command, const PaperGrid& next, bool allowed = true)
    {
        CHECK(editor.apply(command).ok() == allowed);
        if (next == grid)
            return;
        older.push_back(grid);
        if (older.size() > 200)
            older.erase(older.begin());
        newer.clear();
        grid = next;
    }

    /// Fills the clipboard. It is checked here, because both grids paste from it later.
    void copy(const SlotRect& rect)
    {
        clipboard = copySlots(slots(), rect);
        REQUIRE(grid.isCopiedBy(clipboard, rect));
    }

    void edit()
    {
        PaperGrid next = grid;
        const SlotRect rect = anyRect();
        const SlotPosition position = anywhere();
        switch (between(0, 12)) {
        case 0: {
            copy(rect);
            next.clear(rect);
            return change(cutSlots(editedPlace, rect), next);
        }
        case 1: {
            next.clear(rect);
            return change(clearSlots(editedPlace, rect), next);
        }
        case 2: return copy(rect);
        case 3: {
            if (clipboard.slots.empty())
                return;
            const bool gapsErase = coin();
            next.paste(position, clipboard, gapsErase);
            return change(
                pasteSlots(editedPlace, position, clipboard, {.gaps = gapsErase ? Gaps::erase : Gaps::keep}), next);
        }
        case 4: {
            const SlotDistance distance{between(-13, 13), between(-40, 40)}; // Often past an edge.
            const bool copies = coin();
            next.drag(rect, distance.tracks, distance.steps, copies);
            return change((copies ? copyByDragging : moveSlots)(editedPlace, rect, distance), next);
        }
        case 5: {
            const int semitones = between(-5, 5);
            const bool includeDrums = coin();
            const bool allowed = next.transpose(rect, semitones, includeDrums ? 0 : drumKit);
            return change(transposeSlots(editedPlace, rect, semitones, {.includeDrums = includeDrums}), next, allowed);
        }
        case 6: {
            const int presses = between(-40, 40);
            for (int press = 0; press < presses; ++press)
                next.rotateRight(rect);
            for (int press = 0; press > presses; --press)
                next.rotateLeft(rect);
            return change(rotateSlots(editedPlace, rect, presses), next);
        }
        case 7: {
            const int velocity = between(1, 127);
            next.setVelocity(rect, velocity);
            return change(setVelocity(editedPlace, rect, Velocity{velocity}), next);
        }
        case 8: {
            const bool glide = coin();
            next.setGlide(rect, glide);
            return change(setGlide(editedPlace, rect, glide), next);
        }
        case 9: {
            const int instrument = between(1, 3);
            next.setInstrument(rect, instrument);
            return change(setInstrumentOfNotes(editedPlace, rect, InstrumentNumber{instrument}), next);
        }
        default: {
            const Slot slot = anySlot();
            next.write(position, slot);
            return change(setSlot(editedPlace, position, slot), next);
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
