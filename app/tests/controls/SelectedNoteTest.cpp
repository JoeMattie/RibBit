// What an automation note that is only selected does to the controls. ArmingTest.cpp has the armed one.

#include "Checks.h"
#include "Rig.h"

#include "core/edit/AutomationCommands.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <cmath>
#include <memory>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const ControlName cutoff = *ControlName::from("instrument.1.cutoff");
const ControlName resonance = *ControlName::from("instrument.1.resonance");
const ControlName trackVolume = *ControlName::from("track.7.volume");
constexpr SlotPosition place{1, 4}, another{6, 9}, empty{3, 3};

/// Three instruments, and the back is in view. No slot with a note is selected yet.
struct SelectedRig : Rig {
    SelectedRig()
    {
        for (int more = 0; more < 2; ++more)
            REQUIRE(workspace.change(addInstrument(app.editor.song().instruments.front())));
        workspace.setWriting(false);
        workspace.showSide(PatternSide::automation);
        workspace.tapSlot(empty);
        putNote(place, {{"instrument.1.cutoff", 400.0}, {"track.7.volume", 30.0}});
        rememberSong();
    }

    void putNote(SlotPosition slot, const ControlChanges& changes)
    {
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, {.changes = changes})));
        deliverChanges();
    }
    void rememberSong()
    {
        before = app.editor.snapshot();
        stepBefore = app.editor.undoStepNumber();
    }
    bool isSongUntouched() const
    {
        return app.editor.snapshot() == before && app.editor.undoStepNumber() == stepBefore;
    }

    bool showsTheSong() const
    {
        return !workspace.noteOnControls() && !workspace.valueInNote(cutoff) &&
               workspace.songOnControls() == app.editor.song();
    }
    bool showsTheNote() const
    {
        return workspace.valueInNote(cutoff) == ControlValue{400.0} &&
               workspace.songOnControls().tracks[6].volume == Volume{30};
    }
    ControlChanges changes() const { return workspace.shownAutomation().at(place).changes; }
    int instrument() const { return workspace.instrument().value(); }

    Workspace& workspace = app.workspace;
    std::shared_ptr<const Song> before;
    std::optional<std::size_t> stepBefore;
};

} // namespace

TEST_CASE("the controls show what a selected note changes, and the song stays as it is, with its Undo steps")
{
    SelectedRig rig;
    REQUIRE(rig.showsTheSong());
    const Ear ear{rig.workspace};
    rig.workspace.tapSlot(place);
    CHECK(rig.showsTheNote());
    CHECK_FALSE(rig.workspace.isArmed());
    CHECK_FALSE(rig.workspace.valueInNote(resonance));
    CHECK(ear.modeChanges > 0); // So that the panel shows it.
    CHECK(rig.isSongUntouched());

    rig.workspace.tapSlot(empty);
    CHECK(rig.showsTheSong());
    CHECK(rig.isSongUntouched());
}

TEST_CASE("the controls show the song again when another slot, several, the notes or another column are in view")
{
    struct Case {
        const char* what;
        void (*act)(Workspace&);
    };
    const std::vector<Case> cases{
        {"a step", [](Workspace& w) { w.stepForward(); }},
        {"a selection", [](Workspace& w) { w.select(SlotRect::spanning(place, {1, 6})); }},
        {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
        {"another column", [](Workspace& w) { w.showPlace(1); }},
        {"Clear", [](Workspace& w) { w.clear(); }},
        {"Undo of the note", [](Workspace& w) { w.undo(); }},
        {"Play", [](Workspace& w) { w.togglePlay(); }},
    };
    for (const auto& each : cases) {
        CAPTURE(each.what);
        Rig rig;
        rig.openTwoColumns();
        rig.put(0, 0, noteWith(60));
        Workspace& workspace = rig.app.workspace;
        workspace.setWriting(false);
        workspace.showSide(PatternSide::automation);
        workspace.tapSlot(place);
        REQUIRE(workspace.change(setAutomationNote(0, place, {.changes = {{"track.7.volume", 30.0}}})));
        REQUIRE(workspace.valueInNote(trackVolume));
        const Ear ear{workspace};
        each.act(workspace);
        CHECK_FALSE(workspace.valueInNote(trackVolume));
        CHECK(workspace.songOnControls() == rig.app.editor.song());
        CHECK(ear.modeChanges > 0);
        REQUIRE(workspace.moveControl(trackVolume, 45.0));
        CHECK(rig.app.editor.song().tracks[6].volume == Volume{45}); // It is the song's again.
    }
}

TEST_CASE("a selected note is on the controls again after Stop, and an armed one all the time")
{
    SelectedRig rig;
    rig.put(0, 0, noteWith(60));
    rig.workspace.tapSlot(place);
    rig.workspace.togglePlay();
    REQUIRE(rig.workspace.isPlaying());
    CHECK(rig.showsTheSong());
    rig.workspace.togglePlay();
    CHECK(rig.showsTheNote());
    rig.workspace.setArmed(true);
    rig.workspace.togglePlay();
    CHECK(rig.showsTheNote());
    rig.workspace.setArmed(false);
    CHECK(rig.showsTheSong());
}

TEST_CASE("moving a control that the selected note changes goes into the note, and any other one into the song")
{
    SelectedRig rig;
    rig.workspace.tapSlot(place);
    CHECK(rig.workspace.noteFor(cutoff));
    CHECK_FALSE(rig.workspace.noteFor(resonance));

    REQUIRE(rig.workspace.moveControl(trackVolume, 35.0));
    CHECK(rig.changes() == ControlChanges{{"instrument.1.cutoff", 400.0}, {"track.7.volume", 35.0}});
    CHECK(rig.app.editor.song().tracks == rig.before->tracks);
    rig.workspace.undo();
    CHECK(rig.showsTheNote());
    CHECK(rig.app.editor.song() == *rig.before);

    REQUIRE(rig.workspace.moveControl(resonance, 40.0));
    CHECK(rig.changes().size() == 2);
    CHECK(rig.app.editor.song().instruments.front().controls == ControlValues{{"resonance", 40.0}});
    CHECK(rig.showsTheNote());
}

TEST_CASE("a control that is taken out of the selected note belongs to the song again")
{
    SelectedRig rig;
    rig.workspace.tapSlot(place);
    rig.workspace.takeOutOfNoteAtCursor(trackVolume);
    CHECK_FALSE(rig.workspace.noteFor(trackVolume));
    CHECK(rig.workspace.songOnControls().tracks == rig.before->tracks);
    REQUIRE(rig.workspace.moveControl(trackVolume, 45.0));
    CHECK(rig.app.editor.song().tracks[6].volume == Volume{45});
    CHECK(rig.changes() == ControlChanges{{"instrument.1.cutoff", 400.0}});
}

TEST_CASE("each of two songs shows its own selected note, and comes back with the instrument that was open beside it")
{
    SelectedRig rig;
    rig.putNote(place, {{"instrument.2.cutoff", 400.0}});
    rig.workspace.tapSlot(place);
    REQUIRE(rig.instrument() == 2);
    rig.workspace.setInstrument(InstrumentNumber{3});
    rig.rememberSong();

    SongAside other{songWithFourPatterns()};
    const auto change = [&] {
        rig.workspace.swapSong(other);
        rig.deliverChanges();
    };
    change();
    CHECK_FALSE(rig.workspace.noteOnControls());
    CHECK(rig.workspace.songOnControls() == rig.app.editor.song());
    rig.workspace.showSide(PatternSide::automation); // The cursor is at the same place in both.
    rig.putNote(place, {{"track.7.volume", 30.0}});
    CHECK(rig.workspace.songOnControls().tracks[6].volume == Volume{30});
    change();
    CHECK(rig.instrument() == 3);
    CHECK(rig.workspace.valueInNote(*ControlName::from("instrument.2.cutoff")));
    CHECK_FALSE(rig.workspace.valueInNote(trackVolume));
    CHECK(rig.isSongUntouched());
    change();
    CHECK(rig.workspace.valueInNote(trackVolume));
}

TEST_CASE("a selected note opens the first instrument in its list, unless it changes the one that is open")
{
    SelectedRig rig;
    rig.putNote(another, {{"instrument.3.cutoff", 400.0}, {"instrument.2.cutoff", 400.0}, {"track.1.volume", 50.0}});
    const Ear ear{rig.workspace};
    rig.workspace.tapSlot(another);
    CHECK(rig.instrument() == 2);
    CHECK(ear.modeChanges > 0);
    CHECK(rig.workspace.nextNote(Pitch{60}).instrument == InstrumentNumber{2}); // The keys play what is on the panel.

    rig.workspace.setInstrument(InstrumentNumber{3});
    rig.workspace.tapSlot(empty);
    CHECK(rig.instrument() == 3);
    rig.workspace.tapSlot(another);
    CHECK(rig.instrument() == 3);

    rig.putNote({0, 0}, {{"track.1.volume", 50.0}});
    rig.workspace.tapSlot({0, 0});
    CHECK(rig.instrument() == 3);
}

TEST_CASE("an instrument that somebody opens beside a selected note stays open, until a tap on the note")
{
    SelectedRig rig;
    rig.put(0, 0, noteWith(60));
    rig.workspace.setInstrument(InstrumentNumber{2});
    rig.workspace.tapSlot(place);
    REQUIRE(rig.instrument() == 1);
    rig.workspace.setInstrument(InstrumentNumber{2});
    CHECK(rig.instrument() == 2);
    REQUIRE(rig.workspace.moveControl(trackVolume, 35.0));
    rig.deliverChanges();
    CHECK(rig.instrument() == 2);
    rig.workspace.togglePlay();
    rig.workspace.togglePlay();
    CHECK(rig.instrument() == 2);
    rig.workspace.tapSlot(place);
    CHECK(rig.instrument() == 1);
}

TEST_CASE("a note that somebody selects while the song plays opens its instrument after Stop")
{
    SelectedRig rig;
    rig.put(0, 0, noteWith(60));
    rig.workspace.setInstrument(InstrumentNumber{2});
    rig.workspace.togglePlay();
    REQUIRE(rig.workspace.isPlaying());
    rig.workspace.tapSlot(place);
    CHECK(rig.instrument() == 2);
    rig.workspace.togglePlay();
    CHECK(rig.instrument() == 1);
    CHECK(rig.showsTheNote());
}

TEST_CASE("a page that keeps its instrument, such as one where somebody types a name, goes to no other one")
{
    struct Keeper final : Workspace::Listener {
        bool keepsInstrument() const override { return true; }
    } keeper;
    SelectedRig rig;
    rig.workspace.setInstrument(InstrumentNumber{2});
    rig.workspace.addListener(&keeper);
    rig.workspace.tapSlot(place);
    CHECK(rig.instrument() == 2);
    CHECK(rig.showsTheNote());
    rig.workspace.removeListener(&keeper);
}

TEST_CASE("in Instrument Track Lock Mode, the panel goes to an instrument of the note and the cursor stays there")
{
    SelectedRig rig;
    REQUIRE(rig.workspace.change(switchTrackLockOn(rig.app.editor.song().instruments.front())));
    rig.workspace.showSide(PatternSide::automation);
    rig.putNote(another, {{"instrument.9.cutoff", 400.0}});
    rig.workspace.tapSlot(another);
    CHECK(rig.instrument() == 9);
    CHECK(rig.workspace.cursor() == another);
    rig.workspace.setInstrument(InstrumentNumber{5});
    CHECK(rig.instrument() == 5);
    CHECK(rig.workspace.cursor() == another);
    REQUIRE(rig.workspace.moveControl(trackVolume, 45.0));
    rig.deliverChanges();
    CHECK(rig.instrument() == 5);

    rig.workspace.tapSlot(empty);
    CHECK(rig.instrument() == empty.track + 1);
    rig.workspace.setInstrument(InstrumentNumber{5});
    CHECK(rig.workspace.cursor() == SlotPosition{4, empty.step});
}

TEST_CASE("the instrument that a note has opened stays open on the back, and new notes on the front get the one before")
{
    SelectedRig rig;
    rig.putNote(place, {{"instrument.2.cutoff", 400.0}});
    rig.putNote(another, {{"instrument.3.cutoff", 400.0}});
    rig.workspace.tapSlot(place);
    CHECK(rig.instrument() == 2);
    rig.workspace.tapSlot(empty);
    CHECK(rig.instrument() == 2);

    int wanted = 1;
    SUBCASE("nobody has chosen one") {}
    SUBCASE("another note has opened a third one")
    {
        rig.workspace.tapSlot(another);
        CHECK(rig.instrument() == 3);
    }
    SUBCASE("somebody has chosen another one")
    {
        wanted = 3;
        rig.workspace.setInstrument(InstrumentNumber{3});
    }
    SUBCASE("somebody has chosen the one that is open")
    {
        wanted = 2;
        rig.workspace.setInstrument(InstrumentNumber{2});
    }
    SUBCASE("somebody has chosen one, and then a note has opened another one")
    {
        wanted = 2;
        rig.workspace.setInstrument(InstrumentNumber{2});
        rig.workspace.tapSlot(another);
        CHECK(rig.instrument() == 3);
    }
    const Ear ear{rig.workspace};
    rig.workspace.showSide(PatternSide::notes);
    CHECK(rig.instrument() == wanted);
    CHECK(rig.workspace.nextNote(Pitch{60}).instrument == InstrumentNumber{wanted});
    CHECK(ear.modeChanges > 0);
}

TEST_CASE("each of two songs gets its own instrument back on its front")
{
    SelectedRig rig;
    rig.putNote(place, {{"instrument.2.cutoff", 400.0}});
    rig.workspace.tapSlot(place);
    REQUIRE(rig.instrument() == 2);
    SongAside other{songWithFourPatterns()};
    rig.workspace.swapSong(other);
    rig.deliverChanges();
    rig.workspace.setInstrument(InstrumentNumber{1});
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.showSide(PatternSide::notes);
    CHECK(rig.instrument() == 1);
    rig.workspace.swapSong(other);
    rig.deliverChanges();
    CHECK(rig.instrument() == 2);
    rig.workspace.showSide(PatternSide::notes);
    CHECK(rig.instrument() == 1);
}

TEST_CASE("the preview of a wave sounds like a song that has the values of the selected note")
{
    const ControlChanges changes{{"instrument.2.waveform", std::string{"pulse"}}, {"instrument.2.cutoff", 400.0}};
    const auto preview = [](Rig& rig) {
        const Note chosen{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
        rig.app.workspace.hearChosenWaveform(chosen);
        rig.deliverChanges();
        std::vector<float> left(4800), right(4800);
        rig.app.engine.process(left.data(), right.data(), 4800);
        return left;
    };
    const auto inNote = std::make_unique<SelectedRig>();
    inNote->putNote(place, changes);
    inNote->workspace.tapSlot(place);
    const auto inSong = std::make_unique<SelectedRig>();
    inSong->workspace.tapSlot({place.track, empty.step});
    for (const auto& [name, value] : changes)
        REQUIRE(inSong->workspace.change(setControl(*ControlName::from(name), value)));
    const auto one = preview(*inNote), other = preview(*inSong);
    float loudest = 0, furthest = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame) {
        loudest = std::max(loudest, std::abs(one[frame]));
        furthest = std::max(furthest, std::abs(one[frame] - other[frame]));
    }
    CHECK(loudest > 0.01f);
    CHECK(furthest < 0.0001f);
}
