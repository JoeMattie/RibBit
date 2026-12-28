// Length and the speed of the LFO are two controls each: one for a time, and one for steps. Sync says which of them
// counts and is on the panel. A note keeps none that its own Sync has put out of use.

#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "synth/instruments/ControlTable.h"

#include <array>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct Synced {
    Control sync, asTime, inSteps;
    double time;
};
constexpr std::array<Synced, 2> bothKinds{{{Control::lengthSync, Control::lengthMs, Control::lengthSteps, 500},
                                           {Control::lfoSync, Control::lfoHz, Control::lfoSteps, 2}}};
constexpr double off = 0, on = 1, someSteps = 2;

std::string nameOf(Control control, int oscillator = 1)
{
    return ControlName{.owner = ControlName::Owner::instrument,
                       .number = 1,
                       .setting = std::string{controlInfo(control).id},
                       .oscillator = oscillator}
        .text();
}

ControlValue asStored(Control control, double value)
{
    return toStore(controlInfo(control), value);
}

struct SyncRig : SynthRig {
    SyncRig() : SynthRig(controlTable())
    {
        openPage();
        instrument.switchOscillator(1, true);
        instrument.openOscillator(0);
        armNote();
        stepsBefore = undoStepsIn(app.editor);
    }

    void set(Control control, double value)
    {
        instrument.set(controlInfo(control), value);
        settle();
    }
    /// As notes are in songs from before: all three values stand in it.
    void putLeftover(const Synced& kind)
    {
        for (const auto& [control, value] :
             {std::pair{kind.asTime, kind.time}, {kind.sync, on}, {kind.inSteps, someSteps}})
            REQUIRE(app.workspace.moveControl(*ControlName::from(nameOf(control)), asStored(control, value)));
        settle();
        REQUIRE(inArmedNote().size() == 3);
    }
    juce::Component& tileOf(Control control) { return *tile(controlInfo(control).id); }
    int newUndoSteps() { return undoStepsIn(app.editor) - stepsBefore; }

    int stepsBefore = 0;
};

} // namespace

TEST_CASE("Sync in an armed note takes out the value that does not count any more, in the same undo step")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        rig.set(kind.asTime, kind.time);
        const auto withTime = rig.inArmedNote();
        REQUIRE(withTime == ControlChanges{{nameOf(kind.asTime), asStored(kind.asTime, kind.time)}});

        rig.set(kind.sync, on);
        CHECK(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, on)}});
        CHECK(rig.newUndoSteps() == 2);
        rig.app.workspace.undo();
        CHECK(rig.inArmedNote() == withTime);
        rig.app.workspace.redo();

        rig.set(kind.inSteps, someSteps);
        CHECK(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, on)},
                                                  {nameOf(kind.inSteps), asStored(kind.inSteps, someSteps)}});
        rig.set(kind.sync, off);
        CHECK(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, off)}});
        CHECK(rig.newUndoSteps() == 4);
    }
}

TEST_CASE("Sync leaves everything else in the note, also the same control of another oscillator")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        rig.set(Control::cutoff, 400);
        for (const auto& other : bothKinds)
            rig.set(other.asTime, other.time);
        auto expected = rig.inArmedNote();
        rig.instrument.openOscillator(1);
        rig.set(kind.asTime, kind.time);
        REQUIRE(rig.inArmedNote().contains(nameOf(kind.asTime, 2)));
        rig.set(kind.sync, on);
        expected.emplace(nameOf(kind.sync, 2), asStored(kind.sync, on));
        CHECK(rig.inArmedNote() == expected);
    }
}

TEST_CASE("a value that counts stays in the note, also when it and Sync are the same as in the song")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        const auto usual = controlInfo(kind.asTime).defaultValue;
        rig.set(kind.asTime, usual);
        rig.set(kind.sync, off);
        CHECK(rig.inArmedNote() == ControlChanges{{nameOf(kind.asTime), asStored(kind.asTime, usual)},
                                                  {nameOf(kind.sync), asStored(kind.sync, off)}});
    }
}

TEST_CASE("a drag over Sync that comes back, or that Escape ends, leaves the note its value")
{
    for (const auto& kind : bothKinds)
        for (const bool withEscape : {false, true}) {
            CAPTURE(nameOf(kind.sync));
            CAPTURE(withEscape);
            SyncRig rig;
            rig.set(kind.asTime, kind.time);
            auto expected = rig.inArmedNote();
            HiddenWindow window{*rig.page};
            Pointer finger{rig.tileOf(kind.sync)};
            finger.press();
            finger.moveBy(0, -40);
            REQUIRE(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, on)}});
            if (withEscape) {
                CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
            } else {
                finger.moveBy(0, 40);
                expected.emplace(nameOf(kind.sync), asStored(kind.sync, off));
            }
            finger.release();
            rig.settle();
            CHECK(rig.inArmedNote() == expected);
            if (!withEscape)
                CHECK(rig.newUndoSteps() == 2);
        }
}

TEST_CASE("a value from before that does not count stays until somebody chooses Sync again, armed or not")
{
    for (const auto& kind : bothKinds)
        for (const bool isArmed : {true, false})
            for (const double chosen : {on, off}) {
                CAPTURE(nameOf(kind.sync));
                CAPTURE(isArmed);
                CAPTURE(chosen);
                SyncRig rig;
                rig.putLeftover(kind);
                rig.app.workspace.setArmed(false);
                rig.settle();
                rig.app.workspace.setArmed(isArmed);
                rig.set(Control::cutoff, 400);
                auto expected = rig.inArmedNote();
                REQUIRE(expected.size() == (isArmed ? 4 : 3)); // A note that is only selected takes no new control.

                const int steps = undoStepsIn(rig.app.editor);
                rig.set(kind.sync, chosen);
                expected.erase(nameOf(chosen == on ? kind.asTime : kind.inSteps));
                expected.insert_or_assign(nameOf(kind.sync), asStored(kind.sync, chosen));
                CHECK(rig.inArmedNote() == expected);
                CHECK(undoStepsIn(rig.app.editor) == steps + 1);
            }
}

TEST_CASE("in a note that is only selected, a drag over Sync gives the value back to the note and not to the song")
{
    for (const auto& kind : bothKinds)
        for (const bool withEscape : {false, true}) {
            CAPTURE(nameOf(kind.sync));
            CAPTURE(withEscape);
            SyncRig rig;
            rig.set(kind.asTime, kind.time);
            rig.set(kind.sync, off);
            rig.app.workspace.setArmed(false);
            rig.settle();
            const Song before = rig.app.editor.song();
            REQUIRE(rig.inArmedNote().size() == 2);

            HiddenWindow window{*rig.page};
            Pointer finger{rig.tileOf(kind.sync)};
            finger.press();
            finger.moveBy(0, -40);
            REQUIRE(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, on)}});
            if (withEscape)
                CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
            else
                finger.moveBy(0, 40);
            finger.release();
            rig.settle();
            CHECK(rig.app.editor.song() == before);
        }
}
