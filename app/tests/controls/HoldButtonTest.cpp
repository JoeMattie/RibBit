#include "Rig.h"

namespace iconsequence::test {
namespace {

constexpr int lastStep = stepCount - 1;

struct HoldRig : Rig {
    explicit HoldRig(bool cursorMovesOn = false) { app.toggles.set(Toggle::moveCursorAfterNote, cursorMovesOn); }

    void hold() { app.workspace.enterHold(); }
    void holdAt(SlotPosition cursor)
    {
        app.workspace.tapSlot(cursor);
        hold();
    }

    bool isMark(int track, int step) const { return std::holds_alternative<Hold>(at(track, step)); }
    int marks() const
    {
        int count = 0;
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                count += isMark(track, step) ? 1 : 0;
        return count;
    }

    Workspace& workspace = app.workspace;
    Ear ear{app.workspace};
};

/// Presses Hold where there is no room, with the cursor set to move on and set to stay.
void checkRefused(void (*fill)(HoldRig&), SlotPosition cursor, const juce::String& reason)
{
    for (const bool cursorMovesOn : {false, true}) {
        CAPTURE(cursorMovesOn);
        HoldRig rig(cursorMovesOn);
        fill(rig);
        const Song before = rig.app.editor.song();
        rig.holdAt(cursor);
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.workspace.cursor() == cursor);
        CHECK(rig.ear.message == reason);
    }
}

} // namespace

TEST_CASE("Hold on an empty slot puts a mark there, and in no other selected slot")
{
    HoldRig rig;
    rig.workspace.select(SlotRect::spanning({1, 4}, {2, 8}));
    rig.hold();
    CHECK(rig.isMark(1, 4));
    CHECK(rig.marks() == 1);
    CHECK(rig.workspace.selection() == SlotRect::spanning({1, 4}, {2, 8}));
}

TEST_CASE("each press of Hold on a note makes it one step longer, and the cursor stays on it")
{
    HoldRig rig;
    rig.put(2, 5, noteWith(60));
    rig.workspace.tapSlot({2, 5});
    for (int press = 1; press <= 3; ++press) {
        rig.hold();
        CHECK(rig.isMark(2, 5 + press));
        CHECK(rig.marks() == press);
        CHECK(rig.workspace.cursor() == SlotPosition{2, 5});
    }
    CHECK(*rig.noteAt(2, 5) == noteWith(60));
    CHECK(rig.ear.message.isEmpty());

    rig.workspace.undo();
    CHECK(rig.marks() == 2); // Each press is an undo step of its own.
}

TEST_CASE("Hold on a mark puts the next one after that run, with a note before it or without")
{
    for (const bool hasNote : {false, true}) {
        HoldRig rig;
        if (hasNote)
            rig.put(0, 0, noteWith(60));
        else
            rig.put(0, 0, Hold{}); // Goes on with a note from the pattern before.
        for (const int step : {1, 2, 3})
            rig.put(0, step, Hold{});
        const int before = rig.marks();
        rig.holdAt({0, 1});
        CHECK(rig.isMark(0, 4));
        CHECK(rig.marks() == before + 1);
        CHECK(rig.workspace.cursor() == SlotPosition{0, 1});
    }
}

TEST_CASE("with the toggle on, the cursor goes to the step after the new mark, and from step 32 to step 1")
{
    HoldRig rig(true);
    rig.put(3, lastStep - 3, noteWith(60));
    rig.put(3, lastStep - 2, Hold{});
    rig.holdAt({3, lastStep - 3});
    CHECK(rig.isMark(3, lastStep - 1));
    CHECK(rig.workspace.cursor() == SlotPosition{3, lastStep});
    CHECK(rig.workspace.selection() == SlotRect::single({3, lastStep}));

    rig.hold();
    CHECK(rig.isMark(3, lastStep));
    CHECK(rig.workspace.cursor() == SlotPosition{3, 0});
}

TEST_CASE("typing a note and then Hold twice makes a note of three steps, wherever the cursor goes")
{
    for (const bool cursorMovesOn : {false, true}) {
        CAPTURE(cursorMovesOn);
        HoldRig rig(cursorMovesOn);
        rig.workspace.enterNote(Pitch(60));
        rig.hold();
        rig.hold();
        CHECK(rig.noteAt(0, 0));
        CHECK(rig.isMark(0, 1));
        CHECK(rig.isMark(0, 2));
        CHECK(rig.marks() == 2);
        CHECK(rig.workspace.cursor() == SlotPosition{0, cursorMovesOn ? 3 : 0});
    }
}

TEST_CASE("without room for a mark, Hold changes nothing and says why")
{
    const juce::String patternEnds =
        "The pattern ends here. To hold the note longer, put a hold on step 1 of the next pattern.";

    SUBCASE("a note is in the way")
    {
        const auto fill = [](HoldRig& rig) {
            rig.put(0, 4, noteWith(60));
            rig.put(0, 5, Hold{});
            rig.put(0, 6, noteWith(62));
        };
        checkRefused(fill, {0, 4}, "The next note is in the way.");
        checkRefused(fill, {0, 5}, "The next note is in the way.");
    }
    SUBCASE("a break on another track is in the way")
    {
        const auto fill = [](HoldRig& rig) {
            rig.put(0, 4, noteWith(60));
            rig.put(5, 5, PatternBreak{});
        };
        checkRefused(fill, {0, 4}, patternEnds);
    }
    SUBCASE("the pattern has no more steps")
    {
        checkRefused([](HoldRig& rig) { rig.put(0, lastStep, noteWith(60)); }, {0, lastStep}, patternEnds);
    }
    SUBCASE("the cursor is on a break")
    {
        checkRefused([](HoldRig& rig) { rig.put(0, 4, PatternBreak{}); }, {0, 4},
                     "A pattern break cannot be made longer.");
    }
}

TEST_CASE("when Hold fills the gap before leftover marks, the note grows by one step only")
{
    HoldRig rig;
    rig.put(0, 0, noteWith(60));
    rig.put(0, 2, Hold{});
    rig.put(0, 3, Hold{});
    rig.holdAt({0, 0});
    CHECK(rig.isMark(0, 1));
    CHECK(rig.marks() == 1);
    rig.workspace.undo();
    CHECK_FALSE(rig.isMark(0, 1));
    CHECK(rig.marks() == 2);
}

} // namespace iconsequence::test
