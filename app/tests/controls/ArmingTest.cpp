#include "../Messages.h"
#include "Checks.h"
#include "Rig.h"

#include "controls/ControlsArea.h"
#include "controls/LeftShelf.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "synth/engine/SongAutomation.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const ControlName cutoff = *ControlName::from("instrument.1.cutoff");
constexpr SlotPosition place{1, 4};

/// Two automation notes, and the first of them is armed.
struct ArmedRig : Rig {
    ArmedRig()
    {
        workspace.showSide(PatternSide::automation);
        workspace.putAutomationNote({6, 9});
        workspace.putAutomationNote(place);
        workspace.setArmed(true);
        REQUIRE(workspace.isArmed());
        deliverChanges();
    }

    ControlChanges changes() const { return workspace.shownAutomation().at(place).changes; }

    Workspace& workspace = app.workspace;
};

} // namespace

TEST_CASE("only one slot on the automation side can be armed")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    const auto canArm = [&] {
        workspace.setArmed(true);
        const bool isArmed = workspace.isArmed();
        workspace.setArmed(false);
        CHECK(isArmed == workspace.canArm());
        return isArmed;
    };
    rig.put(0, 0, noteWith(60));
    CHECK_FALSE(canArm()); // The notes are in view.
    workspace.showSide(PatternSide::automation);
    CHECK(canArm()); // Nothing is written until a control moves.
    workspace.putAutomationNote({0, 0});
    CHECK(canArm());
    workspace.select(SlotRect::spanning({0, 0}, {0, 1}));
    CHECK_FALSE(canArm());
}

TEST_CASE("arming ends when the cursor, the selection, the side or the column changes, or when the note goes")
{
    struct Case {
        const char* what;
        void (*act)(Workspace&);
    };
    const std::vector<Case> cases{
        {"another slot", [](Workspace& w) { w.tapSlot({6, 9}); }},
        {"a step", [](Workspace& w) { w.stepForward(); }},
        {"a selection", [](Workspace& w) { w.select(SlotRect::spanning(place, {1, 6})); }},
        {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
        {"another column", [](Workspace& w) { w.showPlace(1); }},
        {"Clear", [](Workspace& w) { w.clear(); }},
        {"Undo of the note", [](Workspace& w) { w.undo(); }},
        {"Clone", [](Workspace& w) { w.pressClone(); }},
        {"Select", [](Workspace& w) { w.pressSelect(); }},
        {"the button", [](Workspace& w) { w.setArmed(false); }},
    };
    for (const auto& each : cases) {
        CAPTURE(each.what);
        Rig rig;
        rig.openTwoColumns();
        Workspace& workspace = rig.app.workspace;
        workspace.showSide(PatternSide::automation);
        workspace.putAutomationNote({6, 9});
        workspace.putAutomationNote(place);
        workspace.setArmed(true);
        REQUIRE(workspace.isArmed());
        Ear ear{workspace};
        each.act(workspace);
        CHECK_FALSE(workspace.isArmed());
        CHECK_FALSE(workspace.armedSlot());
        CHECK(ear.modeChanges > 0); // So that the button shows it.
        workspace.cancelHalfDone();
        REQUIRE(workspace.moveControl(*ControlName::from("track.2.volume"), 30.0));
        CHECK(rig.app.editor.song().tracks[1].volume == Volume{30}); // From now on it is the song's again.
    }
}

TEST_CASE("the armed note keeps its other changes, and an Undo step of a control leaves it armed")
{
    ArmedRig rig;
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.7.volume"), 30.0));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("master.volume"), 50.0));
    CHECK(rig.changes() == ControlChanges{{"master.volume", 50.0}, {"track.7.volume", 30.0}});
    rig.workspace.undo();
    CHECK(rig.workspace.isArmed());
    CHECK(rig.changes() == ControlChanges{{"track.7.volume", 30.0}});
    CHECK(rig.workspace.songOnControls().tracks[6].volume == Volume{30});
    CHECK(rig.workspace.songOnControls().masterVolume == rig.app.editor.song().masterVolume);
}

TEST_CASE("while a note is armed, the song goes on by itself and the screen stays with the note")
{
    Rig rig;
    rig.openTwoColumns();
    Workspace& workspace = rig.app.workspace;
    workspace.showSide(PatternSide::automation);
    workspace.putAutomationNote(place);
    workspace.setArmed(true);
    workspace.togglePlay();
    rig.playStepByStep(stepCount + 4);
    CHECK(workspace.shownPlace() == 0);
    CHECK(workspace.isArmed());
    workspace.setArmed(false);
    rig.playStepByStep(stepCount);
    CHECK(workspace.isPlaying());
}

TEST_CASE("Play plays the song itself, without the change of the armed note before its time")
{
    ArmedRig rig;
    rig.put(0, 0, noteWith(60));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.1.mute"), std::string{"on"}));
    rig.deliverChanges();
    rig.workspace.togglePlay();
    CHECK(rig.run(2 * Rig::framesPerStep) > 0.001f); // It is muted only on step 5, where the note stands.
}

TEST_CASE("a setting of an instrument gets only what a file keeps, in a note as well as in the song")
{
    ArmedRig rig;
    Ear ear{rig.workspace};
    const std::vector<std::pair<const char*, ControlValue>> wrong{{"cutoff", std::string{"low"}}, {"cutoff", 1.0},
        {"cutoff", 1e9}, {"waveform", 2.0}, {"waveform", std::string{"triangular"}}, {"length_ms", -5.0},
        {"no_such_setting", 1.0}};
    for (const bool isArmed : {true, false}) {
        rig.workspace.setArmed(isArmed);
        const Song before = rig.app.editor.song();
        for (const auto& [setting, value] : wrong) {
            CAPTURE(setting);
            ear.message.clear();
            CHECK_FALSE(rig.workspace.moveControl(
                {.owner = ControlName::Owner::instrument, .number = 1, .setting = setting}, value));
            CHECK(ear.message.isNotEmpty());
        }
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("an armed note is the same after saving and opening, whichever controls it has")
{
    ArmedRig rig;
    const SoundRules rules = soundRulesOf(controlTable());
    for (const ControlInfo& info : controlTable()) {
        const ControlName name{.owner = ControlName::Owner::instrument, .number = 1, .setting = std::string{info.id}};
        if (info.control == Control::arpeggio1 || !ControlName::from(name.text()))
            continue; // An automation note cannot change it.
        CAPTURE(name.setting);
        for (const double value : {valueAt(info, 0), valueAt(info, 0.37), valueAt(info, 1)}) {
            REQUIRE(rig.workspace.moveControl(name, toStore(info, value)));
            const auto text = songToText(rig.app.editor.song(), rules);
            REQUIRE(text.ok());
            const auto opened = songFromText(text.value(), rules);
            REQUIRE(opened.ok());
            CHECK(opened.value().song.patterns == rig.app.editor.song().patterns);
        }
    }
    CHECK(rig.changes().size() > 20);
}

TEST_CASE("Record writes no notes while the back is in view")
{
    ArmedRig rig;
    rig.workspace.setArmed(false);
    rig.workspace.setRecordOn(true);
    rig.workspace.togglePlay();
    CHECK_FALSE(rig.workspace.isRecording());
    const auto before = rig.workspace.shownSlots();
    rig.workspace.letGo(rig.workspace.pressKey(Pitch{60}));
    rig.runSteps(4);
    CHECK(rig.workspace.shownSlots() == before);
}

TEST_CASE("in Instrument Track Lock Mode, a control of the pattern's own track goes along with the pattern")
{
    ArmedRig rig;
    rig.workspace.setArmed(false);
    REQUIRE(rig.workspace.change(switchTrackLockOn(rig.app.editor.song().instruments.front())));
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.tapSlot(place);
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.isArmed());
    rig.workspace.setInstrument(InstrumentNumber{9}); // Such as on the Synth panel. It must not take the cursor away.
    CHECK(rig.workspace.isArmed());
    CHECK(rig.workspace.cursor() == place);
    CHECK(rig.workspace.instrument() == InstrumentNumber{9});
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.2.volume"), 30.0));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.9.volume"), 40.0));
    CHECK(rig.changes() == ControlChanges{{"track.2.volume", 30.0}, {"track.9.volume", 40.0}});
    const auto& written = rig.app.editor.song().patterns.front().automation.at(place).changes;
    CHECK(written == ControlChanges{{"own_track.2.volume", 30.0}, {"track.9.volume", 40.0}});
}

namespace {
struct ArmedPage : ArmedRig {
    ArmedPage()
    {
        const auto areas = layout::areaBounds();
        controls.setSize(areas.controls.getWidth(), areas.controls.getHeight());
        shelf.setSize(areas.shelf.getWidth(), areas.shelf.getHeight());
    }

    juce::StringArray listed()
    {
        juce::StringArray titles;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (child->getTitle().contains(": "))
                    titles.add(child->getTitle());
                search(*child);
            }
        };
        search(find<NoteChanges>(shelf, "This note changes"));
        return titles;
    }

    ControlsArea controls{app};
    LeftShelf shelf{app};
};
} // namespace

TEST_CASE("the Automation button turns the pattern over, and Arm stands where the velocity was")
{
    ArmedPage rig;
    auto& arm = find(rig.controls, "Arm automation note");
    auto& velocity = *find<juce::Slider>(rig.controls, "Velocity").getParentComponent();
    CHECK(arm.isVisible());
    CHECK(arm.getToggleState());
    CHECK(arm.getButtonText() == "Armed: move any control");
    CHECK_FALSE(velocity.isVisible());
    checkButtons(rig.controls);

    click(rig.controls, "Arm automation note");
    CHECK_FALSE(rig.workspace.isArmed());
    CHECK(arm.getButtonText() == "Arm this note");
    CHECK(arm.isEnabled());
    rig.workspace.tapSlot({0, 0});
    CHECK(arm.isEnabled());

    click(rig.controls, "Automation");
    CHECK(rig.workspace.side() == PatternSide::notes);
    CHECK_FALSE(arm.isVisible());
    CHECK(velocity.isVisible());
    CHECK_FALSE(find(rig.controls, "Automation").getToggleState());
    click(rig.controls, "Automation");
    CHECK(rig.workspace.side() == PatternSide::automation);
    CHECK(find(rig.controls, "Automation").getToggleState());
}

TEST_CASE("Automation and Arm are grey while Clone or Select waits on the back")
{
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        ArmedPage rig;
        (rig.workspace.*press)();
        REQUIRE(rig.workspace.isHalfDone());
        rig.deliverChanges();
        for (const char* title : {"Automation", "Arm automation note"}) {
            CAPTURE(title);
            CHECK_FALSE(find(rig.controls, title).isEnabled());
        }
        rig.workspace.cancelHalfDone();
        rig.deliverChanges();
        for (const char* title : {"Automation", "Arm automation note"}) {
            CAPTURE(title);
            CHECK(find(rig.controls, title).isEnabled());
        }
    }
}

TEST_CASE("the left shelf lists what the note changes, and takes one of them out")
{
    ArmedPage rig;
    CHECK(rig.listed().isEmpty());
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.7.volume"), 30.0));
    REQUIRE(rig.workspace.moveControl(cutoff, 400.0));
    rig.deliverChanges();
    CHECK(rig.listed() == juce::StringArray{"Instrument 1, Cutoff: 400 Hz", "Track 7, Volume: 30%"});
    CHECK_FALSE(find(rig.shelf, "Transpose up a semitone").isVisible());

    click(rig.shelf, "Take out Instrument 1, Cutoff");
    deliverMessages();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"track.7.volume", 30.0}});
    CHECK(rig.listed() == juce::StringArray{"Track 7, Volume: 30%"});
    CHECK(rig.workspace.isArmed());

    rig.workspace.setArmed(false); // The list is also there for a note that is only selected.
    CHECK(rig.listed().size() == 1);
    rig.workspace.tapSlot({6, 9});
    CHECK(rig.listed().isEmpty());
    rig.workspace.showSide(PatternSide::notes);
    CHECK(find(rig.shelf, "Transpose up a semitone").isVisible());
    CHECK_FALSE(find<NoteChanges>(rig.shelf, "This note changes").isVisible());
}

TEST_CASE("the list says in the open why a change may do nothing, and each line keeps its place and its button")
{
    ArmedPage rig;
    const auto put = [&](int fx, const Effect& effect) {
        rig.workspace.setArmed(false);
        REQUIRE(rig.workspace.change(setEffect(fx - 1, effect)));
        rig.workspace.setArmed(true);
        rig.deliverChanges();
    };
    const auto row = [&](const juce::String& title) -> juce::Component& {
        return find<juce::Component>(rig.shelf, title);
    };
    // Whether something is drawn below the name and the value, which every line has.
    const auto hasReason = [&](const juce::String& title) {
        const int usual = row("Track 7, Volume: 30%").getHeight();
        const auto picture = row(title).createComponentSnapshot(row(title).getLocalBounds());
        for (int y = usual; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                if (picture.getPixelAt(x, y).getAlpha() > 128)
                    return true;
        return false;
    };
    put(2, Reverb{});
    put(3, TrackFilter{});
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.7.volume"), 30.0));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.2.reverb.gap_steps"), 1.5));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.3.filter.cutoff"), 800.0));
    rig.deliverChanges();
    const juce::String gap{"FX 2 Reverb, Gap: 1.5 steps"}, cutoffThere{"FX 3 Filter, Cutoff: 800 Hz"};
    CHECK(rig.listed() == juce::StringArray{"Track 7, Volume: 30%", gap + " (only with Sync on)", cutoffThere});
    CHECK(hasReason(gap + " (only with Sync on)"));
    CHECK_FALSE(hasReason(cutoffThere));

    put(3, NoEffect{});
    const auto without = cutoffThere + " (no Filter in FX 3 now)";
    CHECK(rig.listed() == juce::StringArray{"Track 7, Volume: 30%", gap + " (only with Sync on)", without});
    CHECK(hasReason(without));
    int end = 0;
    for (const auto& title : rig.listed()) {
        CAPTURE(title.toStdString());
        CHECK(row(title).getY() == end);
        end = row(title).getBottom();
    }
    CHECK(row(without).getParentComponent()->getHeight() == end);
    click(rig.shelf, "Take out FX 3 Filter, Cutoff");
    deliverMessages();
    rig.deliverChanges();
    CHECK_FALSE(rig.changes().contains("effect.3.filter.cutoff"));

    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.2.reverb.gap_sync"), std::string{"on"}));
    rig.deliverChanges();
    CHECK(rig.listed().contains(gap)); // The note switches Sync by itself now.
    CHECK_FALSE(hasReason(gap));
}

TEST_CASE("the list gives a reason for a Gap only when the note itself does not switch Sync, also while the song plays")
{
    ArmedPage rig;
    rig.workspace.setArmed(false);
    REQUIRE(rig.workspace.change(setEffect(1, Reverb{})));
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.2.reverb.gap_steps"), 1.5));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.2.reverb.gap_sync"), std::string{"on"}));
    rig.deliverChanges();
    const juce::String gap{"FX 2 Reverb, Gap: 1.5 steps"}, sync{"FX 2 Reverb, Gap sync: On"};
    CHECK(rig.listed() == juce::StringArray{gap, sync});
    rig.workspace.togglePlay();
    rig.playStepByStep(2); // The note stands later.
    rig.workspace.setArmed(false);
    rig.deliverChanges();
    REQUIRE(rig.workspace.isPlaying());
    CHECK(rig.listed() == juce::StringArray{gap, sync});

    click(rig.shelf, "Take out FX 2 Reverb, Gap sync");
    deliverMessages();
    rig.deliverChanges();
    CHECK(rig.listed() == juce::StringArray{gap + " (only with Sync on)"});
}

TEST_CASE("the button that takes On of an effect out of a note says so, because the effect itself stays")
{
    ArmedPage rig;
    rig.workspace.setArmed(false);
    REQUIRE(rig.workspace.change(setEffect(2, TrackFilter{})));
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.3.filter.cutoff"), 800.0));
    REQUIRE(rig.workspace.moveControl(*ControlName::from("effect.3.filter.on"), std::string{"off"}));
    rig.deliverChanges();
    CHECK(rig.listed() == juce::StringArray{"FX 3 Filter: Off", "FX 3 Filter, Cutoff: 800 Hz"});
    click(rig.shelf, "Take out FX 3 Filter, On");
    deliverMessages();
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"effect.3.filter.cutoff", 800.0}});
    CHECK(rig.app.editor.song().effects[2] == Effect{TrackFilter{}});
}

TEST_CASE("the list has the name of a drawn wave, also after somebody has given it another one")
{
    ArmedPage rig;
    const auto draw = [&](const std::string& name) {
        rig.workspace.setArmed(false);
        REQUIRE(rig.workspace.change(
            setInstrumentControl(InstrumentNumber{1}, std::string{drawnWaveSetting}, DrawnWave{name, {0, 5'000}})));
        rig.deliverChanges();
    };
    draw("Hill");
    rig.workspace.setArmed(true);
    REQUIRE(rig.workspace.moveControl(*ControlName::from("instrument.1.waveform"), std::string{drawnWaveform}));
    rig.deliverChanges();
    CHECK(rig.listed() == juce::StringArray{"Instrument 1, Wave: Hill"});
    draw("Crooked hill");
    CHECK(rig.listed() == juce::StringArray{"Instrument 1, Wave: Crooked hill"});
}

TEST_CASE("tempo and shuffle stay while a note is armed, and a message says why")
{
    ArmedPage rig;
    Ear ear{rig.workspace};
    const Song before = rig.app.editor.song();
    find<juce::Label>(rig.controls, "Tempo number").setText("90", juce::sendNotificationSync);
    CHECK(ear.message.contains("Armed"));
    CHECK(find<juce::Label>(rig.controls, "Tempo number").getText() == "120");
    click(rig.controls, "Faster");
    find<juce::Label>(rig.controls, "Shuffle % number").setText("50", juce::sendNotificationSync);
    CHECK(find<juce::Label>(rig.controls, "Shuffle % number").getText() == "0");
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("Arm records only hand changes on the selected track and replays them after reopening")
{
    ArmedRig rig;
    auto& w = rig.workspace;
    const auto volume = *ControlName::from("track.3.volume");
    rig.editOrder([](auto& order) { order.push_back(Column::with(*order.front().at(2), 2)); });
    const Song before = rig.app.editor.song();
    w.selectWriteTrack(10);
    bool follow = false;
    SUBCASE("Follow records successive steps") { follow = true; }
    SUBCASE("without Follow the last value stays at the cursor") {}
    w.setRecordOn(follow);
    w.togglePlay();
    rig.run(1000);
    REQUIRE(w.playhead().step == 0);
    CHECK(rig.app.editor.song() == before);
    juce::Component slider;
    REQUIRE(w.moveControl(volume, 18.0, &slider));
    rig.runSteps(1);
    REQUIRE(w.playhead().step == 1);
    REQUIRE(w.moveControl(volume, 30.0, &slider));
    REQUIRE(w.moveControl(volume, 42.0, &slider));
    w.letGoOfSlider(&slider);
    w.togglePlay();
    const auto notes = w.shownAutomation();
    CHECK(notes.size() == (follow ? 4 : 3));
    const auto linked = automationOf(rig.app.editor.song(), rig.app.editor.song().order.back());
    CHECK(linked.at({10, follow ? 1 : 4}) == notes.at({10, follow ? 1 : 4}));
    CHECK(notes.at({10, follow ? 1 : 4}).glide == follow);
    if (follow)
        CHECK(notes.at({10, 0}).changes == ControlChanges{{"track.3.volume", 18.0}});
    CHECK(notes.at({10, follow ? 1 : 4}).changes == ControlChanges{{"track.3.volume", 42.0}});
    CHECK(rig.app.editor.song().tracks == before.tracks);
    const auto rules = soundRulesOf(controlTable());
    const auto text = songToText(rig.app.editor.song(), rules);
    REQUIRE(text.ok());
    w.undo();
    CHECK(rig.app.editor.song() == before);

    const auto opened = songFromText(text.value(), rules);
    REQUIRE(opened.ok());
    REQUIRE(w.openSong(opened.value().song).ok());
    w.togglePlay();
    rig.run(1000);
    const auto heard = [&] { return rig.app.engine.heardValues().at(automated::numberOf(volume).value()); };
    if (follow)
        CHECK(heard().value() == doctest::Approx(22.0f).epsilon(0.02));
    rig.runSteps(follow ? 1 : 4);
    CHECK(heard() == 42.0f);
}

TEST_CASE("Follow writes in the playing column even when the armed cursor stays in another")
{
    Rig rig;
    rig.openTwoColumns();
    auto& w = rig.app.workspace;
    w.showSide(PatternSide::automation);
    w.putAutomationNote({10, 4});
    w.setArmed(true);
    w.setRecordOn(true);
    const auto before = rig.app.editor.song();
    w.togglePlay();
    rig.playStepByStep(stepCount + 2);
    REQUIRE(w.playhead().place == 1);
    REQUIRE(w.shownPlace() == 0);
    CHECK(rig.app.editor.song() == before);
    const SlotPosition target{10, w.playhead().step};
    const auto volume = *ControlName::from("track.3.volume");
    CHECK_FALSE(w.moveControl(volume, -1.0));
    CHECK(rig.app.editor.song() == before);
    REQUIRE(w.moveControl(volume, 24.0));
    REQUIRE(w.moveControl(*ControlName::from("track.2.mute"), std::string{"on"}));
    REQUIRE(w.moveControl(volume, 37.0));
    const auto& song = rig.app.editor.song();
    CHECK(w.shownAutomation() == automationOf(before, before.order.front()));
    const auto notes = automationOf(song, song.order.back());
    REQUIRE(notes.contains(target));
    CHECK(notes.at(target).changes == ControlChanges{{"track.2.mute", std::string{"on"}}, {"track.3.volume", 37.0}});
    CHECK(song.tracks == before.tracks);
}

TEST_CASE("Follow changes Glide only where the moving fader owns the note")
{
    ArmedRig rig;
    auto& w = rig.workspace;
    const auto volume = *ControlName::from("track.3.volume");
    const AutomationNote other{.changes = {{"track.4.volume", 27.0}}};
    REQUIRE(w.change(setAutomationNote(0, {10, 1}, other)));
    REQUIRE(w.change(setAutomationNote(0, {10, 2}, {.changes = {{"track.3.volume", 10.0}}})));
    REQUIRE(w.change(setAutomationNote(0, {10, 3}, {.changes = other.changes, .glide = true})));
    w.selectWriteTrack(10);
    w.setRecordOn(true);
    w.togglePlay();
    rig.run(1000);
    juce::Component slider;
    for (int step = 0; step < 4; ++step) {
        REQUIRE(w.playhead().step == step);
        REQUIRE(w.moveControl(volume, 20.0 + step, &slider));
        if (step == 2)
            w.letGoOfSlider(&slider);
        rig.runSteps(1);
    }
    w.letGoOfSlider(&slider);
    w.togglePlay();
    const auto notes = w.shownAutomation();
    CHECK_FALSE(notes.at({10, 0}).glide);
    CHECK_FALSE(notes.at({10, 1}).glide);
    CHECK(notes.at({10, 2}).glide);
    CHECK(notes.at({10, 3}).glide);
    for (int step : {1, 3}) {
        auto expected = other.changes;
        expected.emplace("track.3.volume", 20.0 + step);
        CHECK(notes.at({10, step}).changes == expected);
    }
    REQUIRE(w.change(setGlideOfAutomation(0, SlotRect::single({10, 2}), false)));
    CHECK_FALSE(w.shownAutomation().at({10, 2}).glide);
}
