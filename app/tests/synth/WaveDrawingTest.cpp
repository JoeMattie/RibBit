// Drawing a wave in the display of the synth page.

#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"

#include <array>
#include <chrono>

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
struct DrawingRig : SynthRig {
    DrawingRig() : SynthRig{controlTable(), builtInPresets()}
    {
        openPage();
        put("waveform", "saw");
    }

    void put(const char* id, const ControlValue& value)
    {
        REQUIRE(app.workspace.change(setInstrumentControl(instrument.number(), id, value)));
        settle();
    }
    juce::Component& display() { return test::find<SynthDisplay>(*page, "Display"); }
    void drawNew()
    {
        test::press(*page, "Draw new");
        settle();
    }
    bool isDrawing() { return nameLine().isVisible(); }
    juce::TextEditor& name() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the wave"); }
    juce::Component& nameLine() { return *name().getParentComponent(); }
    juce::Button& save() { return test::buttonNamed(nameLine(), "Save"); }

    // From edge to edge, up to the middle and down again, or the other way round.
    void draw(bool isHill = true)
    {
        const auto area = display().getLocalBounds().toFloat();
        Pointer pointer{display()};
        pointer.press(isHill ? area.getBottomLeft() : area.getTopLeft());
        const auto height = isHill ? -area.getHeight() : area.getHeight();
        pointer.moveBy(area.getWidth() / 2, height);
        pointer.releaseAfter(area.getWidth() / 2, -height);
        settle();
    }
    const DrawnWave* drawnWave() { return drawnWaveIn(sound().controls); }
    int middleOfDrawing() { return drawnWave()->points.at(drawnWave()->points.size() / 2); }
    juce::Image picture() { return display().createComponentSnapshot(display().getLocalBounds()); }
};

const ControlValue saw{"saw"};
const ControlValue drawn{"drawn"};

bool isSame(const juce::Image& one, const juce::Image& other)
{
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return one.getBounds() == other.getBounds();
}

// Somebody who also plays notes into the pattern. Time goes by only in hear().
struct PlayingRig : DrawingRig {
    PlayingRig() { app.workspace.setWriting(true); }

    void record()
    {
        app.workspace.setRecordOn(true);
        app.workspace.togglePlay();
        hear(50);
        REQUIRE(app.workspace.isRecording());
    }
    void hear(int milliseconds)
    {
        constexpr int block = 10;
        std::array<float, 48 * block> left{}, right{};
        for (int done = 0; done < milliseconds; done += block) {
            app.engine.process(left.data(), right.data(), static_cast<int>(left.size()), clock);
            clock += std::chrono::milliseconds{block};
            model.refreshHeardPlayhead();
            app.workspace.hearSteps();
        }
    }
    void playNote()
    {
        const auto before = notes();
        const auto press = app.workspace.pressKey(Pitch{60});
        hear(100);
        app.workspace.letGo(press);
        hear(400);
        REQUIRE(notes() != before);
    }
    std::vector<Pattern> notes() const { return app.editor.song().patterns; }
    void leave(const juce::String& how)
    {
        if (how == "Escape")
            CHECK(page->goBack());
        else
            test::press(nameLine(), how);
        settle();
        CHECK_FALSE(isDrawing());
    }
};
} // namespace

TEST_CASE("a wave is drawn in the display, named and saved, and is in the list from then on")
{
    DrawingRig rig;
    const auto before = rig.sound();
    const auto stepsBefore = test::undoStepsIn(rig.app.editor);
    rig.draw(); // Nothing happens before Draw new.
    CHECK(rig.sound() == before);

    rig.drawNew();
    CHECK(rig.isDrawing());
    CHECK(rig.name().getText() == "Mine 1");
    CHECK_FALSE(rig.save().isEnabled()); // There is nothing yet.
    CHECK(rig.sound() == before);
    CHECK(rig.inTitle("Hold to hear").isVisible());

    rig.draw();
    CHECK(rig.sound().controls.at("waveform") == drawn); // One hears it at once.
    CHECK(rig.middleOfDrawing() == 10'000);
    CHECK(rig.isDrawing());
    rig.name().setText("Tent");
    rig.settle();
    REQUIRE(rig.save().isEnabled());
    rig.save().onClick();
    rig.settle();

    CHECK_FALSE(rig.isDrawing());
    CHECK(rig.sound().controls.at("waveform") == drawn);
    CHECK(rig.drawnWave()->name == "Tent");
    CHECK(rig.middleOfDrawing() == 10'000);
    CHECK(test::buttonNamed(*rig.page, "Wave Tent").getToggleState());
    CHECK(rig.display().getDescription().startsWith("One cycle of Tent, Width 50%"));

    CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore + 1); // The whole drawing.
    rig.app.workspace.undo();
    CHECK(rig.sound() == before);
}

TEST_CASE("while somebody draws, the drawing takes the place of the waves and the display together")
{
    DrawingRig rig;
    auto& list = *rig.choices("waveform")->findParentComponentOfClass<juce::Viewport>();
    const auto ofList = list.getBounds();
    const auto ofDisplay = rig.display().getBounds();
    const auto isAsBefore = [&] {
        return list.isVisible() && list.getBounds() == ofList && rig.display().getBounds() == ofDisplay;
    };
    REQUIRE(isAsBefore());

    for (const auto* end : {"Cancel", "Save"}) {
        CAPTURE(end);
        rig.drawNew();
        CHECK_FALSE(list.isVisible());
        CHECK(rig.display().getBounds() == ofList.getUnion(ofDisplay));
        rig.draw();
        CHECK(rig.middleOfDrawing() == 10'000);
        test::press(rig.nameLine(), end);
        rig.settle();
        CHECK(isAsBefore());
    }

    const auto window = rig.page->getBounds();
    rig.drawNew();
    rig.page->setSize(window.getWidth() + 200, window.getHeight());
    CHECK_FALSE(list.isVisible());
    CHECK(rig.display().getX() == list.getX());
    rig.page->setBounds(window);
    test::press(rig.nameLine(), "Cancel");
    rig.settle();
    CHECK(isAsBefore());
}

TEST_CASE("the keyboard goes from the waves to the drawing and back, and to no other control")
{
    DrawingRig rig;
    const test::HiddenWindow window{*rig.page};
    auto& waves = *rig.choices("waveform");
    waves.grabKeyboardFocus();
    REQUIRE(waves.hasKeyboardFocus(false));
    rig.drawNew();
    CHECK(rig.display().hasKeyboardFocus(false));
    CHECK(rig.page->goBack());
    rig.settle();
    CHECK(waves.hasKeyboardFocus(false));
}

TEST_CASE("the next stroke takes the place of the one before, and Undo goes back through them")
{
    DrawingRig rig;
    const auto before = rig.sound();
    rig.drawNew();
    rig.draw();
    const auto hill = rig.sound();
    rig.draw(false);
    CHECK(rig.middleOfDrawing() == -10'000);

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.sound() == hill);
    CHECK(rig.isDrawing());
    CHECK(rig.save().isEnabled());
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.sound() == before);
    CHECK(rig.isDrawing());
    CHECK_FALSE(rig.save().isEnabled());
    rig.app.workspace.redo();
    rig.settle();
    CHECK(rig.sound() == hill);
    rig.save().onClick();
    rig.settle();
    CHECK(rig.middleOfDrawing() == 10'000);
    CHECK(rig.drawnWave()->name == "Mine 1");
}

TEST_CASE("whoever leaves without Save gets the earlier wave back, and the song is as it was")
{
    DrawingRig rig;
    const auto before = rig.app.editor.song();
    const auto stepsBefore = test::undoStepsIn(rig.app.editor);
    rig.drawNew();
    rig.draw();
    rig.draw(false);
    REQUIRE(rig.app.editor.song() != before);

    SUBCASE("with Cancel")
    {
        test::press(rig.nameLine(), "Cancel");
    }
    SUBCASE("with Escape, which does not close the panel then")
    {
        CHECK(rig.page->goBack());
        CHECK_FALSE(rig.page->goBack());
    }
    SUBCASE("by closing the panel")
    {
        rig.closePage();
        CHECK(rig.app.editor.song() == before);
        rig.openPage();
    }
    SUBCASE("for another oscillator")
    {
        test::press(*rig.page, "Oscillator 2, off");
        rig.settle(); // What the drawing takes back in the first one does not open that again.
        CHECK(rig.instrument.oscillator() == 1);
    }
    SUBCASE("for another instrument")
    {
        rig.instrument.open(2);
    }
    rig.settle();
    CHECK_FALSE(rig.isDrawing());
    CHECK(rig.app.editor.song() == before);
    CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore);
}

TEST_CASE("Draw new does nothing while an automation note is armed, and a message says why")
{
    DrawingRig rig;
    rig.armNote();
    const test::Ear ear{rig.app.workspace};
    const auto before = rig.app.editor.song();
    rig.drawNew();
    CHECK(ear.message.contains("Armed"));
    CHECK_FALSE(rig.isDrawing());
    rig.draw();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.app.workspace.isArmed());
}

TEST_CASE("whoever arms an automation note during a drawing gets the earlier wave back, and the note stays armed")
{
    for (const bool isNoteThere : {true, false}) { // Or else it comes after the strokes in the history.
        CAPTURE(isNoteThere);
        DrawingRig rig;
        if (isNoteThere) {
            rig.app.workspace.showSide(PatternSide::automation);
            rig.app.workspace.putAutomationNote({0, 4});
        }
        const auto before = rig.sound();
        rig.drawNew();
        rig.draw();
        rig.draw(false);
        REQUIRE(rig.sound() != before);
        rig.armNote();
        CHECK_FALSE(rig.isDrawing());
        CHECK(rig.sound() == before);
        CHECK(rig.app.workspace.isArmed());
        CHECK(rig.inArmedNote().empty());
    }
}

TEST_CASE("Undo from before the drawing opens the oscillator that it changes, and the drawing ends")
{
    DrawingRig rig;
    rig.instrument.switchOscillator(1, true);
    rig.instrument.openOscillator(1);
    rig.settle();
    const auto before = rig.app.editor.song();
    rig.instrument.set(controlInfo(Control::tune), 7);
    rig.settle();
    rig.instrument.openOscillator(0);
    rig.settle();
    rig.drawNew();
    rig.draw();

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.isDrawing());
    CHECK(rig.instrument.oscillator() == 0);
    rig.app.workspace.undo();
    rig.settle();
    CHECK_FALSE(rig.isDrawing());
    CHECK(rig.instrument.oscillator() == 1);
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("what else is changed between two strokes stays, whether the drawing is saved or not")
{
    for (const bool isSaved : {true, false}) {
        CAPTURE(isSaved);
        DrawingRig rig;
        rig.drawNew();
        rig.draw();
        rig.instrument.set(controlInfo(Control::width), 20);
        rig.settle();
        CHECK(rig.isDrawing());
        rig.draw(false);
        (isSaved ? rig.save() : test::buttonNamed(rig.nameLine(), "Cancel")).onClick();
        rig.settle();
        CHECK(rig.valueOf("width") == 20);
        CHECK(rig.sound().controls.at("waveform") == (isSaved ? drawn : saw));
        CHECK((rig.drawnWave() != nullptr) == isSaved);
        if (isSaved)
            CHECK(rig.middleOfDrawing() == -10'000);
    }
}

TEST_CASE("notes that are recorded while somebody draws stay, and the wave is the saved or the earlier one")
{
    for (const auto& end : std::vector<std::string>{"Save", "Cancel", "Escape"})
        for (const auto& strokes : std::vector<std::string>{"before", "during", "before and during"})
            for (const auto goesOn : {true, false}) {
                CAPTURE(end);
                CAPTURE(strokes);
                CAPTURE(goesOn);
                PlayingRig rig;
                const auto before = rig.sound();
                rig.drawNew();
                if (strokes.find("before") != std::string::npos)
                    rig.draw(false);
                rig.record();
                if (strokes.find("during") != std::string::npos)
                    rig.draw();
                rig.playNote();
                if (!goesOn)
                    rig.app.workspace.setRecordOn(false);
                const auto recorded = rig.notes();
                const auto last = rig.middleOfDrawing();
                rig.leave(end);

                CHECK(rig.notes() == recorded);
                CHECK(rig.app.workspace.isRecording() == goesOn);
                if (end == "Save") {
                    CHECK(rig.sound().controls.at("waveform") == drawn);
                    CHECK(rig.drawnWave()->name == "Mine 1");
                    CHECK(rig.middleOfDrawing() == last);
                } else {
                    CHECK(rig.sound() == before);
                }
                if (goesOn)
                    rig.playNote();
            }
}

TEST_CASE("Save and Cancel do not end a recording that has no notes yet")
{
    for (const auto& end : std::vector<std::string>{"Save", "Cancel"}) {
        CAPTURE(end);
        PlayingRig rig;
        rig.drawNew();
        rig.draw();
        rig.record();
        rig.leave(end);
        CHECK(rig.app.workspace.isRecording());
        rig.playNote();
    }
}

TEST_CASE("a key that still waits for its chord is written when the drawing ends, and stays")
{
    for (const auto& end : std::vector<std::string>{"Save", "Cancel"}) {
        CAPTURE(end);
        PlayingRig rig;
        const auto slot = rig.app.workspace.cursor();
        rig.app.workspace.letGo(rig.app.workspace.pressKey(Pitch{60}));
        rig.app.workspace.tapSlot(slot);
        rig.drawNew();
        rig.draw();
        const auto oneKey = rig.notes();
        rig.app.workspace.pressKey(Pitch{60}); // It is there already, so the stroke is still the newest step.
        rig.clock += std::chrono::milliseconds{200};
        rig.app.workspace.pressKey(Pitch{64});
        REQUIRE(rig.app.workspace.hasWaitingKeys());
        REQUIRE(rig.notes() == oneKey);
        rig.leave(end);
        CHECK(rig.notes() != oneKey);
        CHECK_FALSE(rig.app.workspace.hasWaitingKeys());
    }
}

TEST_CASE("drawing anew keeps an earlier drawn wave until Save, and suggests another name")
{
    DrawingRig rig;
    const DrawnWave first{"mine 1", {0, 9'000, 0}};
    rig.put("drawn_wave", first);
    rig.put("waveform", "drawn");
    rig.drawNew();
    CHECK(rig.name().getText() == "Mine 2");
    CHECK_FALSE(rig.save().isEnabled());
    rig.draw(false);
    test::press(rig.nameLine(), "Cancel");
    rig.settle();
    CHECK(*rig.drawnWave() == first);
    CHECK(rig.sound().controls.at("waveform") == drawn);
}

TEST_CASE("a name is needed, and a built-in wave keeps its own")
{
    DrawingRig rig;
    rig.drawNew();
    rig.draw();
    for (const juce::String name : {"", "  ", "saw"}) {
        CAPTURE(name);
        rig.name().setText(name);
        rig.settle();
        CHECK_FALSE(rig.save().isEnabled());
        rig.name().onReturnKey();
        CHECK(rig.isDrawing());
    }
    rig.name().setText(juce::CharPointer_UTF8("Zähne"));
    rig.settle();
    rig.name().onReturnKey();
    rig.settle();
    CHECK(rig.drawnWave()->name == "Zähne");
}

TEST_CASE("a click or a flat stroke leaves the wave that was drawn")
{
    DrawingRig rig;
    rig.drawNew();
    rig.draw();
    const auto hill = rig.sound();
    const auto picture = rig.picture();
    Pointer pointer{rig.display()};
    pointer.press({40, 40});
    CHECK_FALSE(isSame(rig.picture(), picture)); // The next stroke clears it as soon as it begins.
    pointer.release();
    rig.settle();
    CHECK(rig.sound() == hill);
    CHECK(isSame(rig.picture(), picture));
    pointer.press({40, 40});
    pointer.releaseAfter(100, 0);
    rig.settle();
    CHECK(rig.sound() == hill);
}

TEST_CASE("the display shows the closed and enlarged wave when a stroke ends, without its Width")
{
    DrawingRig rig;
    const auto waveBefore = rig.picture();
    rig.drawNew();
    CHECK_FALSE(isSame(rig.picture(), waveBefore));
    rig.draw();
    const auto large = *rig.drawnWave();

    Pointer pointer{rig.display()};
    const auto area = rig.display().getLocalBounds().toFloat();
    pointer.press({0, area.getCentreY()});
    pointer.moveBy(area.getWidth() / 2, -10);
    pointer.releaseAfter(area.getWidth() / 2, 10);
    const auto& points = rig.drawnWave()->points;
    REQUIRE(points.size() == large.points.size());
    for (size_t index = 0; index < points.size(); ++index)
        CHECK(std::abs(points[index] - large.points[index]) <= 1);
    const auto closed = rig.picture();
    rig.instrument.set(controlInfo(Control::width), 20);
    rig.settle();
    CHECK(isSame(rig.picture(), closed));
}

TEST_CASE("a drawn wave comes back unchanged with the saved song and with a saved sound")
{
    DrawingRig rig;
    rig.drawNew();
    rig.draw();
    rig.save().onClick();
    rig.settle();
    const auto rules = soundRulesOf(controlTable());
    const auto song = songFromText(songToText(rig.app.editor.song(), rules).value(), rules);
    REQUIRE(song.ok());
    CHECK(song.value().song == finishedSong(rig.app.editor.song(), rules));
    CHECK(song.value().song.instruments.at(0).controls.at("drawn_wave") == ControlValue{*rig.drawnWave()});

    REQUIRE(rig.instrument.saveAs("My sound").ok());
    const auto sound = soundFromText(soundToText(rig.own.all().at(0).sound, rules).value(), rules);
    REQUIRE(sound.ok());
    CHECK(sound.value().sound.controls == finishedSound(rig.sound(), rules).controls);
}

TEST_CASE("a finger draws like the mouse, also when it leaves the display")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector<Source> sources{Source::mouse};
#if !JUCE_MAC
    sources.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(source);
        DrawingRig rig;
        test::HiddenWindow window{*rig.page};
        rig.drawNew();
        const auto& display = rig.display();
        const auto area = display.getLocalBounds().toFloat();
        window.pressAt(display, {1, area.getBottom() - 1}, 1000, source);
        window.dragTo(display, {area.getCentreX(), -30}, 1010, source);
        window.dragTo(display, {area.getRight() + 50, area.getBottom() + 30}, 1020, source);
        CHECK(rig.drawnWave() == nullptr); // Not before it is up.
        window.releaseAt(display, {area.getRight() + 50, area.getBottom() + 30}, 1030, source);
        rig.settle();
        REQUIRE(rig.drawnWave() != nullptr);
        CHECK(rig.drawnWave()->points.front() == -10'000);
        CHECK(rig.middleOfDrawing() > 9'000);
        CHECK(rig.isDrawing());
    }
}
