#include "WritingRig.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct SelectionRig : WritingRig {
    using WritingRig::WritingRig;

    void playChord(int count)
    {
        holdFingers(count);
        letGoOfFingers(count);
    }

    /// Such as "tracks 1 to 3, steps 5 to 5, cursor 1:5". All of them count from 1.
    std::string selected() const
    {
        const SlotRect now = workspace.selection();
        return "tracks " + std::to_string(now.track + 1) + " to " + std::to_string(now.track + now.tracks) +
               ", steps " + std::to_string(now.step + 1) + " to " + std::to_string(now.step + now.steps) +
               ", cursor " + cursor();
    }

    Workspace& workspace = app.workspace;
};

std::string oneStep(int firstTrack, int lastTrack, int step, int cursorTrack)
{
    const auto at = std::to_string(step);
    return "tracks " + std::to_string(firstTrack) + " to " + std::to_string(lastTrack) + ", steps " + at + " to " + at +
           ", cursor " + std::to_string(cursorTrack) + ":" + at;
}

} // namespace

TEST_CASE("when the keys are up, the selection is as tall as what they played, from every track and with every size")
{
    for (const bool hasAutoStep : {true, false})
        for (int track = 1; track <= trackCount; ++track)
            for (const int step : {1, 32})
                for (const int count : {1, 2, 3, 4}) {
                    CAPTURE(hasAutoStep);
                    CAPTURE(track);
                    CAPTURE(step);
                    CAPTURE(count);
                    SelectionRig rig(hasAutoStep);
                    rig.cursorOn(track, step);
                    rig.holdFingers(count);
                    CHECK(rig.selected() == oneStep(track, track, step, track)); // The frame waits for the last key.
                    rig.letGoOfFingers(count);

                    const int firstOfRow = (track - 1) / tracksInPattern * tracksInPattern + 1;
                    const int lastOfRow = firstOfRow + tracksInPattern - 1;
                    const bool goesRound = track + count - 1 > lastOfRow;
                    const int after = !hasAutoStep ? step : step == 32 ? 1 : step + 1;
                    CHECK(rig.selected() == oneStep(goesRound ? firstOfRow : track,
                                                    goesRound ? lastOfRow : track + count - 1, after, track));
                }
}

TEST_CASE("the next key or chord starts on the row of the lowest note, and the selection fits it when its keys are up")
{
    for (const bool hasAutoStep : {true, false}) {
        CAPTURE(hasAutoStep);
        const auto step = [&](int withAutoStep) { return hasAutoStep ? withAutoStep : 5; };
        SelectionRig rig(hasAutoStep);
        rig.cursorOn(3, 5);
        rig.playChord(3); // On tracks 3, 4 and 1.
        CHECK(rig.slotsOn(5) == "G-1 - C-1 E-1");
        CHECK(rig.selected() == oneStep(1, 4, step(6), 3));

        rig.touch(1, 50);
        CHECK(rig.selected() == oneStep(1, 4, step(6), 3)); // Still the one from before.
        CHECK(rig.slotsOn(step(6)) == (hasAutoStep ? "- - D-1 -" : "G-1 - D-1 E-1"));
        rig.lift(1);
        CHECK(rig.selected() == oneStep(3, 3, step(7), 3));

        rig.playChord(2);
        CHECK(rig.selected() == oneStep(3, 4, step(8), 3));
    }
}

TEST_CASE("without Auto step, the pitch buttons, Copy, Cut and Delete work on the whole chord that was played")
{
    SelectionRig rig(false);
    rig.put(3, 4, Note{.pitch = Pitch(74)}); // Not of the chord.
    rig.cursorOn(1, 5);
    rig.playChord(3);
    rig.workspace.transpose(12);
    CHECK(rig.slotsOn(5) == "C-2 E-2 G-2 D-3");
    rig.workspace.copy();
    rig.workspace.clear();
    CHECK(rig.slotsOn(5) == "- - - D-3");
    rig.workspace.undo();
    CHECK(rig.slotsOn(5) == "C-2 E-2 G-2 D-3");
    rig.workspace.cut();
    CHECK(rig.slotsOn(5) == "- - - D-3");
    rig.workspace.paste(); // At the cursor. After this, one slot is selected, as always.
    CHECK(rig.slotsOn(5) == "C-2 E-2 G-2 D-3");
    CHECK(rig.selected() == oneStep(1, 1, 6, 1));
}

TEST_CASE("a chord that goes round takes the slot between its notes into the selection")
{
    SelectionRig rig(false);
    rig.put(1, 4, Note{.pitch = Pitch(74)});
    rig.cursorOn(3, 5);
    rig.playChord(3);
    CHECK(rig.slotsOn(5) == "G-1 D-3 C-1 E-1");
    rig.workspace.clear();
    CHECK(rig.slotsOn(5) == "- - - -");
    CHECK(rig.selected() == oneStep(1, 4, 5, 3));
    rig.workspace.undo();
    CHECK(rig.slotsOn(5) == "G-1 D-3 C-1 E-1");
}

TEST_CASE("Stop note after a chord ends all of its notes, and the selection stays as tall")
{
    for (const int track : {1, 2, 3, 4})
        for (const int count : {1, 2, 3, 4}) {
            CAPTURE(track);
            CAPTURE(count);
            SelectionRig rig;
            rig.cursorOn(track, 5);
            rig.playChord(count);
            const bool goesRound = track + count - 1 > tracksInPattern;
            const int first = goesRound ? 1 : track;
            const int last = goesRound ? tracksInPattern : track + count - 1;
            for (const int step : {6, 7}) { // And once more, from where the first press has left it.
                CHECK(rig.selected() == oneStep(first, last, step, track));
                rig.workspace.enterStop();
                for (int one = 1; one <= tracksInPattern; ++one)
                    CHECK(std::holds_alternative<Stop>(rig.at(one - 1, step - 1)) == (one >= first && one <= last));
            }
            CHECK(rig.selected() == oneStep(first, last, 8, track));
        }
}

TEST_CASE("Stop note while the keys are held does the same as after they went up, whatever was selected before")
{
    const std::vector<SlotRect> selections{SlotRect::single({0, 4}), SlotRect::spanning({0, 4}, {3, 4}),
                                           SlotRect::spanning({0, 4}, {1, 9}), SlotRect::wholeTrack(2)};
    for (const bool hasAutoStep : {true, false})
        for (const auto& before : selections)
            for (const int count : {1, 2, 3, 4}) {
                CAPTURE(hasAutoStep);
                CAPTURE(before.track);
                CAPTURE(before.tracks);
                CAPTURE(before.steps);
                CAPTURE(count);
                SelectionRig held(hasAutoStep), up(hasAutoStep);
                for (auto* rig : {&held, &up}) {
                    rig->workspace.select(before);
                    rig->holdFingers(count);
                }
                held.workspace.enterStop();
                held.letGoOfFingers(count);
                up.letGoOfFingers(count);
                up.workspace.enterStop();
                CHECK(held.app.editor.song() == up.app.editor.song());
                CHECK(held.selected() == up.selected());
                CHECK(held.undoAll() == 2);
            }
}

TEST_CASE("keys fit the selection to what they played, also when a larger one was made by hand before")
{
    for (const bool hasAutoStep : {true, false}) {
        CAPTURE(hasAutoStep);
        SelectionRig rig(hasAutoStep);
        rig.workspace.select(SlotRect::spanning({1, 4}, {3, 9}));
        rig.touch(1, 48);
        CHECK(rig.selected() == "tracks 2 to 4, steps 5 to 10, cursor 2:5");
        rig.lift(1);
        CHECK(rig.selected() == oneStep(2, 2, hasAutoStep ? 6 : 5, 2));
    }
}

TEST_CASE("Step and Break after a chord work on the track of its lowest note")
{
    SelectionRig rig;
    rig.cursorOn(2, 5);
    rig.playChord(3);
    rig.workspace.enterBreak();
    CHECK(rig.slotsOn(6) == "- END - -");
    CHECK(rig.selected() == oneStep(2, 4, 6, 2));
    rig.workspace.stepBack();
    CHECK(rig.selected() == oneStep(2, 2, 5, 2));
}

TEST_CASE("what ends a chord while its keys are held leaves the selection as it is")
{
    const std::vector<std::pair<const char*, std::function<void(SelectionRig&)>>> events{
        {"a pitch button", [](auto& rig) { rig.workspace.transpose(12); }},
        {"Undo", [](auto& rig) { rig.workspace.undo(); }},
        {"Clone and back",
         [](auto& rig) {
             rig.workspace.pressClone();
             rig.workspace.pressClone();
         }}};
    for (const bool hasAutoStep : {true, false})
        for (const auto& [name, event] : events) {
            CAPTURE(hasAutoStep);
            CAPTURE(name);
            SelectionRig rig(hasAutoStep);
            rig.cursorOn(1, 5);
            rig.holdFingers(3);
            event(rig);
            rig.letGoOfFingers(3);
            CHECK(rig.selected() == oneStep(1, 1, 5, 1));
        }
}
