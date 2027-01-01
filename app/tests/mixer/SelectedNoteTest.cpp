// What the Mixer does with an automation note that is only selected. ArmedNoteTest.cpp has the armed one.

#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "PurpleEdge.h"
#include "core/edit/AutomationCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{5, 0}, another{5, 4}, empty{5, 8};

/// Two automation notes, and the first of them is selected.
struct SelectedMixer : MixerRig {
    SelectedMixer()
    {
        workspace.setWriting(false);
        workspace.showSide(PatternSide::automation);
        putNote(place, {{"track.3.volume", 40.0}, {"track.1.mute", std::string{"on"}}, {"master.volume", 60.0}});
        putNote(another, {{"track.3.volume", 20.0}, {"master.volume", 30.0}});
        workspace.tapSlot(place);
        deliverChanges();
        REQUIRE_FALSE(workspace.isArmed());
        before = app.editor.song();
    }

    void putNote(SlotPosition slot, const ControlChanges& changes)
    {
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, {.changes = changes})));
    }
    ControlValue changeAt(SlotPosition slot, const std::string& name) const
    {
        return workspace.shownAutomation().at(slot).changes.at(name);
    }
    /// The settings of the tracks, the effects and the Master are the ones from before.
    void checkSettingsStay() const
    {
        CHECK(app.editor.song().tracks == before.tracks);
        CHECK(app.editor.song().effects == before.effects);
        CHECK(app.editor.song().masterVolume == before.masterVolume);
    }

    Workspace& workspace = app.workspace;
    Song before;
};

// Whether the edge of a note and the ring of the keyboard can both be seen, in this order from outside. It looks at the
// middle of the left and of the right side, where no word is as close.
bool hasRingInsidePurple(juce::Component& control)
{
    constexpr int pixelsForUnit = 2, widest = 4 * pixelsForUnit, enough = 2;
    // With what stands beside it, because the frames of two keys of the Pumper meet.
    const auto picture =
        control.getParentComponent()->createComponentSnapshot(control.getBounds(), true, pixelsForUnit);
    const auto isSideRight = [&](int from, int way) {
        const auto drawnAt = [&](int step) { return picture.getPixelAt(from + way * step, picture.getHeight() / 2); };
        int step = 0;
        while (step < picture.getWidth() / 2 && !isNearPurple(drawnAt(step)))
            ++step; // A key of the Pumper has some room around its frame.
        int purple = 0, ring = 0;
        for (const int end = step + widest; step < end; ++step) {
            purple += ring == 0 && isNearPurple(drawnAt(step)) ? 1 : 0;
            ring += isNear(drawnAt(step), look::colour::focus) ? 1 : 0;
        }
        return purple >= enough && ring >= enough;
    };
    return isSideRight(0, 1) && isSideRight(picture.getWidth() - 1, -1);
}

} // namespace

TEST_CASE("the mixer shows what a selected note changes, and the song again when another slot is selected")
{
    SelectedMixer rig;
    CHECK(rig.fader("Track 3").volume().value() == 40);
    CHECK(rig.number("Track 3").getText() == "40");
    CHECK(rig.fader("Track 4").volume().value() == startVolume);
    CHECK(rig.fader("Master").volume().value() == 60);
    CHECK(rig.button(1, "mute").getToggleState());
    CHECK(rig.app.editor.song() == rig.before);

    rig.workspace.tapSlot(empty);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("faders and MUTE that a selected note changes go into the note, and the others into the song")
{
    SelectedMixer rig;
    FaderMouse{rig.fader("Track 3")}.turnWheel(1);
    CHECK(rig.changeAt(place, "track.3.volume") == ControlValue{41.0});
    rig.number("Master").setText("55", juce::sendNotificationSync);
    CHECK(rig.changeAt(place, "master.volume") == ControlValue{55.0});
    click(rig.board(), "Track 1 mute");
    CHECK(rig.changeAt(place, "track.1.mute") == ControlValue{std::string{"off"}});
    rig.checkSettingsStay();
    CHECK(rig.workspace.shownAutomation().at(place).changes.size() == 3);

    FaderMouse{rig.fader("Track 4")}.turnWheel(1);
    CHECK(rig.track(3) == startVolume + 1);
    click(rig.board(), "Track 2 mute");
    CHECK(rig.settings(1).mute);
    FaderMouse{rig.send(3, 1)}.drag(-105.0f);
    CHECK(rig.settings(2).sends[0] == Volume{50});
    CHECK(rig.workspace.shownAutomation().at(place).changes.size() == 3);
}

TEST_CASE("a send that a selected note changes shows the value of the note, and goes into it")
{
    SelectedMixer rig;
    REQUIRE(rig.workspace.moveControl(*ControlName::from("track.4.send_1"), 90.0));
    rig.putNote(place, {{"track.4.send_1", 40.0}, {"track.5.send_2", 30.0}}); // Nothing stands in FX 2.
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    CHECK(rig.send(4, 1).amount() == 40);
    CHECK(rig.send(4, 1).isInNote());
    CHECK(rig.send(5, 2).amount() == 30);
    CHECK_FALSE(rig.send(5, 1).isInNote());

    FaderMouse{rig.send(4, 1)}.turnWheel(1);
    CHECK(rig.changeAt(place, "track.4.send_1") == ControlValue{41.0});
    rig.checkSettingsStay();

    rig.workspace.tapSlot(empty);
    rig.deliverChanges();
    CHECK(rig.send(4, 1).amount() == 90);
    CHECK_FALSE(rig.send(4, 1).isInNote());
    CHECK(rig.send(5, 2).amount() == 0);
}

TEST_CASE("a setting of an effect that a selected note changes goes into the note, and the others into the song")
{
    SelectedMixer rig;
    rig.add("Filter", 2);
    rig.putNote(place, {{"effect.2.filter.cutoff", 400.0}, {"effect.3.filter.cutoff", 500.0}}); // FX 3 is empty.
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    auto& cutoff = rig.setting(2, "Cutoff", "Filter");
    auto& resonance = rig.setting(2, "Resonance", "Filter");
    CHECK(cutoff.getTextFromValue(cutoff.getValue()) == "400 Hz");
    CHECK(cutoff.isInNote());
    CHECK_FALSE(resonance.isInNote());
    CHECK_FALSE(rig.setting(3, "Cutoff", "Filter").isInNote());

    FaderMouse{cutoff}.turnWheel(1);
    CHECK(std::get<double>(rig.changeAt(place, "effect.2.filter.cutoff")) > 400);
    rig.checkSettingsStay();
    CHECK(rig.changeAt(place, "effect.3.filter.cutoff") == ControlValue{500.0});

    // What the note shows does not get into the song along with something else.
    auto expected = std::get<TrackFilter>(mixer::kindOf(TrackFilter{})->usual); // As it came from the list.
    FaderMouse{resonance}.turnWheel(1);
    expected.resonance = Resonance{expected.resonance.value() + 1};
    CHECK(rig.app.editor.song().effects[1] == Effect{expected});
    click(*rig.panel, "FX 2 Filter High");
    expected.type = TrackFilter::Type::high;
    CHECK(rig.app.editor.song().effects[1] == Effect{expected});

    rig.workspace.tapSlot(empty);
    rig.deliverChanges();
    CHECK(cutoff.getTextFromValue(cutoff.getValue()) == "1 kHz");
    CHECK_FALSE(cutoff.isInNote());
}

TEST_CASE("a slider of every pedal has the purple edge while a selected note changes it, and goes into the note")
{
    SelectedMixer rig; // FX 1 is a delay already.
    rig.add("Filter", 2);
    rig.add("Compressor", 3);
    rig.add("Reverb", 4);
    REQUIRE(rig.workspace.change(setEffect(4, Reverb{.gapSync = true})));
    REQUIRE(rig.workspace.change(setEffect(5, TubeDrive{})));
    REQUIRE(rig.workspace.change(setEffect(6, Gate{})));
    REQUIRE(rig.workspace.change(setEffect(7, Fuzz{})));
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    struct Case {
        int number;
        juce::String kind, changed, other;
        std::string control;
        double value, withOneNotchMore;
    };
    const std::vector<Case> cases{{1, "Delay", "Repeats", "Volume", "effect.1.delay.repeats", 20.0, 21.0},
                                  {2, "Filter", "Resonance", "Cutoff", "effect.2.filter.resonance", 20.0, 21.0},
                                  {3, "Compressor", "Threshold", "Gain", "effect.3.compressor.threshold", -20.0, -19.0},
                                  {3, "Compressor", "Ratio", "Attack", "effect.3.compressor.ratio", 6.0, 6.5},
                                  {4, "Reverb", "Length", "Volume", "effect.4.reverb.length_ms", 2000.0, 2100.0},
                                  {4, "Reverb", "Gap", "Volume", "effect.4.reverb.gap_ms", 40.0, 45.0},
                                  {5, "Reverb", "Gap", "Volume", "effect.5.reverb.gap_steps", 1.5, 1.6},
                                  {6, "Tube drive", "Drive", "Volume", "effect.6.tube_drive.drive", 20.0, 21.0},
                                  {6, "Tube drive", "Volume", "Tone", "effect.6.tube_drive.volume", -3.0, -2.5},
                                  {7, "Gate", "Threshold", "Hold", "effect.7.gate.threshold", -30.0, -29.0},
                                  {7, "Gate", "Hold", "Release", "effect.7.gate.hold_ms", 100.0, 110.0},
                                  {7, "Gate", "Range", "Sidechain", "effect.7.gate.range", 12.0, 13.0},
                                  {7, "Gate", "Sidechain", "Range", "effect.7.gate.sidechain", 0.0, 1.0},
                                  {8, "Fuzz", "Fuzz", "Volume", "effect.8.fuzz.fuzz", 20.0, 21.0}};
    for (const auto& each : cases) {
        CAPTURE(each.control);
        auto& slider =
            each.changed == "Gap" ? gapOf(rig, each.number) : rig.setting(each.number, each.changed, each.kind);
        if (each.changed == "Volume")
            REQUIRE(rig.panel->rowOverControls().isParentOf(&slider));
        else
            REQUIRE(dynamic_cast<mixer::PedalSlider*>(&slider) != nullptr);
        CHECK_FALSE(isPurple(slider));
        rig.putNote(place, {{each.control, each.value}});
        rig.deliverChanges();
        CHECK(isPurple(slider));
        CHECK_FALSE(isPurple(rig.setting(each.number, each.other, each.kind)));

        FaderMouse{slider}.turnWheel(1);
        CHECK(rig.changeAt(place, each.control) == ControlValue{each.withOneNotchMore});
        CHECK(rig.app.editor.song().effects == rig.before.effects);
    }
}

TEST_CASE("On and the type of a filter that a selected note changes go into the note")
{
    SelectedMixer rig;
    rig.add("Filter", 2);
    rig.putNote(place, {{"effect.2.filter.on", std::string{"off"}}, {"effect.2.filter.type", std::string{"band"}}});
    rig.deliverChanges();
    rig.before = rig.app.editor.song();
    CHECK_FALSE(rig.effectButton("FX 2 on").getToggleState());
    CHECK(rig.effectButton("FX 1 on").getToggleState());
    CHECK(rig.effectButton("FX 2 Filter Band").getToggleState());
    CHECK_FALSE(rig.effectButton("FX 2 Filter Low").getToggleState());

    const auto hasPurpleEdge = [&](const juce::String& name) { return isPurple(rig.effectButton(name)); };
    CHECK(hasPurpleEdge("FX 2 on"));
    CHECK_FALSE(hasPurpleEdge("FX 1 on"));
    CHECK(hasPurpleEdge("FX 2 Filter Band"));
    CHECK_FALSE(hasPurpleEdge("FX 2 Filter Low"));

    click(*rig.panel, "FX 2 on");
    CHECK(rig.changeAt(place, "effect.2.filter.on") == ControlValue{std::string{"on"}});
    click(*rig.panel, "FX 2 Filter High");
    CHECK(rig.changeAt(place, "effect.2.filter.type") == ControlValue{std::string{"high"}});
    rig.checkSettingsStay();
    rig.deliverChanges();
    CHECK(hasPurpleEdge("FX 2 Filter High"));
    CHECK_FALSE(hasPurpleEdge("FX 2 Filter Band"));

    click(*rig.panel, "FX 1 on");
    CHECK_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
}

TEST_CASE("the foot switch of every pedal and Sync have the purple edge while a selected note changes them")
{
    SelectedMixer rig; // FX 1 is a delay already.
    rig.add("Filter", 2);
    rig.add("Compressor", 3);
    REQUIRE(rig.workspace.change(setEffect(3, Reverb{.gapSync = true})));
    REQUIRE(rig.workspace.change(setEffect(4, TubeDrive{})));
    REQUIRE(rig.workspace.change(setEffect(5, Gate{})));
    REQUIRE(rig.workspace.change(setEffect(6, Fuzz{})));
    rig.deliverChanges();
    for (const auto& [name, title] : std::vector<std::pair<std::string, juce::String>>{
             {"effect.1.delay.on", "FX 1 on"},
             {"effect.2.filter.on", "FX 2 on"},
             {"effect.3.compressor.on", "FX 3 on"},
             {"effect.4.reverb.on", "FX 4 on"},
             {"effect.4.reverb.gap_sync", "FX 4 Reverb Gap sync"},
             {"effect.5.tube_drive.on", "FX 5 on"},
             {"effect.6.gate.on", "FX 6 on"},
             {"effect.7.fuzz.on", "FX 7 on"},
         }) {
        CAPTURE(name);
        auto& button = rig.effectButton(title);
        CHECK_FALSE(isPurple(button));
        rig.putNote(place, {{name, std::string{"off"}}});
        rig.deliverChanges();
        CHECK(isPurple(button));
        CHECK_FALSE(button.getToggleState());
        rig.workspace.tapSlot(empty);
        rig.deliverChanges();
        CHECK_FALSE(isPurple(button));
        CHECK(button.getToggleState());
        rig.workspace.tapSlot(place);
        rig.deliverChanges();
    }
}

TEST_CASE("a control of a pedal that a note changes and that has the keyboard shows both edges, one inside the other")
{
    SelectedMixer rig; // FX 1 is a delay already.
    int effect = 1;
    for (const Effect& each : std::vector<Effect>{TrackFilter{}, Compressor{}, Reverb{}, Eq{}, Pumper{}})
        REQUIRE(rig.workspace.change(setEffect(effect++, each)));
    rig.putNote(place, {{"effect.1.delay.repeats", 20.0},
                        {"effect.1.delay.on", std::string{"on"}},
                        {"effect.2.filter.cutoff", 500.0},
                        {"effect.2.filter.type", std::string{"high"}},
                        {"effect.2.filter.slope", std::string{"24"}},
                        {"effect.2.filter.shape", std::string{"ramp"}},
                        {"effect.2.filter.follow", 50.0},
                        {"effect.3.compressor.threshold", -20.0},
                        {"effect.4.reverb.length_ms", 2000.0},
                        {"effect.4.reverb.gap_sync", std::string{"off"}},
                        {"effect.5.eq.band.1.gain", 3.0},
                        {"effect.5.eq.band.2.q", 3.0},
                        {"effect.6.pumper.hold", 30.0},
                        {"effect.6.pumper.release", 30.0}});
    rig.deliverChanges();
    const HiddenWindow window{*rig.panel};
    const std::vector<std::string> names{"FX 1 Delay Repeats",  "FX 1 on",
                                         "FX 2 Filter Cutoff",  "FX 2 Filter High",
                                         "FX 2 Filter 24 dB",   "FX 2 Filter Ramp wave",
                                         "FX 2 Filter Follow",  "FX 3 Compressor Threshold",
                                         "FX 4 Reverb Length",  "FX 4 Reverb Gap sync",
                                         "FX 5 EQ Band 1 Gain", "Edit FX 5, another band changed by the note",
                                         "FX 6 Pumper Hold",    "FX 6 Pumper Release"};
    for (const auto& name : names) {
        CAPTURE(name);
        auto& control = find<juce::Component>(*rig.panel, name);
        CHECK_FALSE(hasRingInsidePurple(control));
        control.grabKeyboardFocus();
        REQUIRE(control.hasKeyboardFocus(false));
        CHECK(hasRingInsidePurple(control));
        juce::Component::unfocusAllComponents();
        CHECK_FALSE(hasRingInsidePurple(control));
    }
}

TEST_CASE("On of an EQ that a selected note changes stays out of the song when a hand changes the bands")
{
    SelectedMixer rig;
    rig.add("EQ", 2);
    rig.putNote(place, {{"effect.2.eq.on", std::string{"off"}}});
    rig.deliverChanges();
    CHECK_FALSE(rig.effectButton("FX 2 on").getToggleState());

    FaderMouse{rig.setting(2, "Band 1 Type", "EQ")}.turnWheel(-1); // From Low shelf to Band pass.
    FaderMouse{rig.setting(2, "Band", "EQ")}.turnWheel(1);
    FaderMouse{rig.setting(2, "Band 2 Gain", "EQ")}.turnWheel(1);
    Eq wanted;
    wanted.bands[1].gain = EqGain{wanted.bands[1].gain.value() + 1};
    wanted.bands[0].type = EqBand::Type::bandPass;
    CHECK(rig.app.editor.song().effects[1] == Effect{wanted});
    CHECK(rig.changeAt(place, "effect.2.eq.on") == ControlValue{std::string{"off"}});
}

TEST_CASE("the rest of a drag of a fader goes nowhere when its note is not selected any more")
{
    const std::vector<std::pair<const char*, void (*)(Workspace&)>> endings{
        {"a step", [](Workspace& w) { w.stepForward(); }},
        {"another note with the same control", [](Workspace& w) { w.tapSlot(another); }},
        {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
        {"the x in the list", [](Workspace& w) { w.takeOutOfNoteAtCursor(*ControlName::from("track.3.volume")); }},
    };
    for (const auto& [what, act] : endings) {
        CAPTURE(what);
        SelectedMixer rig;
        FaderMouse mouse{rig.fader("Track 3")};
        mouse.press(80);
        mouse.moveTo(100);
        REQUIRE(rig.changeAt(place, "track.3.volume") != ControlValue{40.0});
        act(rig.workspace);
        const Song now = rig.app.editor.song();
        mouse.moveTo(110); // Before the mixer has heard of it.
        rig.deliverChanges();
        mouse.moveTo(90);
        mouse.releaseAt(120);
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a fader of the song stays in the hand while notes are selected that do not change it")
{
    SelectedMixer rig;
    FaderMouse mouse{rig.fader("Track 4")};
    mouse.press(80);
    mouse.moveTo(100);
    int last = rig.track(3);
    REQUIRE(last < startVolume);
    float at = 100;
    for (const auto slot : {empty, another}) {
        rig.workspace.tapSlot(slot);
        rig.deliverChanges();
        mouse.moveTo(at += 20);
        CHECK(rig.track(3) < last);
        last = rig.track(3);
    }
    mouse.release();
}

TEST_CASE("the wheel over a volume begins a new step to undo with each note")
{
    SelectedMixer rig;
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.turnWheel(1);
    rig.workspace.tapSlot(another);
    mouse.turnWheel(1); // Right after it, before the pause that ends a run.
    CHECK(rig.changeAt(place, "track.3.volume") == ControlValue{41.0});
    CHECK(rig.changeAt(another, "track.3.volume") == ControlValue{21.0});
    rig.workspace.undo();
    CHECK(rig.changeAt(place, "track.3.volume") == ControlValue{41.0});
    CHECK(rig.changeAt(another, "track.3.volume") == ControlValue{20.0});
}

namespace {

TEST_CASE("the purple edge stands around Gap only while the note changes the one that Sync has left in its place")
{
    SelectedMixer rig;
    const auto set = [&](const Reverb& reverb) {
        REQUIRE(rig.workspace.change(setEffect(0, reverb)));
        rig.deliverChanges();
    };
    const auto checkOnlyGapIsPurple = [&](bool isGapPurple) {
        CHECK(isPurple(gapOf(rig, 1)) == isGapPurple);
        for (const char* other : {"Length", "Low cut", "High cut", "Volume"}) {
            CAPTURE(other);
            CHECK_FALSE(isPurple(rig.setting(1, other, "Reverb")));
        }
    };
    set(Reverb{});
    for (const int milliseconds : {ReverbGap::lowest, 125, ReverbGap::highest}) {
        CAPTURE(milliseconds);
        rig.putNote(place, {{"effect.1.reverb.gap_ms", static_cast<double>(milliseconds)}});
        rig.deliverChanges();
        auto& gap = gapOf(rig, 1);
        CHECK(gap.amount() == milliseconds);
        CHECK(gap.getTextFromValue(gap.getValue()) == juce::String(milliseconds) + " ms");
        checkOnlyGapIsPurple(true);
    }
    set(Reverb{.gapSync = true});
    checkOnlyGapIsPurple(false); // Now it is in steps, and the note does not change those.
    rig.putNote(place, {{"effect.1.reverb.gap_steps", 1.5}});
    rig.deliverChanges();
    checkOnlyGapIsPurple(true);
    set(Reverb{});
    checkOnlyGapIsPurple(false);
}

/// Both parts of the mixer in windows, where clicks go the whole way through JUCE. So two of them can be a double
/// click.
struct ClickedMixer : SelectedMixer {
    HiddenWindow& windowOf(const juce::Component& target)
    {
        return panel->isParentOf(&target) ? windowOfEffects : windowOfBoard;
    }

    // Not every pedal fits beside the others, so the shelf has to slide to some of them.
    static void bringIntoView(const juce::Component& target)
    {
        auto* shelf = target.findParentComponentOfClass<mixer::EffectShelf>();
        if (shelf == nullptr)
            return;
        const auto area = shelf->getLocalArea(&target, target.getLocalBounds());
        if (!shelf->getLocalBounds().contains(area))
            shelf->slideTo(shelf->position() + area.getCentreX() - shelf->getWidth() / 2);
    }

    void rightClick(const juce::Component& target, int clicks = 1)
    {
        bringIntoView(target);
        auto& window = windowOf(target);
        window.button = juce::ModifierKeys::rightButtonModifier;
        time += 5000; // Much later than the last one.
        for (int count = 0; count < clicks; ++count) {
            window.press(target, time += 100);
            deliverChanges(); // The mixer can hear of the first click before the second one comes.
            window.release(target, time += 50);
            deliverChanges();
        }
    }

    const DoubleClickTime doubleClickTime{500};
    juce::int64 time = 1'000'000;
    HiddenWindow windowOfBoard{board()}, windowOfEffects{*panel};
};

struct Purple {
    const char* name;
    juce::Component& (*find)(ClickedMixer&);
};
const std::vector<Purple> purpleOnes{
    {"track.3.volume", [](ClickedMixer& rig) -> juce::Component& { return rig.fader("Track 3"); }},
    {"track.3.volume", [](ClickedMixer& rig) -> juce::Component& { return rig.number("Track 3"); }},
    {"master.volume", [](ClickedMixer& rig) -> juce::Component& { return rig.fader("Master"); }},
    {"track.1.mute", [](ClickedMixer& rig) -> juce::Component& { return rig.button(1, "mute"); }},
    {"track.2.solo", [](ClickedMixer& rig) -> juce::Component& { return rig.button(2, "solo"); }},
    {"track.4.send_1", [](ClickedMixer& rig) -> juce::Component& { return rig.send(4, 1); }},
    {"effect.1.delay.repeats", [](ClickedMixer& rig) -> juce::Component& { return rig.setting(1, "Repeats"); }},
    {"effect.1.delay.on", [](ClickedMixer& rig) -> juce::Component& { return rig.effectButton("FX 1 on"); }},
    // A right click takes the type out on each of its buttons, not only on the one that is lit.
    {"effect.2.filter.type", [](ClickedMixer& rig) -> juce::Component& { return rig.effectButton("FX 2 Filter Low"); }},
    {"effect.2.filter.type",
     [](ClickedMixer& rig) -> juce::Component& { return rig.effectButton("FX 2 Filter High"); }},
    {"effect.3.tube_drive.drive",
     [](ClickedMixer& rig) -> juce::Component& { return rig.setting(3, "Drive", "Tube drive"); }},
};

bool saysHowToTakeOut(juce::Component& control)
{
    return dynamic_cast<juce::TooltipClient&>(control).getTooltip().contains("A right click takes it out of the note.");
}

} // namespace

TEST_CASE("a right click takes a purple control of the mixer out of the note, and one Undo brings it back")
{
    for (const auto& [name, findIt] : purpleOnes)
        for (const bool isArmed : {false, true})
            for (const int clicks : {1, 2, 3}) {
                CAPTURE(name);
                CAPTURE(isArmed);
                CAPTURE(clicks);
                ClickedMixer rig;
                auto changes = rig.workspace.shownAutomation().at(place).changes;
                changes["track.2.solo"] = std::string{"on"};
                changes["track.4.send_1"] = 30.0;
                changes["effect.1.delay.repeats"] = 60.0;
                changes["effect.1.delay.on"] = std::string{"off"};
                changes["effect.2.filter.type"] = std::string{"high"};
                changes["effect.3.tube_drive.drive"] = 90.0;
                REQUIRE(rig.workspace.change(setEffect(1, TrackFilter{})));
                REQUIRE(rig.workspace.change(setEffect(2, TubeDrive{})));
                rig.putNote(place, changes);
                rig.workspace.setArmed(isArmed);
                rig.deliverChanges();
                rig.before = rig.app.editor.song();
                auto& control = findIt(rig);
                CHECK(saysHowToTakeOut(control));

                rig.rightClick(control, clicks);
                changes.erase(name);
                CHECK(rig.workspace.shownAutomation().at(place).changes == changes);
                rig.checkSettingsStay();
                CHECK_FALSE(saysHowToTakeOut(control));
                CHECK(rig.fader("Track 3").volume().value() == (changes.contains("track.3.volume") ? 40 : startVolume));
                CHECK(rig.fader("Master").volume().value() == (changes.contains("master.volume") ? 60 : rig.master()));
                CHECK(rig.button(1, "mute").getToggleState() == changes.contains("track.1.mute"));
                CHECK(rig.button(2, "solo").getToggleState() == changes.contains("track.2.solo"));
                CHECK(rig.send(4, 1).amount() == (changes.contains("track.4.send_1") ? 30 : 0));
                const int repeats = changes.contains("effect.1.delay.repeats") ? 60 : Delay{}.repeats.value();
                CHECK(rig.setting(1, "Repeats").amount() == repeats);
                CHECK(rig.effectButton("FX 1 on").getToggleState() != changes.contains("effect.1.delay.on"));
                CHECK(rig.effectButton("FX 2 Filter High").getToggleState() ==
                      changes.contains("effect.2.filter.type"));
                const int drive = changes.contains("effect.3.tube_drive.drive") ? 90 : TubeDrive{}.drive.value();
                CHECK(rig.setting(3, "Drive", "Tube drive").amount() == drive);

                rig.workspace.undo();
                rig.deliverChanges();
                CHECK(rig.app.editor.song() == rig.before);
                CHECK(saysHowToTakeOut(control));
            }
}

TEST_CASE("a right click takes a purple control of four tracks out of the note, and leaves the others there")
{
    ClickedMixer rig;
    const std::string on = "on";
    const ControlChanges all{{"group.4.volume", 40.0}, {"group.4.mute", on}, {"group.4.solo", on}};
    const juce::String name{"Tracks 13-16"};
    const std::vector<std::pair<std::string, juce::Component*>> controls{{"group.4.volume", &rig.fader(name)},
                                                                         {"group.4.mute", &rig.button(name, "mute")},
                                                                         {"group.4.solo", &rig.button(name, "solo")}};
    for (const auto& [control, shown] : controls) {
        CAPTURE(control);
        rig.putNote(place, all);
        rig.deliverChanges();
        CHECK(saysHowToTakeOut(*shown));
        rig.rightClick(*shown);
        auto others = all;
        others.erase(control);
        CHECK(rig.workspace.shownAutomation().at(place).changes == others);
        CHECK_FALSE(saysHowToTakeOut(*shown));
        CHECK(rig.app.editor.song().trackGroups == rig.before.trackGroups);
    }
}

TEST_CASE("a right click in the mixer does what it always did where the note changes nothing")
{
    ClickedMixer rig;
    const auto changes = rig.workspace.shownAutomation().at(place).changes;
    CHECK_FALSE(saysHowToTakeOut(rig.fader("Track 4")));
    rig.rightClick(rig.fader("Track 4"));
    rig.rightClick(rig.number("Track 4"));
    rig.rightClick(rig.send(4, 1));
    rig.rightClick(rig.setting(1, "Repeats"));
    CHECK(rig.app.editor.song() == rig.before);
    rig.rightClick(rig.button(2, "mute"));
    CHECK(rig.settings(1).mute);
    CHECK(rig.workspace.shownAutomation().at(place).changes == changes);
}

namespace {

/// The note switches it to the other state than the song has.
struct Switch {
    const char* name;
    bool isOnInNote;
    juce::Button& (*buttonOf)(MixerRig&);
};
const std::vector<Switch> switches{
    {"track.1.mute", true, [](MixerRig& rig) -> juce::Button& { return rig.button(1, "mute"); }},
    {"track.1.solo", true, [](MixerRig& rig) -> juce::Button& { return rig.button(1, "solo"); }},
    {"effect.1.delay.on", false, [](MixerRig& rig) -> juce::Button& { return rig.effectButton("FX 1 on"); }},
    {"effect.2.reverb.gap_sync", true,
     [](MixerRig& rig) -> juce::Button& { return rig.effectButton("FX 2 Reverb Gap sync"); }},
};

} // namespace

TEST_CASE("a click on a switch changes nothing when playback starts or stops while it is held, and the next counts")
{
    for (const auto& [name, isOnInNote, buttonOf] : switches)
        for (const bool plays : {false, true})
            for (const bool hasHeard : {false, true}) { // The mixer, before the release.
                CAPTURE(name);
                CAPTURE(plays);
                CAPTURE(hasHeard);
                const auto rig = std::make_unique<ClickedMixer>();
                rig->add("Reverb", 2);
                rig->put(0, 0, noteWith(60));
                rig->putNote(place, {{name, std::string{isOnInNote ? "on" : "off"}}});
                if (plays)
                    rig->workspace.togglePlay();
                rig->deliverChanges();
                const Song before = rig->app.editor.song();
                auto& button = buttonOf(*rig);
                auto& window = rig->windowOf(button);
                const bool isOnInSong = !isOnInNote;
                REQUIRE(button.getToggleState() == (plays ? isOnInSong : isOnInNote));
                window.press(button, rig->time += 5000);
                rig->workspace.togglePlay();
                REQUIRE(rig->workspace.isPlaying() == !plays);
                if (hasHeard)
                    rig->deliverChanges();
                window.release(button, rig->time += 50);
                rig->deliverChanges();
                CHECK(rig->app.editor.song() == before);
                CHECK(button.getToggleState() == (plays ? isOnInNote : isOnInSong));

                window.click(button, rig->time += 5000);
                rig->deliverChanges();
                const Song& after = rig->app.editor.song();
                CHECK(button.getToggleState() == (plays ? isOnInSong : isOnInNote));
                CHECK((after.tracks == before.tracks && after.effects == before.effects) == plays);
            }
}

TEST_CASE("a click on On changes nothing when another effect comes into the place while it is held")
{
    for (const bool hasHeard : {false, true}) {
        CAPTURE(hasHeard);
        ClickedMixer rig;
        rig.workspace.tapSlot(empty);
        rig.deliverChanges();
        auto& on = rig.effectButton("FX 1 on");
        rig.windowOfEffects.press(on, rig.time);
        REQUIRE(rig.workspace.change(setEffect(0, Reverb{})));
        if (hasHeard)
            rig.deliverChanges();
        rig.windowOfEffects.release(on, rig.time += 50);
        CHECK(rig.app.editor.song().effects[0] == Effect{Reverb{}});
        rig.deliverChanges();
        rig.windowOfEffects.click(on, rig.time += 5000);
        CHECK(rig.app.editor.song().effects[0] == Effect{Reverb{.isOn = false}});
    }
}

TEST_CASE("Escape during a press on a grey send box changes nothing")
{
    for (const bool wasDragged : {false, true}) {
        CAPTURE(wasDragged);
        ClickedMixer rig;
        rig.putNote(place, {{"track.4.send_1", 40.0}});
        rig.deliverChanges();
        FaderMouse mouse{rig.send(4, 1)};
        if (wasDragged)
            mouse.drag(-20);
        REQUIRE((rig.changeAt(place, "track.4.send_1") != ControlValue{40.0}) == wasDragged);
        REQUIRE(rig.workspace.change(setEffect(0, NoEffect{})));
        rig.deliverChanges();
        REQUIRE_FALSE(rig.send(4, 1).isEnabled());
        const Song before = rig.app.editor.song();
        mouse.press(80);
        rig.windowOfBoard.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
        mouse.release();
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("Escape on a fader or a box brings nothing back when its note is not selected any more")
{
    const std::vector<std::pair<const char*, juce::Slider& (*)(MixerRig&)>> sliders{
        {"track.3.volume", [](MixerRig& rig) -> juce::Slider& { return rig.fader("Track 3"); }},
        {"track.4.send_1", [](MixerRig& rig) -> juce::Slider& { return rig.send(4, 1); }},
        {"effect.1.delay.repeats", [](MixerRig& rig) -> juce::Slider& { return rig.setting(1, "Repeats"); }},
    };
    for (const auto& [name, sliderOf] : sliders)
        for (const auto now : {place, empty, another}) {
            CAPTURE(name);
            CAPTURE(now.step);
            const auto rig = std::make_unique<ClickedMixer>();
            rig->putNote(place, {{name, 40.0}});
            rig->deliverChanges();
            FaderMouse mouse{sliderOf(*rig)};
            mouse.press(80);
            mouse.moveTo(100);
            REQUIRE(rig->changeAt(place, name) != ControlValue{40.0});
            if (now != place)
                rig->workspace.tapSlot(now); // The mixer has not heard of it yet.
            const Song moved = rig->app.editor.song();
            auto& window = rig->windowOf(sliderOf(*rig));
            window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
            rig->deliverChanges();
            mouse.releaseAt(120);
            rig->deliverChanges();
            if (now == place)
                CHECK(rig->changeAt(place, name) == ControlValue{40.0});
            else
                CHECK(rig->app.editor.song() == moved);
        }
}
