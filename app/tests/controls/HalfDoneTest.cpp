// What Clone and Select have in common: one press begins something, and until it ends all else waits as during a drag.

#include "Rig.h"

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
const Note note{.pitch = Pitch{60}};
constexpr SlotRect block{.track = 2, .step = 6, .tracks = 3, .steps = 4};

struct Button {
    std::string name;
    void (Workspace::*press)();
    bool (Workspace::*isOn)() const;
};
const Button cloneButton{"Clone", &Workspace::pressClone, &Workspace::isCloning};
const Button selectButton{"Select", &Workspace::pressSelect, &Workspace::isSelecting};
const std::vector buttons{cloneButton, selectButton};

/// Two columns, and three selected tracks of the first one with two notes in them.
struct TwoColumns : Rig {
    TwoColumns()
    {
        openTwoColumns();
        put(2, 6, note);
        put(4, 9, note);
        workspace.select(block);
    }

    void begin(const Button& button)
    {
        (workspace.*button.press)();
        REQUIRE(isOn(button));
    }
    bool isOn(const Button& button) const { return (workspace.*button.isOn)(); }
    std::shared_ptr<const Song> song() const { return app.editor.snapshot(); }

    Workspace& workspace = app.workspace;
};
} // namespace

TEST_CASE("Clone and Select begin with a press, and never run at once")
{
    TwoColumns rig;
    Ear ear(rig.workspace);
    const auto song = rig.song();
    CHECK_FALSE(rig.workspace.isHalfDone());
    for (const auto* next : {&cloneButton, &selectButton, &cloneButton}) {
        CAPTURE(next->name);
        const int changesBefore = ear.modeChanges;
        (rig.workspace.*next->press)();
        CHECK(ear.modeChanges > changesBefore); // Or no button would light up.
        for (const auto& button : buttons)
            CHECK(rig.isOn(button) == (button.name == next->name));
        CHECK(rig.workspace.isHalfDone());
        CHECK(rig.workspace.isDragging());
        CHECK_FALSE(rig.workspace.isGridHeld());
        CHECK(rig.workspace.selection() == block);
    }
    CHECK(rig.song() == song);
}

TEST_CASE("a second press on Clone puts the copy away, and one on Select selects the box between its corners")
{
    TwoColumns rig;
    Ear ear(rig.workspace);
    const auto song = rig.song();
    rig.begin(cloneButton);
    rig.workspace.pressClone();
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK_FALSE(rig.workspace.isDragging());
    CHECK(rig.workspace.selection() == block);

    rig.begin(selectButton);
    REQUIRE(rig.workspace.openSelection());
    CHECK(rig.workspace.openSelection()->from == rig.workspace.cursor());
    CHECK(rig.workspace.openSelection()->to == rig.workspace.cursor());
    for ([[maybe_unused]] const bool isSelectedAlready : {false, true}) {
        const int changesBefore = ear.modeChanges;
        rig.workspace.pressSelect();
        CHECK_FALSE(rig.workspace.isHalfDone());
        CHECK(ear.modeChanges > changesBefore);
        CHECK(rig.workspace.selection() == SlotRect::single({2, 6}));
        rig.workspace.pressSelect();
        REQUIRE(rig.workspace.isSelecting());
    }
    CHECK(rig.song() == song);
}

TEST_CASE("there is something to clone when a note or a stop is selected")
{
    struct Case {
        std::string name;
        Slot slot;
        bool canClone;
    };
    for (const auto& [name, slot, canClone] :
         {Case{"empty", Empty{}, false}, Case{"END", PatternBreak{}, false}, Case{"a stop", Stop{}, true},
          Case{"a note", note, true}}) {
        CAPTURE(name);
        Rig rig;
        rig.put(3, 3, slot);
        rig.app.workspace.select({.track = 1, .step = 1, .tracks = 4, .steps = 4});
        CHECK(rig.app.workspace.canClone() == canClone);
        rig.app.workspace.pressClone();
        CHECK(rig.app.workspace.isCloning() == canClone);
        rig.app.workspace.cancelHalfDone();
        rig.app.workspace.select(SlotRect::single({9, 9}));
        CHECK_FALSE(rig.app.workspace.canClone());
    }
}

TEST_CASE("Clone and Select do nothing while a finger holds the grid")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        TwoColumns rig;
        rig.workspace.setDragging(true);
        (rig.workspace.*button.press)();
        CHECK_FALSE(rig.workspace.isHalfDone());
        rig.workspace.setDragging(false);
        CHECK_FALSE(rig.workspace.isDragging());
        rig.begin(button);
    }
}

TEST_CASE("whatever takes the slots away from Clone and Select ends them and leaves the song alone")
{
    struct End {
        std::string name;
        std::function<void(TwoColumns&)> happens;
        SlotRect selection = block;
    };
    const std::vector<End> ends{
        {"cancelled", [](auto& rig) { rig.workspace.cancelHalfDone(); }},
        {"another column", [](auto& rig) { rig.workspace.goToPlace(1); }},
        {"another selection", [](auto& rig) { rig.workspace.selectTrack(); }, SlotRect::wholeTrack(2)},
        {"the cursor", [](auto& rig) { rig.workspace.select(SlotRect::single({2, 7})); }, SlotRect::single({2, 7})},
        {"another row", [](auto& rig) { rig.workspace.goToSlot({0, 2}); }, SlotRect::single({10, 6})},
    };
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true})
            for (const auto& end : ends) {
                CAPTURE(button.name);
                CAPTURE(isPlaying);
                CAPTURE(end.name);
                TwoColumns rig;
                if (isPlaying)
                    rig.workspace.togglePlay();
                rig.runSteps(2);
                const auto song = rig.song();
                rig.begin(button);
                rig.runSteps(2);
                CHECK(rig.isOn(button)); // Time alone does not end it.
                Ear ear(rig.workspace);
                end.happens(rig);
                CHECK_FALSE(rig.workspace.isHalfDone());
                CHECK_FALSE(rig.workspace.isDragging());
                CHECK(ear.modeChanges > 0);
                CHECK(rig.workspace.selection() == end.selection);
                CHECK(rig.song() == song);
            }
}

TEST_CASE("Clone and Select end when other patterns come into the column or another song is opened")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        TwoColumns rig;
        rig.begin(button);
        rig.addPlace(0, PatternId{1});
        CHECK(rig.isOn(button) == (rig.workspace.shownPlace() == 1)); // Only while the same column is on screen.
        rig.workspace.cancelHalfDone();

        rig.begin(button);
        rig.editOrder([&](auto& order) {
            order[static_cast<std::size_t>(rig.workspace.shownPlace())] = Column::with(PatternId{2});
        });
        CHECK_FALSE(rig.workspace.isHalfDone());

        rig.put(0, 0, note);
        rig.workspace.select(SlotRect::single({0, 0}));
        rig.begin(button);
        REQUIRE(rig.workspace.openSong(songWithFourPatterns()).ok());
        CHECK_FALSE(rig.workspace.isHalfDone());
    }
}

TEST_CASE("the screen stays at its column while Clone or Select is half done, and then catches up with the song")
{
    for (const auto& button : buttons)
        for (const bool isFinished : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isFinished);
            TwoColumns rig;
            rig.workspace.togglePlay();
            rig.runSteps(4);
            rig.begin(button);
            rig.playStepByStep(stepCount);
            REQUIRE(rig.workspace.playhead().place == 1);
            CHECK(rig.workspace.shownPlace() == 0);
            CHECK(rig.isOn(button));
            isFinished ? (rig.workspace.*button.press)() : rig.workspace.cancelHalfDone();
            CHECK(rig.workspace.shownPlace() == 1);
        }
}

TEST_CASE("keys sound but write nothing while Clone or Select is half done")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        TwoColumns rig;
        const auto held = rig.workspace.pressKey(Pitch{70}); // This one is written, and still down.
        rig.deliverChanges();
        rig.begin(button);
        const auto song = rig.song();
        rig.workspace.letGo(held);
        CHECK(rig.workspace.cursor() == SlotPosition{2, 6}); // It does not move on in the middle.
        CHECK(rig.isOn(button));
        rig.runSteps(8);

        const auto key = rig.workspace.pressKey(Pitch{64});
        CHECK(rig.run(2000) > 0.01f);
        rig.workspace.letGo(key);
        CHECK(rig.song() == song);
        CHECK(rig.isOn(button));

        rig.workspace.cancelHalfDone();
        rig.workspace.letGo(rig.workspace.pressKey(Pitch{64}));
        CHECK(rig.song() != song);
    }
}
