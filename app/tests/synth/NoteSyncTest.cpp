// Length and the speed of the LFO are two controls each: one for a time, and one for steps. Sync says which of them
// counts and is on the panel. A note keeps none that its own Sync has put out of use.

#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "core/edit/AutomationCommands.h"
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

TEST_CASE("a double click on Sync, or a triple one, leaves the note the value that counts again")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        rig.set(kind.asTime, kind.time);
        auto expected = rig.inArmedNote();
        expected.emplace(nameOf(kind.sync), asStored(kind.sync, off));
        auto& tile = rig.tileOf(kind.sync);
        Pointer mouse{tile};
        mouse.tap();
        REQUIRE(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, on)}});
        for (const int clicks : {2, 3}) {
            CAPTURE(clicks);
            mouse.press(tile.getLocalBounds().toFloat().getCentre(), clicks);
            mouse.release();
            rig.settle();
            CHECK(rig.inArmedNote() == expected);
        }
    }
}

TEST_CASE("a double click on Sync gives a note nothing that another one held")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        rig.set(kind.asTime, kind.time);
        auto& tile = rig.tileOf(kind.sync);
        Pointer mouse{tile};
        mouse.tap();
        rig.app.workspace.setArmed(false);
        rig.app.workspace.putAutomationNote({0, 8});
        rig.app.workspace.setArmed(true);
        rig.settle();
        REQUIRE(rig.inArmedNote().empty());
        mouse.press(tile.getLocalBounds().toFloat().getCentre(), 2);
        mouse.release();
        rig.settle();
        CHECK(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, off)}});
    }
}

TEST_CASE("a note that is full refuses Sync and keeps its value")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        ControlChanges full{{nameOf(kind.asTime), asStored(kind.asTime, kind.time)}};
        for (int number = 2; full.size() < mostChangesInNote; ++number)
            for (const Control control : {Control::cutoff, Control::resonance, Control::volume})
                if (full.size() < mostChangesInNote)
                    full.emplace("instrument." + std::to_string(number) + "." + std::string{controlInfo(control).id},
                                 asStored(control, controlInfo(control).defaultValue));
        auto& workspace = rig.app.workspace;
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), workspace.cursor(), {.changes = full})));
        rig.settle();
        REQUIRE(rig.inArmedNote() == full);
        const int steps = undoStepsIn(rig.app.editor);
        rig.set(kind.sync, on);
        CHECK(rig.inArmedNote() == full);
        CHECK(undoStepsIn(rig.app.editor) == steps);
    }
}

TEST_CASE("a value stays while another note switches back to it without one of its own")
{
    for (const auto& kind : bothKinds) {
        const auto back = std::pair{nameOf(kind.sync), asStored(kind.sync, off)};
        const struct {
            ControlChanges changes;
            bool stays;
        } cases[]{{{back}, true},
                  {{back, {nameOf(kind.asTime), asStored(kind.asTime, kind.time * 2)}}, false},
                  {{back, {nameOf(kind.asTime, 2), asStored(kind.asTime, kind.time)}}, true},
                  {{{nameOf(kind.sync), asStored(kind.sync, on)}}, false},
                  {{{nameOf(kind.sync, 2), asStored(kind.sync, off)}}, false}};
        for (const auto& other : cases) {
            CAPTURE(nameOf(kind.sync));
            CAPTURE(other.changes.size());
            CAPTURE(other.changes.begin()->first);
            SyncRig rig;
            rig.set(kind.asTime, kind.time);
            auto& workspace = rig.app.workspace;
            const SlotPosition later{3, 12};
            REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), later, {.changes = other.changes})));
            rig.settle();
            auto expected = rig.inArmedNote();
            if (!other.stays)
                expected.clear();
            expected.emplace(nameOf(kind.sync), asStored(kind.sync, on));
            const int steps = undoStepsIn(rig.app.editor);
            rig.set(kind.sync, on);
            CHECK(rig.inArmedNote() == expected);
            rig.set(kind.sync, on); // The same once more.
            CHECK(rig.inArmedNote() == expected);
            CHECK(undoStepsIn(rig.app.editor) == steps + 1);
        }
    }
}

namespace {

constexpr auto otherPattern = patternWithNumber(7);

void changeSong(SyncRig& rig, const std::function<void(Song&)>& change)
{
    const auto apply = [change](Song& song) -> Status {
        change(song);
        return Done{};
    };
    REQUIRE(rig.app.workspace.change({.label = "Test", .place = 0, .change = apply}));
    rig.settle();
}

void addPattern(Song& song, const ControlChanges& changes, const std::vector<int>& rows)
{
    song.patterns.push_back({.id = otherPattern, .automation = {{SlotPosition{2, 8}, {.changes = changes}}}});
    for (const int row : rows)
        song.order.push_back(Column::with(otherPattern, row));
}

} // namespace

TEST_CASE("a note in another pattern that switches back counts too, wherever its pattern stands in the song")
{
    for (const auto& kind : bothKinds) {
        const auto id = std::string{controlInfo(kind.sync).id};
        const struct {
            std::string sync; // As the pattern calls it. An own name depends on the row.
            std::vector<int> rows;
            bool stays;
        } cases[]{{nameOf(kind.sync), {0}, true},
                  {nameOf(kind.sync), {3, 3, 3}, true},
                  {"own_instrument.1." + id, {0}, true},
                  {"own_instrument.1." + id, {1}, false},
                  {"own_instrument.1." + id, {1, 1, 0}, true}};
        for (const auto& other : cases) {
            CAPTURE(other.sync);
            CAPTURE(other.rows.size());
            CAPTURE(other.rows.front());
            const auto rig = std::make_unique<SyncRig>();
            rig->set(kind.asTime, kind.time);
            const ControlChanges changes{{other.sync, asStored(kind.sync, off)}};
            changeSong(*rig, [&](Song& song) { addPattern(song, changes, other.rows); });
            rig->set(kind.sync, on);
            CHECK(rig->inArmedNote().contains(nameOf(kind.asTime)) == other.stays);
            CHECK(rig->inArmedNote().contains(nameOf(kind.sync)));
        }
    }
}

TEST_CASE("a note that switches back does not count in a pattern that has no place in the song")
{
    for (const auto& kind : bothKinds) {
        CAPTURE(nameOf(kind.sync));
        SyncRig rig;
        rig.set(kind.asTime, kind.time);
        changeSong(rig, [&](Song& song) { addPattern(song, {{nameOf(kind.sync), asStored(kind.sync, off)}}, {}); });
        rig.set(kind.sync, on);
        CHECK(rig.inArmedNote() == ControlChanges{{nameOf(kind.sync), asStored(kind.sync, on)}});
    }
}

TEST_CASE("Sync of one instrument has nothing to do with the same oscillator of another one")
{
    const auto of = [](int instrument, Control control) {
        return "instrument." + std::to_string(instrument) + "." + std::string{controlInfo(control).id};
    };
    for (const auto& kind : bothKinds)
        for (const int open : {1, 2})
            for (const int switched : {1, 2}) {
                CAPTURE(of(open, kind.sync));
                CAPTURE(switched);
                const auto rig = std::make_unique<SyncRig>();
                changeSong(*rig, [](Song& song) {
                    song.instruments.push_back(song.instruments.front());
                    song.instruments.back().sound = Identity{};
                });
                rig->instrument.open(open);
                rig->settle();
                rig->set(kind.asTime, kind.time);
                REQUIRE(rig->inArmedNote().contains(of(open, kind.asTime)));
                changeSong(*rig, [&](Song& song) {
                    addPattern(song, {{of(switched, kind.sync), asStored(kind.sync, off)}}, {0});
                });
                rig->set(kind.sync, on);
                CHECK(rig->inArmedNote().contains(of(open, kind.asTime)) == (open == switched));
                CHECK(rig->inArmedNote().contains(of(open, kind.sync)));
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
