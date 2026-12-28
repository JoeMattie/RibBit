// What the pointer enters in a row without a pattern makes one there. Apart from that, everything has to go as it does
// in a row with a blank pattern, so each test does the same in both and compares them.

#include "TestGrid.h"

#include "core/edit/AutomationCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition original{1, 2};
constexpr int oneStep = 5513; // At 120 beats per minute.
const AutomationNote dull{.changes = {{"instrument.1.cutoff", 400.0}}};

// The first pattern has 8 steps, with a selected note and an automation note behind it.
struct RowGrid : test::TestGrid {
    RowGrid(const Song& song, PatternSide side, bool isPlaying)
    {
        REQUIRE(workspace.openSong(song).ok());
        settle();
        put(original, Note{.pitch = Pitch{50}});
        put({tracksInPattern - 1, 8}, PatternBreak{});
        REQUIRE(context.editor.apply(setAutomationNote(0, original, dull)).ok());
        settle();
        workspace.showSide(side);
        workspace.select(SlotRect::single(original));
        if (isPlaying)
            workspace.togglePlay();
        hear(2 * oneStep);
        before = context.editor.snapshot();
    }

    Workspace& workspace = context.workspace;
    std::shared_ptr<const Song> before;
};

struct Way {
    std::string what;
    void (*enter)(RowGrid&, SlotPosition there);
};

const std::vector<Way> ways{
    {"a double-click", [](RowGrid& t, SlotPosition there) { t.pressTwice(there); t.finger.release(); }},
    {"a drag", [](RowGrid& t, SlotPosition there) { t.drag(original, there); }},
    {"a drag that clones",
     [](RowGrid& t, SlotPosition there) {
         t.dragHolding(Mods::leftButtonModifier | Mods::ctrlModifier, original, there);
     }},
    {"a drag with the wheel pressed",
     [](RowGrid& t, SlotPosition there) {
         t.pressMiddle(original);
         t.finger.dragTo(t.centreOf(there));
         t.finger.release();
     }},
    {"a right click", [](RowGrid& t, SlotPosition there) { t.pressRight(there); t.finger.release(); }},
    {"Clone and a click",
     [](RowGrid& t, SlotPosition there) {
         t.workspace.pressClone();
         t.finger.moveWithNothingPressed(t.centreOf(there));
         t.tap(there);
     }},
    {"Copy and Paste with keys",
     [](RowGrid& t, SlotPosition there) {
         t.type(KeyPress{'c', Mods::commandModifier, 0});
         t.tap(there);
         t.type(KeyPress{'v', Mods::commandModifier, 0});
     }},
    {"Shift and an arrow",
     [](RowGrid& t, SlotPosition there) {
         for (int track = original.track; track < there.track; ++track)
             t.type(KeyPress{KeyPress::downKey, Mods::shiftModifier, 0});
         t.workspace.dropCarried(); // As letting go of Shift does.
     }},
};

// Two songs in which the same things happen.
struct BothSongs {
    BothSongs(PatternSide side, bool isPlaying)
        : without(std::make_unique<RowGrid>(songOf({.id = patternWithNumber(0)}), side, isPlaying)),
          blank(std::make_unique<RowGrid>(songWithFourPatterns(), side, isPlaying))
    {
    }

    template <typename Act>
    void inEach(Act act)
    {
        for (RowGrid* t : {without.get(), blank.get()}) {
            act(*t);
            t->settle();
        }
    }
    void checkLooksSame() const
    {
        const Workspace &one = without->workspace, &other = blank->workspace;
        CHECK(one.shownSlots() == other.shownSlots());
        CHECK(one.shownAutomation() == other.shownAutomation());
        CHECK(one.cursor() == other.cursor());
        CHECK(one.selection() == other.selection());
        CHECK(one.isHalfDone() == other.isHalfDone());
        CHECK(one.isDragging() == other.isDragging());
        const auto& grid = without->grid;
        CHECK(grid::changedAreas(grid.slotPlaces(), grid.shownPicture(), blank->grid.shownPicture()).isEmpty());
    }
    void checkSoundsSame(int steps)
    {
        const bool isSame = without->hear(steps * oneStep) == blank->hear(steps * oneStep);
        CHECK(isSame);
    }
    int patternsOnScreen() const
    {
        const auto patterns = without->workspace.shownPatterns().patterns;
        return static_cast<int>(std::ranges::count_if(patterns, [](const auto& id) { return id.has_value(); }));
    }

    std::unique_ptr<RowGrid> without, blank;
};
} // namespace

TEST_CASE("what the pointer or a key of the grid enters in a row without a pattern makes one, and one Undo takes both")
{
    for (const auto side : {PatternSide::notes, PatternSide::automation})
        for (const bool isPlaying : {false, true})
            for (const SlotPosition there : {SlotPosition{4, 5}, {15, 6}})
                for (const Way& way : ways) {
                    CAPTURE(way.what);
                    CAPTURE(static_cast<int>(side));
                    CAPTURE(isPlaying);
                    CAPTURE(there.track);
                    BothSongs songs{side, isPlaying};
                    songs.inEach([&](RowGrid& t) {
                        way.enter(t, there);
                        CHECK_FALSE(*t.context.editor.snapshot() == *t.before);
                    });
                    CHECK(songs.patternsOnScreen() == 2);
                    songs.checkLooksSame();
                    songs.checkSoundsSame(1);
                    songs.inEach([](RowGrid& t) { t.type(KeyPress{'z', Mods::commandModifier, 0}); });
                    CHECK(songs.patternsOnScreen() == 1);
                    CHECK(*songs.without->context.editor.snapshot() == *songs.without->before);
                    CHECK(*songs.blank->context.editor.snapshot() == *songs.blank->before);
                    songs.checkLooksSame();
                    songs.checkSoundsSame(8);
                }
}

TEST_CASE("a stop that is carried out of a note lands in a row without a pattern and makes one")
{
    test::TestGrid t;
    REQUIRE(t.context.workspace.openSong(songOf({.id = patternWithNumber(0)})).ok());
    t.settle();
    t.put(original, Note{});
    const auto before = t.context.editor.snapshot();
    t.pressMiddle(original);
    t.finger.dragTo(t.centreOf(original) + juce::Point{5.0f, 2.0f});
    t.finger.dragTo(t.centreOf({9, 7}));
    t.finger.release();
    CHECK(t.slots().at({9, 7}) == Slot{Stop{}});
    CHECK(t.context.workspace.shownColumn().at(2) == patternWithNumber(1));
    t.context.workspace.undo();
    CHECK(*t.context.editor.snapshot() == *before);
}

TEST_CASE("a pattern that comes into another row between two clicks does not keep them from being a double-click")
{
    test::TestGrid t;
    REQUIRE(t.context.workspace.openSong(songOf({.id = patternWithNumber(0)})).ok());
    t.settle();
    t.tap({1, 4});
    t.put({5, 0}, Note{}); // As a key does that is recorded there.
    t.finger.press(t.centreOf({1, 4}), 200);
    t.finger.release();
    CHECK(t.slots().at({1, 4}) == Slot{Stop{}});
}
