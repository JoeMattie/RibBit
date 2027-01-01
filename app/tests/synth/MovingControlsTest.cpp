// The controls of the Synth panel while the song plays: they show what automation makes of them.

#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "core/edit/AutomationCommands.h"
#include "synth/OscillatorChoice.h"
#include "synth/SynthDisplay.h"
#include "synth/engine/SongAutomation.h"
#include "synth/instruments/ControlTable.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const ControlInfo& cutoff = controlInfo(Control::cutoff);
const ControlName cutoffName = *ControlName::from("instrument.1.cutoff");
const juce::KeyPress up{juce::KeyPress::upKey}, shiftUp{juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0};

/// The Synth panel with all controls that the app has. The song has the Cutoff at 400 Hz. An automation note on step 3
/// makes 4 kHz of it, and one on step 7 makes 800 Hz.
struct PlayingSynth : SynthRig {
    PlayingSynth() : SynthRig(controlTable(), builtInPresets())
    {
        openPage();
        put(0, 0, noteWith(60));
        instrument.set(cutoff, 400);
        putNote(2, {{"instrument.1.cutoff", 4000.0}});
        putNote(6, {{"instrument.1.cutoff", 800.0}});
        rememberSong();
    }

    void putNote(int step, const ControlChanges& changes, bool glide = false)
    {
        const SlotPosition slot{0, step};
        const AutomationNote note{.changes = changes, .glide = glide};
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, note)));
    }
    void rememberSong()
    {
        settle();
        before = app.editor.song();
        stepsBefore = undoStepsIn(app.editor);
    }
    int newUndoSteps() { return undoStepsIn(app.editor) - stepsBefore; }

    /// Plays on to this place, which counts from 0, with 60 screen refreshes in a second.
    void playTo(double step)
    {
        constexpr int framesPerRefresh = 800;
        if (!workspace.isPlaying())
            workspace.togglePlay();
        while (played < step * framesPerStep) {
            const int frames = std::min(framesPerRefresh, static_cast<int>(step * framesPerStep) - played);
            run(frames);
            played += frames;
        }
        settle();
    }
    void stop()
    {
        workspace.togglePlay();
        run(480);
        settle();
        played = 0;
    }

    double inSong(std::string_view id) const
    {
        const auto& controls = sound().controls;
        const auto found = controls.find(std::string{id});
        return found == controls.end() ? smallestThing : std::get<double>(found->second);
    }
    /// What the engine makes of the Cutoff. Empty while it is as the song has it.
    std::optional<float> madeOfCutoff() const
    {
        return app.engine.heardValues().at(automated::numberOf(cutoffName).value());
    }

    static constexpr double smallestThing = -1e9; ///< No control goes there.
    Workspace& workspace = app.workspace;
    Song before;
    int stepsBefore = 0;
    int played = 0;
};

/// Where a hand gets to when the song has the control at this value and nothing plays.
double reachedFrom(double start, const std::function<void(ControlTile&)>& hand)
{
    const auto rig = std::make_unique<SynthRig>(controlTable(), builtInPresets()); // Two rigs are much for one stack.
    rig->openPage();
    rig->instrument.set(cutoff, start);
    rig->settle();
    hand(*rig->tile("cutoff"));
    rig->settle();
    return rig->valueOf("cutoff");
}

/// Counts how often a component is drawn again.
struct Repaints final : juce::CachedComponentImage {
    explicit Repaints(int& countToUse) : count(countToUse) {}

    void paint(juce::Graphics&) override {}
    bool invalidateAll() override { return ++count > 0; }
    bool invalidate(const juce::Rectangle<int>&) override { return ++count > 0; }
    void releaseResources() override {}

    int& count;
};

} // namespace

TEST_CASE("Save as, Copy and Undo take the sound of the song, and nothing that the controls only show while it plays")
{
    PlayingSynth rig;
    rig.playTo(2.5);
    REQUIRE(rig.valueOf("cutoff") == 4000);
    CHECK(rig.app.editor.song() == rig.before);
    for (const auto kind : {SoundFolder::Kind::own, SoundFolder::Kind::song})
        REQUIRE(rig.instrument.saveAs("Mine", {kind}).ok());
    const auto& song = rig.app.editor.song();
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.own.all().front().sound.controls == rig.before.instruments.front().controls);
    REQUIRE(song.savedSounds.size() == 1);
    CHECK(song.savedSounds.front().controls == rig.before.instruments.front().controls);

    rig.instrument.addCopy();
    rig.settle();
    const auto& withCopy = rig.app.editor.song();
    REQUIRE(withCopy.instruments.size() == 2);
    CHECK(withCopy.instruments.back().controls == rig.before.instruments.front().controls);
    CHECK(withCopy.instruments.front().controls == rig.before.instruments.front().controls);

    rig.instrument.open(1);
    rig.playTo(6.5); // After Save as, the engine plays the sound as the song has it until the next automation note.
    REQUIRE(rig.valueOf("cutoff") == 800);
    Pointer{*rig.tile("resonance")}.turnWheel(1); // Puts the settings of the oscillator into the song again.
    rig.settle();
    CHECK(rig.inSong("cutoff") == 400);
    CHECK(rig.inSong("resonance") != PlayingSynth::smallestThing);
    CHECK(rig.valueOf("cutoff") == 800);
    while (rig.newUndoSteps() > 0)
        rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("the button Save takes the sound of the song, and nothing that the controls only show while it plays")
{
    for (const auto kind : {SoundFolder::Kind::own, SoundFolder::Kind::song}) {
        const auto rig = std::make_unique<PlayingSynth>();
        REQUIRE(rig->instrument.saveAs("Mine", {kind}).ok());
        rig->playTo(2.5);
        REQUIRE(rig->valueOf("cutoff") == 4000);
        auto& save = rig->inTitle("Save sound");
        CHECK_FALSE(save.isEnabled()); // What is heard makes no difference.
        Pointer{*rig->tile("resonance")}.turnWheel(1);
        rig->settle();
        REQUIRE(rig->valueOf("cutoff") == 4000);
        REQUIRE(save.isEnabled());
        save.onClick();
        rig->settle();
        const auto& saved = kind == SoundFolder::Kind::own ? rig->own.all().front().sound.controls
                                                           : rig->app.editor.song().savedSounds.front().controls;
        CHECK(saved == rig->sound().controls);
        CHECK(saved.contains("resonance"));
        CHECK(saved.at("cutoff") == ControlValue{400.0});
    }
}

TEST_CASE("while the song plays, a control shows what is heard, and after Stop what the song has")
{
    PlayingSynth rig;
    int redrawn = 0;
    rig.tile("cutoff")->setCachedComponentImage(new Repaints{redrawn});
    rig.playTo(1.5);
    CHECK(rig.valueOf("cutoff") == 400);
    const bool isChanged = rig.instrument.differsFromPreset();
    redrawn = 0;
    rig.playTo(2.5);
    CHECK(rig.valueOf("cutoff") == 4000);
    CHECK(redrawn > 0);
    CHECK(rig.instrument.differsFromPreset() == isChanged);
    CHECK_FALSE(rig.instrument.isInNote(cutoff)); // Purple is only for a note that a hand would change.
    redrawn = 0;
    rig.playTo(5.5);
    CHECK(redrawn == 0); // Nothing has moved.
    rig.playTo(6.5);
    CHECK(rig.valueOf("cutoff") == 800);
    redrawn = 0;
    rig.stop();
    CHECK(rig.valueOf("cutoff") == 400);
    CHECK(redrawn > 0);
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("with Glide, a control moves along with the slide, in the steps of the engine")
{
    PlayingSynth rig;
    rig.putNote(6, {{"instrument.1.cutoff", 8000.0}}, true);
    rig.settle();
    rig.playTo(2.5);
    double last = rig.valueOf("cutoff");
    CHECK(last > 4000);
    for (const double step : {3.0, 3.5, 4.0, 4.5, 5.0, 5.5}) {
        rig.playTo(step);
        CHECK(rig.valueOf("cutoff") > last);
        last = rig.valueOf("cutoff");
        CHECK(static_cast<float>(last) == rig.madeOfCutoff());
    }
    CHECK(last < 8000);
    rig.playTo(6.5);
    CHECK(rig.valueOf("cutoff") == doctest::Approx(8000));
    rig.stop();
    CHECK(rig.valueOf("cutoff") == 400);
}

TEST_CASE("a turn begins at the number on the screen, and one Undo brings back the one of the song")
{
    const std::vector<std::pair<std::string, std::function<void(ControlTile&)>>> hands{
        {"a notch of the wheel", [](ControlTile& tile) { Pointer{tile}.turnWheel(1); }},
        {"a notch down", [](ControlTile& tile) { Pointer{tile}.turnWheel(-1); }},
        {"an arrow key", [](ControlTile& tile) { CHECK(tile.keyPressed(up)); }},
        {"an arrow key with Shift", [](ControlTile& tile) { CHECK(tile.keyPressed(shiftUp)); }},
        {"a drag",
         [](ControlTile& tile) {
             Pointer finger{tile};
             finger.press();
             finger.moveBy(0, -10);
             finger.release();
         }},
    };
    for (const auto& [what, hand] : hands) {
        CAPTURE(what);
        const double wanted = reachedFrom(4000, hand);
        REQUIRE(wanted != 4000);
        REQUIRE(std::abs(wanted - 4000) < 2500);

        const auto rig = std::make_unique<PlayingSynth>();
        rig->playTo(2.5);
        REQUIRE(rig->valueOf("cutoff") == 4000);
        hand(*rig->tile("cutoff"));
        CHECK(rig->valueOf("cutoff") == doctest::Approx(wanted)); // At once, also before the engine knows of it.
        CHECK(rig->inSong("cutoff") == doctest::Approx(wanted));
        rig->playTo(3.5);
        CHECK(rig->valueOf("cutoff") == doctest::Approx(wanted));
        CHECK_FALSE(rig->madeOfCutoff()); // It is heard.
        CHECK(rig->newUndoSteps() == 1);
        letTimeGoBy(400); // The hand has left the wheel or the key.
        rig->workspace.undo();
        CHECK(rig->app.editor.song() == rig->before);
        rig->playTo(4.5);
        CHECK(rig->valueOf("cutoff") == 400);
        rig->playTo(6.5); // The next automation note counts again.
        CHECK(rig->valueOf("cutoff") == 800);
    }
}

TEST_CASE("a drag goes on from its own start when the next automation note comes, and nothing jumps in the box")
{
    const auto drag = [](Pointer& finger, int moves) {
        for (int move = 0; move < moves; ++move)
            finger.moveBy(0, -10);
    };
    const auto after = [&](int moves) {
        return reachedFrom(4000, [&](ControlTile& tile) {
            Pointer finger{tile};
            finger.press();
            drag(finger, moves);
            finger.release();
        });
    };
    const double first = after(2), second = after(3);
    const auto rig = std::make_unique<PlayingSynth>();
    rig->playTo(5.5);
    Pointer finger{*rig->tile("cutoff")};
    finger.press();
    drag(finger, 2);
    CHECK(rig->inSong("cutoff") == doctest::Approx(first));
    rig->playTo(5.9);
    CHECK_FALSE(rig->madeOfCutoff());

    rig->playTo(6.5);
    CHECK(rig->madeOfCutoff() == 800.0f); // So it is heard, until the hand moves again.
    CHECK(rig->valueOf("cutoff") == doctest::Approx(first));
    CHECK(rig->inSong("cutoff") == doctest::Approx(first));
    drag(finger, 1);
    CHECK(rig->valueOf("cutoff") == doctest::Approx(second));
    CHECK(rig->inSong("cutoff") == doctest::Approx(second));
    rig->playTo(7.5);
    CHECK(rig->valueOf("cutoff") == doctest::Approx(second));
    CHECK_FALSE(rig->madeOfCutoff());
    finger.release();
    rig->playTo(8.5);
    CHECK(rig->valueOf("cutoff") == doctest::Approx(second));
    CHECK(rig->newUndoSteps() == 1);
    rig->workspace.undo();
    CHECK(rig->app.editor.song() == rig->before);
}

TEST_CASE("a hand that has not moved keeps the control still, and when it goes, the control shows what is heard")
{
    PlayingSynth rig;
    rig.playTo(5.5);
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    rig.playTo(6.5);
    CHECK(rig.valueOf("cutoff") == 4000);
    SUBCASE("without a movement")
    {
        finger.release();
        rig.playTo(6.6);
        CHECK(rig.valueOf("cutoff") == 800);
        CHECK(rig.app.editor.song() == rig.before);
    }
    SUBCASE("a movement then begins where the control stands")
    {
        finger.moveBy(0, -10);
        finger.release();
        rig.settle();
        CHECK(rig.inSong("cutoff") > 4000);
        CHECK(rig.valueOf("cutoff") == rig.inSong("cutoff"));
    }
}

TEST_CASE("Escape during a drag brings back what the song had, and does nothing before the first movement")
{
    for (const bool hasMoved : {false, true}) {
        CAPTURE(hasMoved);
        const auto rig = std::make_unique<PlayingSynth>();
        HiddenWindow window{*rig->page};
        rig->playTo(2.5);
        Pointer finger{*rig->tile("cutoff")};
        finger.press();
        if (hasMoved)
            finger.moveBy(0, -20);
        rig->playTo(3); // Long enough to be heard.
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        finger.moveBy(0, -20);
        finger.release();
        rig->playTo(3.5);
        CHECK(rig->app.editor.song() == rig->before);
        CHECK(rig->valueOf("cutoff") == (hasMoved ? 400 : 4000));
        CHECK(rig->madeOfCutoff().has_value() == !hasMoved); // What is heard is the same.
    }
}

TEST_CASE("a typed number is simply that number, also the one on the screen, and a field that nobody types in is not")
{
    PlayingSynth rig;
    rig.playTo(5.5);
    auto& tile = *rig.tile("cutoff");
    tile.startTyping();
    auto& field = find<juce::TextEditor>(tile, tile.getTitle());
    const auto onScreen = field.getText();
    rig.playTo(6.5); // The field stays open and stays as it is.
    REQUIRE(tile.isTyping());
    CHECK(field.getText() == onScreen);
    const auto pressReturn = [&] {
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle(); // The field tells it with a message.
        REQUIRE_FALSE(tile.isTyping());
    };
    SUBCASE("another one")
    {
        field.insertTextAtCaret("2000");
        pressReturn();
        rig.playTo(7);
        CHECK(rig.inSong("cutoff") == 2000);
        CHECK(rig.valueOf("cutoff") == 2000);
    }
    SUBCASE("the same one")
    {
        field.insertTextAtCaret(onScreen);
        pressReturn();
        rig.playTo(7);
        CHECK(rig.inSong("cutoff") == doctest::Approx(4000).epsilon(0.01));
        CHECK(rig.valueOf("cutoff") == rig.inSong("cutoff"));
    }
    SUBCASE("the one that the song has already, so that it is heard again")
    {
        field.insertTextAtCaret("400");
        pressReturn();
        rig.playTo(7);
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.valueOf("cutoff") == 400);
        CHECK_FALSE(rig.madeOfCutoff());
    }
    SUBCASE("nothing")
    {
        pressReturn();
        rig.playTo(7);
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.valueOf("cutoff") == 800);
    }
}

TEST_CASE("while Width slides, the list of waves is drawn again only for each whole percent")
{
    PlayingSynth rig;
    const auto& waveform = controlInfo(Control::waveform);
    rig.instrument.set(waveform, static_cast<double>(Waveform::pulse));
    rig.putNote(2, {{"instrument.1.width", 20.0}});
    rig.putNote(14, {{"instrument.1.width", 30.0}}, true);
    rig.rememberSong();
    rig.playTo(2.5);
    int drawnBoxes = 0, drawnWaves = 0;
    rig.tile("width")->setCachedComponentImage(new Repaints{drawnBoxes});
    buttonNamed(*rig.choices("waveform"), "Wave Pulse").setCachedComponentImage(new Repaints{drawnWaves});
    rig.playTo(13.5);
    CHECK(rig.valueOf("width") > 29);
    CHECK(drawnBoxes > 40);
    CHECK(drawnWaves >= 8);
    CHECK(drawnWaves <= 11);
}

TEST_CASE("lists and Arp move too, and a click on what the song has lets that be heard again")
{
    PlayingSynth rig;
    rig.putNote(4, {{"instrument.1.waveform", std::string{"saw"}}, {"instrument.1.arpeggio", std::string{"on"}}});
    rig.rememberSong();
    auto& waves = *rig.choices("waveform");
    const auto own = "Wave " + rig.instrument.nameOfWave(0);
    REQUIRE(own != "Wave Saw");
    rig.playTo(4.5);
    CHECK(buttonNamed(waves, "Wave Saw").getToggleState());
    CHECK_FALSE(buttonNamed(waves, own).getToggleState());
    CHECK(rig.inTitle("Arp").getToggleState());

    press(waves, own);
    rig.settle();
    CHECK(buttonNamed(waves, own).getToggleState());
    CHECK(rig.app.editor.song() == rig.before);
    CHECK(rig.newUndoSteps() == 0);
    rig.playTo(5.5);
    CHECK(buttonNamed(waves, own).getToggleState());

    rig.inTitle("Arp").triggerClick(); // It is lit, so this switches it off.
    rig.settle();
    rig.playTo(6);
    CHECK_FALSE(rig.inTitle("Arp").getToggleState());
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Arp that is held stays as it was at the press, and the release switches the other way from there")
{
    PlayingSynth rig;
    rig.putNote(4, {{"instrument.1.arpeggio", std::string{"on"}}});
    rig.rememberSong();
    HiddenWindow window{rig.page->titleRow()};
    auto& arp = rig.inTitle("Arp");
    rig.playTo(3.5);
    window.press(arp, 1'000'000);
    rig.playTo(4.5);
    CHECK(rig.workspace.isChangedInPlay(*ControlName::from("instrument.1.arpeggio")));
    CHECK_FALSE(arp.getToggleState());
    window.release(arp, 1'000'500);
    rig.settle();
    CHECK(arp.getToggleState());
    CHECK(rig.instrument.isArpeggiatorOn());
    CHECK(rig.newUndoSteps() == 1);
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Undo can take the instrument away whose Arp is held, while something else moves")
{
    PlayingSynth rig;
    rig.putNote(2, {{"instrument.1.cutoff", 4000.0}, {"instrument.2.arpeggio", std::string{"on"}}});
    rig.putNote(6, {{"instrument.1.cutoff", 8000.0}}, true);
    rig.rememberSong();
    rig.instrument.addCopy();
    rig.settle();
    REQUIRE(rig.app.editor.song().instruments.size() == 2);
    HiddenWindow window{rig.page->titleRow()};
    auto& arp = rig.inTitle("Arp");
    rig.playTo(2.5);
    REQUIRE(arp.getToggleState());
    window.press(arp, 1'000'000);
    rig.instrument.open(1); // As with the keyboard.
    rig.playTo(3);
    rig.workspace.undo();
    REQUIRE(rig.app.editor.song().instruments.size() == 1);
    double last = rig.valueOf("cutoff");
    for (const double step : {3.5, 4.0, 4.5}) {
        rig.playTo(step);
        CHECK(rig.valueOf("cutoff") > last);
        last = rig.valueOf("cutoff");
    }
    window.release(arp, 1'000'500);
    rig.settle();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("what automation moves opens no other oscillator, scrolls no list and lights up nothing in the display")
{
    PlayingSynth rig;
    rig.instrument.switchOscillator(2, true);
    rig.instrument.openOscillator(0);
    rig.putNote(4, {{"instrument.1.oscillator.3.tune", 7.0},
                    {"instrument.1.waveform", std::string{"hiss"}},
                    {"instrument.1.decay", 900.0}});
    rig.settle();
    letTimeGoBy(700); // What the setup has lit up goes out.
    auto& list = *rig.choices("waveform")->findParentComponentOfClass<juce::Viewport>();
    const auto view = list.getViewPosition();
    rig.playTo(4.5);
    rig.workspace.setLooping(true); // The page looks at everything again.
    rig.settle();
    CHECK(rig.instrument.oscillator() == 0);
    CHECK(list.getViewPosition() == view);

    auto& display = find<SynthDisplay>(*rig.page, "Display");
    const auto picture = [&] { return display.createComponentSnapshot(display.getLocalBounds()); };
    const auto now = picture();
    letTimeGoBy(700);
    const auto later = picture();
    bool isSame = true;
    for (int y = 0; y < now.getHeight(); ++y)
        for (int x = 0; x < now.getWidth(); ++x)
            isSame = isSame && now.getPixelAt(x, y) == later.getPixelAt(x, y);
    CHECK(isSame);
    CHECK(rig.instrument.valueIn(2, controlInfo(Control::tune)) == 7);
}

TEST_CASE("an armed note keeps the controls for itself while the song plays, and a selected one does not")
{
    PlayingSynth rig;
    rig.workspace.setWriting(false);
    rig.workspace.showSide(PatternSide::automation);
    rig.workspace.tapSlot({0, 6});
    rig.settle();
    REQUIRE(rig.valueOf("cutoff") == 800);
    rig.playTo(1.5);
    CHECK(rig.valueOf("cutoff") == 400);
    rig.playTo(2.5);
    CHECK(rig.valueOf("cutoff") == 4000);
    rig.workspace.setArmed(true);
    rig.settle();
    rig.playTo(3.5);
    CHECK(rig.valueOf("cutoff") == 800);
    CHECK(rig.instrument.isInNote(cutoff));
    rig.workspace.setArmed(false);
    rig.playTo(4.5);
    CHECK(rig.valueOf("cutoff") == 4000);
    rig.stop();
    CHECK(rig.valueOf("cutoff") == 800); // Nothing plays, so the selected note shows what it changes.
}

TEST_CASE("another song shows its own settings, and nothing moves for a page that is not there")
{
    PlayingSynth rig;
    rig.playTo(2.5);
    REQUIRE(rig.valueOf("cutoff") == 4000);
    REQUIRE(rig.workspace.openSong(songWithFourPatterns()).ok());
    CHECK(rig.valueOf("cutoff") == cutoff.defaultValue);
    rig.settle();
    rig.run(480);
    CHECK(rig.valueOf("cutoff") == cutoff.defaultValue);

    REQUIRE(rig.workspace.openSong(rig.before).ok());
    rig.settle();
    rig.closePage();
    rig.played = 0;
    rig.playTo(2.5);
    REQUIRE(rig.madeOfCutoff() == 4000.0f);
    CHECK(&rig.workspace.songOnControls() == &rig.app.editor.song());
    rig.openPage();
    rig.run(480); // It shows it with the next screen refresh, and does not wait for the next note.
    CHECK(rig.valueOf("cutoff") == 4000);
}

TEST_CASE("with two songs, the controls show the one in view, and move again when the one that plays comes back")
{
    PlayingSynth rig;
    rig.playTo(4.5);
    REQUIRE(rig.valueOf("cutoff") == 4000);
    SongAside other{songWithFourPatterns()};
    rig.workspace.swapSong(other);
    rig.settle();
    rig.run(480);
    CHECK(rig.valueOf("cutoff") == cutoff.defaultValue);
    CHECK(&rig.workspace.songOnControls() == &rig.app.editor.song());
    rig.workspace.swapSong(other);
    rig.run(480);
    rig.settle();
    CHECK(rig.valueOf("cutoff") == 4000);
    CHECK(rig.app.editor.song() == rig.before);
    CHECK(rig.newUndoSteps() == 0);
}

TEST_CASE("Arp in the title shows what is heard, also while the list of sounds is open")
{
    PlayingSynth rig;
    rig.putNote(2, {{"instrument.1.arpeggio", std::string{"on"}}});
    rig.putNote(6, {{"instrument.1.arpeggio", std::string{"off"}}});
    rig.rememberSong();
    rig.playTo(2.5);
    rig.page->show(SynthPage::Shows::sounds);
    rig.playTo(5.5);
    CHECK(rig.inTitle("Arp").getToggleState());
    rig.playTo(6.5);
    CHECK_FALSE(rig.inTitle("Arp").getToggleState());
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a box that is held or typed in stays when automation of another one would take it away, until it is let go")
{
    struct Case {
        std::string held, start, typed;
        std::string other, inSong, heard;
        std::string inItsPlace; ///< Empty when the box only goes grey.
    };
    const std::vector<Case> cases{
        {"width", "25", "30", "waveform", "pulse", "hiss", ""},
        {"arpeggio_3", "0", "7", "arpeggio", "on", "off", ""},
        {"lfo_hz", "1", "2", "lfo_sync", "off", "on", "lfo_steps"},
        {"length_ms", "300", "450", "length_sync", "off", "on", "length_steps"},
    };
    for (const auto& each : cases)
        for (const bool isTyping : {false, true}) {
            CAPTURE(each.held);
            CAPTURE(isTyping);
            const auto rig = std::make_unique<PlayingSynth>();
            const auto held = *ControlName::from("instrument.1." + each.held);
            const auto other = *ControlName::from("instrument.1." + each.other);
            REQUIRE(rig->workspace.moveControl(other, each.inSong));
            REQUIRE(rig->workspace.moveControl(held, std::stod(each.start)));
            ControlChanges changes;
            changes[other.text()] = each.heard;
            rig->putNote(4, changes);
            rig->rememberSong();

            rig->playTo(3.5);
            auto* box = rig->tile(each.held);
            REQUIRE(box != nullptr);
            REQUIRE(box->isEnabled());
            Pointer finger{*box};
            if (isTyping) {
                box->startTyping();
            } else {
                finger.press();
                finger.moveBy(0, -20);
            }
            const double first = rig->inSong(each.held);
            rig->playTo(4.5);
            REQUIRE(rig->workspace.isChangedInPlay(other));
            REQUIRE(rig->tile(each.held) == box);
            CHECK(box->isHeld());
            CHECK(box->isEnabled());
            CHECK((each.inItsPlace.empty() || rig->tile(each.inItsPlace) == nullptr));
            if (isTyping) {
                REQUIRE(box->isTyping());
                auto& field = find<juce::TextEditor>(*box, box->getTitle());
                field.insertTextAtCaret(each.typed);
                field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
            } else {
                finger.moveBy(0, -20);
                CHECK(rig->inSong(each.held) > first);
                finger.release();
            }
            rig->settle();
            if (isTyping)
                CHECK(rig->inSong(each.held) == std::stod(each.typed));
            const auto* boxNow = rig->tile(each.held);
            if (each.inItsPlace.empty()) {
                REQUIRE(boxNow != nullptr);
                CHECK_FALSE(boxNow->isEnabled());
            } else {
                CHECK(boxNow == nullptr);
                CHECK(rig->tile(each.inItsPlace) != nullptr);
            }
            CHECK(rig->newUndoSteps() == 1);
            rig->workspace.undo();
            CHECK(rig->app.editor.song() == rig->before);
        }
}

TEST_CASE("Arp that automation switches on brings the line about its pitches, but not when a note of the song sets one")
{
    PlayingSynth rig;
    const auto hint = [&] { return find<juce::Component>(*rig.page, "Controls").getDescription(); };
    REQUIRE(rig.instrument.text(controlInfo(Control::arpeggio2)) == "Off");
    rig.putNote(3, {{"instrument.1.arpeggio", std::string{"on"}}});
    rig.rememberSong();
    rig.playTo(2.5);
    CHECK(hint().isEmpty());
    rig.playTo(4.5);
    CHECK(rig.valueOf("arpeggio") == 1);
    CHECK(hint() == "Set Pitch 1 to hear Arp");
    rig.stop();
    CHECK(hint().isEmpty());

    rig.putNote(8, {{"instrument.1.arpeggio_2", 12.0}});
    rig.rememberSong();
    rig.playTo(4.5); // Before the pitch comes.
    CHECK(rig.valueOf("arpeggio") == 1);
    CHECK(hint().isEmpty());
}
