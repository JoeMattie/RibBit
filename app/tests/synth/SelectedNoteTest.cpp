// What the Synth panel does with an automation note that is only selected. ArmedNoteTest.cpp has the armed one.

#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "../OtherSkin.h"
#include "look/Skins.h"
#include "SynthRig.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/InstrumentCommands.h"
#include "synth/OscillatorChoice.h"
#include "synth/WaveDrawing.h"
#include "synth/instruments/ControlTable.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{0, 4}, another{0, 8}, empty{0, 12};

/// The Synth panel with all controls that the app has, and a selected automation note that changes some of them.
struct SelectedSynth : SynthRig {
    explicit SelectedSynth(const ControlChanges& changes = {{"instrument.1.cutoff", 400.0}}) : SynthRig(controlTable())
    {
        openPage();
        workspace.setWriting(false);
        workspace.showSide(PatternSide::automation);
        putNote(place, changes);
        workspace.tapSlot(place);
        settle();
        REQUIRE_FALSE(workspace.isArmed());
        before = app.editor.song();
        stepsBefore = undoStepsIn(app.editor);
    }

    void putNote(SlotPosition slot, const ControlChanges& changes)
    {
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, {.changes = changes})));
    }
    ControlChanges changesAt(SlotPosition slot) const { return workspace.shownAutomation().at(slot).changes; }
    double cutoffInNote() const { return std::get<double>(changesAt(place).at("instrument.1.cutoff")); }
    int newUndoSteps() { return undoStepsIn(app.editor) - stepsBefore; }

    Workspace& workspace = app.workspace;
    Song before;
    int stepsBefore = 0;
};

const double openCutoff = controlInfo(Control::cutoff).defaultValue;

} // namespace

TEST_CASE("Save as and Copy take the sound of the song, and nothing that a selected note only shows")
{
    SelectedSynth rig;
    REQUIRE(rig.valueOf("cutoff") == 400);
    for (const auto kind : {SoundFolder::Kind::own, SoundFolder::Kind::song})
        REQUIRE(rig.instrument.saveAs("Mine", {kind}).ok());
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.own.all().front().sound.controls.empty());
    REQUIRE(rig.app.editor.song().savedSounds.size() == 1);
    CHECK(rig.app.editor.song().savedSounds.front().controls.empty());

    rig.instrument.addCopy();
    rig.settle();
    REQUIRE(rig.app.editor.song().instruments.size() == 2);
    CHECK(rig.app.editor.song().instruments.back().controls.empty());
    CHECK(rig.app.editor.song().instruments.front().controls.empty());
    CHECK(rig.cutoffInNote() == 400);
}

TEST_CASE("the button Save takes the sound of the song, and nothing that a selected note only shows")
{
    for (const auto kind : {SoundFolder::Kind::own, SoundFolder::Kind::song}) {
        const auto rig = std::make_unique<SelectedSynth>();
        REQUIRE(rig->instrument.saveAs("Mine", {kind}).ok());
        rig->settle();
        auto& save = rig->inTitle("Save sound");
        CHECK_FALSE(save.isEnabled()); // What the note changes makes no difference.
        Pointer{*rig->tile("resonance")}.turnWheel(1);
        rig->settle();
        REQUIRE(rig->valueOf("cutoff") == 400);
        REQUIRE(save.isEnabled());
        save.onClick();
        rig->settle();
        const auto& saved = kind == SoundFolder::Kind::own ? rig->own.all().front().sound.controls
                                                           : rig->app.editor.song().savedSounds.front().controls;
        CHECK(saved == rig->sound().controls);
        CHECK(saved.contains("resonance"));
        CHECK_FALSE(saved.contains("cutoff"));
    }
}

TEST_CASE("the panel shows what a selected note changes, with its purple edge, and all else as the song has it")
{
    SelectedSynth rig;
    CHECK(rig.valueOf("cutoff") == 400);
    for (const auto& info : controlTable()) {
        CAPTURE(info.id);
        CHECK(rig.instrument.isInNote(info) == (info.control == Control::cutoff));
    }
    CHECK_FALSE(rig.instrument.differsFromPreset()); // Only the note does.

    rig.workspace.tapSlot(empty);
    rig.settle();
    CHECK(rig.valueOf("cutoff") == openCutoff);
    CHECK_FALSE(rig.instrument.isInNote(controlInfo(Control::cutoff)));
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a turn of a purple control goes on from what it shows, into the note, as one step to undo")
{
    SelectedSynth rig;
    Pointer finger{*rig.tile("cutoff")};
    SUBCASE("a drag")
    {
        finger.press();
        for (int move = 0; move < 6; ++move)
            finger.moveBy(0, -5);
        finger.release();
    }
    SUBCASE("the wheel")
    {
        finger.turnWheel(1);
        finger.turnWheel(1);
    }
    SUBCASE("a key") { CHECK(rig.tile("cutoff")->keyPressed(juce::KeyPress{juce::KeyPress::upKey})); }
    rig.settle();
    CHECK(rig.cutoffInNote() > 400);
    CHECK(rig.cutoffInNote() < 1500); // From the song's value it would have stayed at the top.
    CHECK(rig.valueOf("cutoff") == rig.cutoffInNote());
    CHECK(rig.app.editor.song().instruments == rig.before.instruments);
    CHECK(rig.newUndoSteps() == 1);
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Escape gives a purple control the value of the note back, and a double click that of the preset")
{
    SelectedSynth rig;
    HiddenWindow window{*rig.page};
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    finger.moveBy(0, -20);
    REQUIRE(rig.cutoffInNote() > 400);
    CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
    finger.release();
    CHECK(rig.app.editor.song() == rig.before);
    Pointer{*rig.tile("cutoff")}.doubleTap();
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.cutoff", openCutoff}});
}

TEST_CASE("a turn of a control that the selected note does not change goes into the song")
{
    SelectedSynth rig;
    Pointer{*rig.tile("resonance")}.turnWheel(1);
    rig.settle();
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.cutoff", 400.0}});
    CHECK(rig.sound().controls.size() == 1);
    CHECK(rig.sound().controls.contains("resonance")); // And not the Cutoff that is on screen.
    CHECK(rig.valueOf("cutoff") == 400);
}

namespace {
struct Ending {
    const char* what;
    void (*act)(SelectedSynth&);
};
/// What takes the control out of the hand, because it does not change this note any more.
const std::vector<Ending> endings{
    {"a step", [](SelectedSynth& rig) { rig.workspace.stepForward(); }},
    {"another note that changes the same control", [](SelectedSynth& rig) { rig.workspace.tapSlot(another); }},
    {"the other side", [](SelectedSynth& rig) { rig.workspace.showSide(PatternSide::notes); }},
    {"Play", [](SelectedSynth& rig) { rig.workspace.togglePlay(); }},
    {"the x in the list",
     [](SelectedSynth& rig) { rig.workspace.takeOutOfNoteAtCursor(*ControlName::from("instrument.1.cutoff")); }},
};
} // namespace

TEST_CASE("the rest of a turn of a purple control goes nowhere when that does not go into the note any more")
{
    for (const auto& [what, act] : endings) {
        CAPTURE(what);
        SelectedSynth rig;
        rig.putNote(another, {{"instrument.1.cutoff", 800.0}});
        rig.put(0, 0, noteWith(60)); // Or Play has nothing to play.
        rig.settle();
        Pointer finger{*rig.tile("cutoff")};
        finger.press();
        finger.moveBy(0, -20);
        REQUIRE(rig.cutoffInNote() > 400);
        act(rig);
        const Song now = rig.app.editor.song();
        finger.moveBy(0, 30); // Before the page has heard of it.
        rig.settle();
        finger.moveBy(0, -20);
        finger.releaseAfter(0, 40);
        rig.settle();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a drag that began on the song does not go on into a note that somebody selects meanwhile")
{
    SelectedSynth rig;
    rig.workspace.tapSlot(empty);
    rig.settle();
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    finger.moveBy(0, 40);
    const Song now = rig.app.editor.song();
    REQUIRE(now.instruments != rig.before.instruments);
    rig.workspace.tapSlot(place);
    finger.moveBy(0, 40);
    finger.release();
    rig.settle();
    CHECK(rig.app.editor.song() == now);
}

TEST_CASE("a control of the song stays in the hand when a note is selected, or left, that does not change it")
{
    SelectedSynth rig;
    Pointer finger{*rig.tile("resonance")};
    finger.press();
    finger.moveBy(0, -20);
    const auto resonance = [&] { return std::get<double>(rig.sound().controls.at("resonance")); };
    double last = resonance();
    for (const auto slot : {empty, place}) {
        rig.workspace.tapSlot(slot);
        rig.settle();
        finger.moveBy(0, -20);
        CHECK(resonance() > last);
        last = resonance();
    }
    finger.release();
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.cutoff", 400.0}});
}

TEST_CASE("the keys sound as the song has it, and not as a selected note does")
{
    SelectedSynth rig{{{"instrument.1.volume", controlInfo(Control::volume).lowest}}};
    REQUIRE(rig.valueOf("volume") == controlInfo(Control::volume).lowest);
    const auto key = rig.workspace.pressKey(Pitch{60});
    CHECK(rig.run(9600) > 0.01f);
    rig.workspace.letGo(key);
}

TEST_CASE("a purple Wave takes another wave of the list, and refuses a drawing with a message")
{
    SelectedSynth rig{{{"instrument.1.waveform", std::string{"saw"}}}};
    auto& waves = *rig.choices("waveform");
    CHECK(buttonNamed(waves, "Wave Saw").getToggleState());
    press(waves, "Wave Pulse");
    rig.settle();
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.waveform", std::string{"pulse"}}});

    const Song now = rig.app.editor.song();
    Ear ear{rig.workspace};
    WaveDrawing drawing{rig.app, rig.instrument};
    drawing.begin();
    CHECK_FALSE(drawing.isOn());
    CHECK(ear.message.contains("automation note"));

    ear.message.clear();
    rig.instrument.put(controlInfo(Control::waveform),
                       {std::string{drawnWaveform}, DrawnWave{"Hill", {0, 5'000}}});
    CHECK(ear.message.contains("automation note"));
    CHECK(rig.app.editor.song() == now);

    rig.workspace.tapSlot(empty);
    drawing.begin();
    CHECK(drawing.isOn());
    drawing.cancel();
}

TEST_CASE("the buttons 1 to 4 mark the oscillators that the note changes, and one of those opens")
{
    SelectedSynth rig;
    for (const int oscillator : {2, 3})
        rig.instrument.switchOscillator(oscillator, true);
    rig.instrument.openOscillator(0);
    rig.putNote(another, {{"instrument.1.oscillator.3.tune", 7.0}, {"instrument.1.oscillator.4.tune", 5.0}});
    rig.settle();
    REQUIRE(rig.instrument.oscillator() == 0);
    rig.workspace.tapSlot(another);
    rig.settle();
    const auto button = [&](int number) {
        auto& choice = find<OscillatorChoice>(*rig.page, "Oscillator");
        return dynamic_cast<juce::Button*>(choice.getChildComponent(number - 1));
    };
    const auto isMarked = [&](int number) { return button(number)->getTitle().contains("changed by the note"); };
    CHECK(rig.instrument.oscillator() == 2);
    CHECK(rig.valueOf("tune") == 7);
    CHECK_FALSE(isMarked(1));
    CHECK_FALSE(isMarked(2));
    CHECK(isMarked(3));
    CHECK(isMarked(4));

    button(1)->onClick(); // From now on the person chooses.
    rig.settle();
    CHECK(rig.instrument.oscillator() == 0);
    rig.workspace.tapSlot(empty);
    rig.settle();
    CHECK(rig.instrument.oscillator() == 0);
    CHECK_FALSE(isMarked(3));
}

namespace {

/// The page with its title row above it, where Arp is. In the app they are neighbours, too, and not one in the other.
struct WithTitleRow final : juce::Component {
    explicit WithTitleRow(SynthPage& page)
    {
        auto& row = page.titleRow();
        setSize(std::max(page.getWidth(), row.getWidth()), row.getHeight() + page.getHeight());
        addAndMakeVisible(row);
        addAndMakeVisible(page);
        page.setTopLeftPosition(0, row.getHeight());
    }
};

/// Both in a window, where clicks go the whole way through JUCE. So two of them can be a double click.
struct ClickedSynth : SelectedSynth {
    using SelectedSynth::SelectedSynth;

    void click(juce::Component& target, int button, int clicks = 1)
    {
        window.button = button;
        time += 5000; // Much later than the last one.
        for (int count = 0; count < clicks; ++count) {
            window.press(target, time += 100);
            settle(); // The page can hear of the first click before the second one comes.
            window.release(target, time += 50);
            settle();
        }
        settle();
    }
    void rightClick(juce::Component& target, int clicks = 1) { click(target, right, clicks); }

    static constexpr int left = juce::ModifierKeys::leftButtonModifier, right = juce::ModifierKeys::rightButtonModifier;
    const DoubleClickTime doubleClickTime{500};
    juce::int64 time = 1'000'000;
    WithTitleRow content{*page};
    HiddenWindow window{content};
};

struct Purple {
    Control control;
    ControlValue value;
    juce::Component& (*find)(ClickedSynth&);

    const ControlInfo& info() const { return controlInfo(control); }
    std::string name() const { return "instrument.1." + std::string{info().id}; }
};
const std::vector<Purple> purpleOnes{
    {Control::cutoff, 400.0, [](ClickedSynth& rig) -> juce::Component& { return *rig.tile("cutoff"); }},
    {Control::waveform, std::string{"saw"},
     [](ClickedSynth& rig) -> juce::Component& { return buttonNamed(*rig.choices("waveform"), "Wave Saw"); }},
    {Control::arpeggio, std::string{"on"}, [](ClickedSynth& rig) -> juce::Component& { return rig.inTitle("Arp"); }},
};

bool isSame(const juce::Image& one, const juce::Image& other)
{
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return one.getBounds() == other.getBounds();
}

bool saysHowToTakeOut(juce::Component& control)
{
    return dynamic_cast<juce::TooltipClient&>(control).getTooltip().contains("A right click takes it out of the note.");
}

} // namespace

TEST_CASE("a right click takes a purple control out of the note, armed or not, and one Undo brings it back")
{
    for (const auto& purple : purpleOnes)
        for (const bool isArmed : {false, true})
            for (const int clicks : {1, 2, 3}) {
                CAPTURE(purple.name());
                CAPTURE(isArmed);
                CAPTURE(clicks);
                ClickedSynth rig{{{purple.name(), purple.value}, {"instrument.1.resonance", 30.0}}};
                rig.workspace.setArmed(isArmed);
                rig.settle();
                CHECK(rig.instrument.isInNote(purple.info()));
                CHECK(saysHowToTakeOut(purple.find(rig)));

                rig.rightClick(purple.find(rig), clicks);
                CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.resonance", 30.0}});
                CHECK(rig.app.editor.song().instruments == rig.before.instruments);
                CHECK(rig.instrument.value(purple.info()) == purple.info().defaultValue); // As in the song.
                CHECK_FALSE(rig.instrument.isInNote(purple.info()));
                CHECK_FALSE(saysHowToTakeOut(purple.find(rig)));
                CHECK(rig.newUndoSteps() == 1);

                rig.workspace.undo();
                rig.settle();
                CHECK(rig.app.editor.song() == rig.before);
                CHECK(rig.instrument.isInNote(purple.info()));
            }
}

TEST_CASE("a right click also takes a control out of the note that has no effect with the wave of the note")
{
    ClickedSynth rig{{{"instrument.1.waveform", std::string{"hiss"}}, {"instrument.1.width", 25.0}}};
    REQUIRE_FALSE(rig.tile("width")->isEnabled());
    rig.rightClick(*rig.tile("width"));
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.waveform", std::string{"hiss"}}});
}

TEST_CASE("while a box shows a chord that is held, it has no purple of the note, and a right click changes nothing")
{
    ClickedSynth rig{{{"instrument.1.arpeggio_2", 5.0}}};
    rig.instrument.setArpeggiator(true);
    rig.workspace.keyClock = [] { return LiveEngine::Clock::time_point{std::chrono::seconds{1}}; };
    rig.settle();
    auto& box = *rig.tile("arpeggio_2");
    REQUIRE(saysHowToTakeOut(box));
    const Song before = rig.app.editor.song();

    std::vector<Press> keys;
    const auto pressChord = [&] {
        for (const int pitch : {55, 59}) {
            keys.push_back(rig.workspace.pressKey(Pitch{pitch}));
            rig.settle();
        }
        REQUIRE(rig.instrument.showsHeldKeys(box.control()));
    };
    const auto letGo = [&] {
        for (const auto key : std::exchange(keys, {}))
            rig.workspace.letGo(key);
        rig.settle();
    };
    const auto picture = [&] { return box.createComponentSnapshot(box.getLocalBounds()); };
    rig.workspace.tapSlot(empty);
    pressChord();
    const auto withoutNote = picture();
    letGo();
    rig.workspace.tapSlot(place);
    pressChord();
    CHECK(isSame(picture(), withoutNote));
    rig.rightClick(box);
    CHECK(rig.app.editor.song() == before);

    letGo();
    CHECK(saysHowToTakeOut(box));
    CHECK_FALSE(isSame(picture(), withoutNote));
    rig.rightClick(box);
    CHECK(rig.changesAt(place).empty());
}

TEST_CASE("a right click on a control that the note does not change does what it always did")
{
    ClickedSynth rig;
    CHECK_FALSE(saysHowToTakeOut(*rig.tile("resonance")));
    rig.rightClick(*rig.tile("resonance"));
    CHECK(rig.app.editor.song() == rig.before);
    rig.rightClick(buttonNamed(*rig.choices("waveform"), "Wave Saw"));
    CHECK(rig.sound().controls == ControlValues{{"waveform", std::string{"saw"}}});
    rig.rightClick(rig.inTitle("Arp"));
    CHECK(rig.instrument.isArpeggiatorOn());
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.cutoff", 400.0}});

    rig.workspace.tapSlot(empty);
    rig.settle();
    const Song now = rig.app.editor.song();
    CHECK_FALSE(saysHowToTakeOut(*rig.tile("cutoff")));
    rig.rightClick(*rig.tile("cutoff"));
    CHECK(rig.app.editor.song() == now);
}

namespace {

std::string nameInNote(const ControlInfo& info, int oscillator = 1)
{
    return ControlName{.owner = ControlName::Owner::instrument,
                       .number = 1,
                       .setting = std::string{info.id},
                       .oscillator = oscillator}
        .text();
}

/// All four oscillators are on, and the first one is open.
struct FourOscillators : ClickedSynth {
    explicit FourOscillators(const ControlChanges& changes)
    {
        for (const int oscillator : {1, 2, 3})
            instrument.switchOscillator(oscillator, true);
        instrument.openOscillator(0);
        putNote(place, changes);
        settle();
        before = app.editor.song();
        stepsBefore = undoStepsIn(app.editor);
        REQUIRE(instrument.oscillator() == 0);
    }

    juce::Component& button(int number)
    {
        return *find<OscillatorChoice>(*page, "Oscillator").getChildComponent(number - 1);
    }
    bool isMarked(int number)
    {
        auto& tooltip = dynamic_cast<juce::TooltipClient&>(button(number));
        const auto isTold = tooltip.getTooltip().contains("A right click takes all its values out of the note.");
        CHECK(button(number).getTitle().contains("changed by the note") == isTold);
        return isTold;
    }
};

/// Within reach of the mouse, and with the edge. The buttons 1 to 4 come last.
juce::Component* firstPurple(juce::Component& all, juce::Component& parent)
{
    juce::Component* last = nullptr;
    for (auto* child : parent.getChildren()) {
        if (!child->isVisible())
            continue;
        auto* tooltip = dynamic_cast<juce::TooltipClient*>(child);
        const auto centre = all.getLocalPoint(child, child->getLocalBounds().getCentre());
        const auto isPurple = tooltip != nullptr && tooltip->getTooltip().contains("A right click takes");
        auto* found = isPurple && all.getComponentAt(centre) == child ? child : firstPurple(all, *child);
        if (found && dynamic_cast<OscillatorChoice*>(found->getParentComponent()) == nullptr)
            return found;
        last = last != nullptr ? last : found;
    }
    return last;
}

} // namespace

TEST_CASE("a right click takes every purple control of the Edit panel out of the note")
{
    ControlChanges all;
    for (const auto& info : controlTable())
        for (int oscillator = 1; oscillator <= (info.ofWholeSound ? 1 : 4); ++oscillator)
            if (!info.hidden || info.control == Control::arpeggio) // That one is in the title.
                all.emplace(nameInNote(info, oscillator), toStore(info, info.highest));
    FourOscillators rig{all};
    REQUIRE(rig.changesAt(place) == all);

    while (auto* purple = firstPurple(rig.content, rig.content)) {
        const auto name = purple->getTitle().toStdString();
        CAPTURE(name);
        const auto before = rig.changesAt(place).size();
        if (dynamic_cast<OscillatorChoice*>(purple->getParentComponent()) != nullptr)
            for (const auto& [left, value] : rig.changesAt(place))
                CHECK(left.find(".oscillator.") != std::string::npos); // The panel is open at the first one.
        rig.rightClick(*purple);
        REQUIRE(rig.changesAt(place).size() < before);
    }
    CHECK(rig.changesAt(place).empty());
    CHECK(rig.app.editor.song().instruments == rig.before.instruments);
}

TEST_CASE("a right click on a button 1 to 4 takes all values of that oscillator out, and one Undo brings them back")
{
    const ControlChanges ofFirst{{"instrument.1.cutoff", 700.0}};
    const ControlChanges ofThird{{"instrument.1.oscillator.3.tune", 7.0},
                                 {"instrument.1.oscillator.3.waveform", std::string{"saw"}}};
    const ControlChanges others{{"instrument.1.sound_volume", 0.5},
                                {"instrument.1.arpeggio", std::string{"on"}},
                                {"instrument.1.oscillator.4.tune", 5.0},
                                {"instrument.2.oscillator.3.tune", 3.0},
                                {"track.3.volume", 40.0}};
    for (const int number : {1, 3})
        for (const bool isArmed : {false, true})
            for (const int clicks : {1, 2, 3}) {
                CAPTURE(number);
                CAPTURE(isArmed);
                CAPTURE(clicks);
                auto left = number == 1 ? ofThird : ofFirst;
                left.insert(others.begin(), others.end());
                auto all = number == 1 ? ofFirst : ofThird;
                all.insert(left.begin(), left.end());
                const auto rig = std::make_unique<FourOscillators>(all);
                rig->workspace.setArmed(isArmed);
                rig->settle();
                CHECK(rig->isMarked(number));
                CHECK_FALSE(rig->isMarked(2));

                rig->rightClick(rig->button(number), clicks);
                CHECK(rig->changesAt(place) == left);
                CHECK_FALSE(rig->isMarked(number));
                CHECK(rig->isMarked(4));
                CHECK(rig->instrument.oscillator() == 0);
                CHECK(rig->app.editor.song().instruments == rig->before.instruments);
                CHECK(rig->newUndoSteps() == 1);

                rig->rightClick(rig->button(number)); // Without the edge, it opens the oscillator as always.
                CHECK(rig->changesAt(place) == left);
                CHECK(rig->instrument.oscillator() == number - 1);

                rig->workspace.undo();
                rig->settle();
                CHECK(rig->app.editor.song() == rig->before);
                CHECK(rig->isMarked(number));
            }
}

namespace {

struct Synced {
    Control sync, asTime, inSteps;
};
const std::vector<Synced> syncedOnes{{Control::lengthSync, Control::lengthMs, Control::lengthSteps},
                                     {Control::lfoSync, Control::lfoHz, Control::lfoSteps}};

std::pair<const std::string, ControlValue> changeOf(Control control, double value)
{
    return {nameInNote(controlInfo(control)), toStore(controlInfo(control), value)};
}

} // namespace

TEST_CASE("a right click on Sync takes the Length or Speed along that does not count without it, as one step to undo")
{
    for (const auto& kind : syncedOnes)
        for (const bool isArmed : {false, true}) {
            CAPTURE(nameInNote(controlInfo(kind.sync)));
            CAPTURE(isArmed);
            ClickedSynth rig{{changeOf(kind.sync, 1), changeOf(kind.inSteps, 2), changeOf(Control::cutoff, 400)}};
            rig.workspace.setArmed(isArmed);
            rig.settle();
            rig.rightClick(*rig.tile(controlInfo(kind.sync).id));
            CHECK(rig.changesAt(place) == ControlChanges{changeOf(Control::cutoff, 400)});
            CHECK(rig.newUndoSteps() == 1);
            rig.workspace.undo();
            rig.settle();
            CHECK(rig.app.editor.song() == rig.before);
        }
}

TEST_CASE("the tooltip of a purple Sync says that a right click takes the Length or Speed along")
{
    ClickedSynth rig{{changeOf(Control::lengthSync, 1), changeOf(Control::lfoSync, 1), changeOf(Control::cutoff, 400)}};
    const auto saysThatItTakes = [&](const char* id, const char* other) {
        const auto wanted = " A " + juce::String{other} + " that only counts with it goes too.";
        return rig.tile(id)->getTooltip().endsWith("A right click takes it out of the note." + wanted);
    };
    CHECK(saysThatItTakes("length_sync", "Length"));
    CHECK(saysThatItTakes("lfo_sync", "Speed"));
    CHECK(rig.tile("cutoff")->getTooltip().endsWith("A right click takes it out of the note."));
    rig.rightClick(*rig.tile("length_sync"));
    CHECK_FALSE(rig.tile("length_sync")->getTooltip().contains("goes too"));
}

TEST_CASE("a right click on Sync leaves the Length or Speed in the note that counts without it")
{
    struct Reason {
        const char* what;
        bool isTime; // Or else it is a number of steps.
        void (*make)(ClickedSynth&, const Synced&);
    };
    const std::vector<Reason> reasons{
        {"the song has Sync on", false,
         [](ClickedSynth& rig, const Synced& kind) {
             rig.workspace.tapSlot(empty);
             rig.instrument.set(controlInfo(kind.sync), 1);
         }},
        {"another note switches Sync on, with a value of its own", false,
         [](ClickedSynth& rig, const Synced& kind) {
             rig.putNote(another, {changeOf(kind.sync, 1), changeOf(kind.inSteps, 1)});
         }},
        {"the note has a time, as notes in older songs can", true, [](ClickedSynth&, const Synced&) {}},
    };
    for (const auto& kind : syncedOnes)
        for (const auto& reason : reasons) {
            CAPTURE(nameInNote(controlInfo(kind.sync)));
            CAPTURE(reason.what);
            const auto counts = reason.isTime ? changeOf(kind.asTime, controlInfo(kind.asTime).lowest)
                                              : changeOf(kind.inSteps, 2);
            const auto rig = std::make_unique<ClickedSynth>(ControlChanges{changeOf(kind.sync, 1), counts});
            reason.make(*rig, kind);
            rig->workspace.tapSlot(place);
            rig->settle();
            rig->rightClick(*rig->tile(controlInfo(kind.sync).id));
            CHECK(rig->changesAt(place) == ControlChanges{counts});
        }
}

TEST_CASE("the panel stays where it is when a right click clears the last purple control in view")
{
    ClickedSynth rig;
    rig.instrument.switchOscillator(2, true);
    rig.instrument.addCopy();
    rig.instrument.open(1);
    rig.instrument.openOscillator(0);
    const ControlChanges others{{"instrument.1.oscillator.3.tune", 7.0}, {"instrument.2.cutoff", 900.0}};
    auto all = others;
    all["instrument.1.cutoff"] = 700.0;
    rig.putNote(another, all);
    rig.workspace.tapSlot(another);
    rig.settle();
    rig.rightClick(*rig.tile("cutoff"));
    CHECK(rig.changesAt(another) == others);
    CHECK(rig.instrument.number() == InstrumentNumber{1});
    CHECK(rig.instrument.oscillator() == 0);
}

#if JUCE_MAC
TEST_CASE("a click with Ctrl is a right click, and a second one right after it opens no field for the song")
{
    ClickedSynth rig;
    rig.click(*rig.tile("cutoff"), ClickedSynth::left | juce::ModifierKeys::ctrlModifier, 2);
    CHECK(rig.changesAt(place).empty());
    CHECK_FALSE(fieldOpens(*rig.tile("cutoff")));
    CHECK(rig.app.editor.song().instruments == rig.before.instruments);
}
#endif

TEST_CASE("another wave from the purple list is heard as the note has it, and the keys go on playing the song")
{
    constexpr float silent = 0.0001f;
    SelectedSynth rig{{{"instrument.1.waveform", std::string{"saw"}},
                       {"instrument.1.volume", controlInfo(Control::volume).lowest}}};
    press(*rig.choices("waveform"), "Wave Pulse");
    CHECK(rig.run(4800) < silent); // The note has the volume at its lowest.
    rig.settle();
    CHECK(rig.run(4800) < silent);
    const auto key = rig.workspace.pressKey(Pitch{60});
    CHECK(rig.run(9600) > 0.01f);
    rig.workspace.letGo(key);

    rig.workspace.tapSlot(empty);
    rig.settle();
    press(*rig.choices("waveform"), "Wave Pulse"); // Of the song now.
    CHECK(rig.run(9600) > 0.01f);
}

TEST_CASE("a click on Arp changes nothing when playback starts or stops while it is held, and the next one counts")
{
    for (const bool plays : {false, true}) {
        CAPTURE(plays);
        const auto rig = std::make_unique<ClickedSynth>(ControlChanges{{"instrument.1.arpeggio", std::string{"on"}}});
        auto& arp = rig->inTitle("Arp");
        rig->put(0, 0, noteWith(60));
        if (plays)
            rig->workspace.togglePlay();
        rig->settle();
        const Song before = rig->app.editor.song();
        REQUIRE(arp.getToggleState() == !plays);
        rig->window.button = ClickedSynth::left;
        rig->window.press(arp, rig->time += 5000);
        rig->workspace.togglePlay();
        rig->settle();
        REQUIRE(rig->workspace.isPlaying() == !plays);
        rig->window.release(arp, rig->time += 50);
        rig->settle();
        CHECK(rig->app.editor.song() == before);
        CHECK(arp.getToggleState() == plays);

        rig->click(arp, ClickedSynth::left);
        CHECK(arp.getToggleState() == !plays);
        CHECK((rig->app.editor.song().instruments == before.instruments) == plays);
    }
}

TEST_CASE("a drawing without a name waits while a selected note shows its own wave, and goes on after that")
{
    SelectedSynth rig{{{"instrument.1.waveform", std::string{"pulse"}}}};
    rig.workspace.tapSlot(empty);
    rig.settle();
    WaveDrawing drawing{rig.app, rig.instrument};
    int changes = 0;
    drawing.onBeginOrEnd = [&] { ++changes; };
    const auto waveInSong = [&] { return rig.instrument.waveOf(*rig.instrument.oscillatorHere()); };
    const auto before = waveInSong();
    drawing.begin();
    REQUIRE(drawing.isOn());
    rig.instrument.putWave(*rig.instrument.oscillatorHere(),
                           {std::string{drawnWaveform}, DrawnWave{{}, {0, 5'000, 0, -5'000}}});
    REQUIRE(drawing.hasWave());
    const auto drawn = waveInSong();

    rig.workspace.tapSlot(place);
    drawing.followSong();
    CHECK_FALSE(drawing.isOn());
    CHECK(changes == 2);
    CHECK(waveInSong() == drawn);
    Ear ear{rig.workspace};
    drawing.begin();
    CHECK(ear.message.contains("automation note"));
    CHECK(waveInSong() == drawn);

    SUBCASE("it goes on")
    {
        rig.workspace.tapSlot(empty);
        drawing.followSong();
        CHECK(drawing.isOn());
        CHECK(drawing.hasWave());
        CHECK(changes == 3);
        drawing.cancel();
    }
    SUBCASE("it ends")
    {
        drawing.cancel();
    }
    CHECK_FALSE(drawing.hasBegun());
    CHECK(waveInSong() == before);
    CHECK(rig.changesAt(place) == ControlChanges{{"instrument.1.waveform", std::string{"pulse"}}});
}

TEST_CASE("a focused instrument control shows the automation edge and keyboard ring together")
{
    SelectedSynth rig{{{"instrument.1.cutoff", 400.0}, {"instrument.1.waveform", std::string{"saw"}}}};
    rig.workspace.setArmed(true);
    rig.settle();
    HiddenWindow window{*rig.page};
    const auto check = [](juce::Component& control, juce::Rectangle<int> bounds) {
        control.grabKeyboardFocus();
        REQUIRE(control.hasKeyboardFocus(false));
        for (const auto& [name, skin] : look::readyMadeSkins()) {
            CAPTURE(name.toStdString());
            const SkinForATest use{skin};
            const auto image = control.createComponentSnapshot(bounds);
            const auto x = image.getWidth() / 2;
            CHECK(image.getPixelAt(x, 0) == look::colour::automation);
            CHECK(image.getPixelAt(x, 3) == look::colour::focus);
        }
    };
    auto& tile = *rig.tile("cutoff");
    check(tile, tile.getLocalBounds());
    auto& waves = *rig.choices("waveform");
    check(waves, buttonNamed(waves, "Wave Saw").getBounds());
    auto& oscillator = *find<OscillatorChoice>(*rig.page, "Oscillator").getChildComponent(0);
    check(oscillator, oscillator.getLocalBounds());
}
