#include "SynthRig.h"
#include "files/SynthRules.h"
#include "synth/ToText.h"
#include "songfile/format/SoundText.h"

#include <array>
#include <set>

using namespace iconsequence;
using test::Pointer;

namespace {
struct WidthRig : test::SynthRig {
    WidthRig() : SynthRig(controlTable(), builtInPresets())
    {
        openPage();
        REQUIRE(tile("width") != nullptr);
    }

    ControlTile& knob() { return *tile("width"); }
    double value() const { return valueOf("width"); }

    void chooseWave(const juce::String& name)
    {
        test::press(*page, "Wave " + name);
        settle();
    }

    void type(const juce::String& text)
    {
        knob().startTyping();
        auto& field = test::find<juce::TextEditor>(knob(), knob().getTitle());
        field.setText(text);
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        settle();
    }

    void setWidth(double width)
    {
        instrument.set(controlInfo(Control::width), width);
        settle();
    }

    void pressKey(int keyCode)
    {
        CHECK(knob().keyPressed(juce::KeyPress{keyCode}));
        knob().letGo();
        settle();
    }

    void turnWheel(int notches)
    {
        Pointer{knob()}.turnWheel(notches);
        knob().letGo();
        settle();
    }

    void undo()
    {
        app.workspace.undo();
        settle();
    }

    juce::Image pictureOf(const juce::String& wave)
    {
        auto& button = test::buttonNamed(*page, "Wave " + wave);
        return button.createComponentSnapshot(button.getLocalBounds());
    }
};

bool isSamePicture(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}
} // namespace

TEST_CASE("there are 15 waves and the drawn one, and Pulse stands where Square was, after Stair Saw")
{
    WidthRig rig;
    const auto& waves = controlInfo(Control::waveform).choices;
    CHECK(waves.size() == 16);
    CHECK(waves.back().id == drawnWaveform);
    CHECK(waves[4].name == "Stair Saw");
    CHECK(waves[5].name == "Pulse");
    CHECK(test::buttonNamed(*rig.page, "Wave Pulse").getToggleState());
}

TEST_CASE("Width stands below Sub with every wave, and is grey for Hiss and Clap")
{
    WidthRig rig;
    const auto sub = rig.tile("sub_level")->getBounds();
    const auto below = rig.knob().getBounds();
    CHECK(below.getX() == sub.getX());
    CHECK(below.getHeight() == sub.getHeight());
    CHECK(below.getY() > sub.getBottom());
    CHECK(below.getY() - sub.getBottom() < 10);

    for (const auto& wave : controlInfo(Control::waveform).choices.first(15)) { // Without the drawn one.
        CAPTURE(wave.id);
        rig.chooseWave(toText(wave.name));
        const std::set<std::string_view> noise{"hiss", "clap"};
        CHECK(rig.knob().isEnabled() == !noise.contains(wave.id));
        CHECK((rig.knob().getAlpha() < 1) == noise.contains(wave.id));
        CHECK(rig.knob().getBounds() == below);
        CHECK(rig.tile("sub_level")->getBounds() == sub);
        CHECK(rig.tile("sub_level")->isEnabled());
    }
}

TEST_CASE("a grey Width shows its value, and nothing that somebody does to it changes the song")
{
    WidthRig rig;
    rig.setWidth(20);
    rig.chooseWave("Hiss");
    REQUIRE_FALSE(rig.knob().isEnabled());
    const auto song = rig.app.editor.snapshot();

    Pointer pointer{rig.knob()};
    pointer.press();
    pointer.moveBy(-40, 0);
    pointer.release();
    pointer.turnWheel(1);
    pointer.doubleTap();
    test::letTimeGoBy(400);
    CHECK_FALSE(rig.knob().isTyping());
    CHECK_FALSE(rig.knob().keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK_FALSE(rig.knob().keyPressed(juce::KeyPress{'7', juce::ModifierKeys{}, '7'}));
    const auto handler = rig.knob().createAccessibilityHandler();
    auto& forScreenReaders = *handler->getValueInterface();
    CHECK(forScreenReaders.isReadOnly());
    CHECK(forScreenReaders.getCurrentValue() == 20);
    forScreenReaders.setValue(30);
    rig.settle();
    CHECK(rig.app.editor.snapshot() == song);

    rig.chooseWave("Saw");
    CHECK(rig.knob().isEnabled());
    CHECK(rig.value() == 20);
    rig.type("30");
    CHECK(rig.value() == 30);
}

TEST_CASE("Width can go into a note while the sound is a noise, unless the note chooses the noise itself")
{
    WidthRig rig;
    rig.chooseWave("Hiss");
    REQUIRE_FALSE(rig.knob().isEnabled());
    auto& workspace = rig.app.workspace;
    workspace.showSide(PatternSide::automation);
    workspace.putAutomationNote({0, 4});
    workspace.setArmed(true);
    rig.settle();
    CHECK(rig.knob().isEnabled()); // An earlier note can have chosen another wave.
    workspace.setArmed(false);
    rig.settle();
    CHECK_FALSE(rig.knob().isEnabled());
    workspace.setArmed(true);
    rig.settle();
    rig.type("30");
    workspace.setArmed(false); // It is still selected, so what it changes belongs to it.
    rig.settle();
    CHECK(rig.knob().isEnabled());
    workspace.setArmed(true);
    rig.settle();

    rig.chooseWave("Clap");
    CHECK_FALSE(rig.knob().isEnabled());
    rig.chooseWave("Saw");
    CHECK(rig.knob().isEnabled());

    workspace.setArmed(false);
    workspace.tapSlot({0, 12});
    rig.settle();
    CHECK_FALSE(rig.knob().isEnabled());
}

TEST_CASE("a turn of Width and a number that somebody types go on when noise is chosen, and then Width is grey")
{
    WidthRig rig;
    rig.setWidth(20);
    const auto chooseNoise = [&] {
        rig.instrument.set(controlInfo(Control::waveform), static_cast<double>(Waveform::clap));
        rig.settle();
        CHECK(rig.knob().isEnabled());
    };
    SUBCASE("a drag")
    {
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(-10, 0);
        const auto dragged = rig.value();
        CHECK(dragged < 20);
        chooseNoise();
        pointer.moveBy(-10, 0);
        CHECK(rig.value() < dragged);
        pointer.release();
    }
    SUBCASE("typing")
    {
        rig.knob().startTyping("3");
        chooseNoise();
        REQUIRE(rig.knob().isTyping());
        auto& field = test::find<juce::TextEditor>(rig.knob(), rig.knob().getTitle());
        field.setText("30");
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.value() == 30);
    }
    CHECK_FALSE(rig.knob().isEnabled());
}

TEST_CASE("a digit opens no field in a Width that only the hand keeps from going grey")
{
    WidthRig rig;
    Pointer pointer{rig.knob()};
    pointer.press();
    rig.instrument.set(controlInfo(Control::waveform), static_cast<double>(Waveform::hiss));
    rig.settle();
    REQUIRE(rig.knob().isEnabled());
    const auto song = rig.app.editor.snapshot();

    rig.knob().keyPressed(juce::KeyPress{'3', juce::ModifierKeys{}, '3'});
    CHECK_FALSE(rig.knob().isTyping());
    CHECK_FALSE(rig.knob().isEnabled());
    pointer.moveBy(-10, 0);
    pointer.release();
    rig.settle();
    CHECK(rig.app.editor.snapshot() == song);
}

TEST_CASE("Width is dragged, turned, stepped and typed, a double tap brings 50% back, and each is one undo step")
{
    WidthRig rig;
    CHECK(rig.value() == 50);

    Pointer pointer{rig.knob()};
    pointer.press();
    pointer.moveBy(-40, 0);
    pointer.moveBy(-40, 0);
    pointer.moveBy(0, 30);
    pointer.release();
    rig.settle();
    CHECK(rig.value() == 28);

    pointer.turnWheel(1);
    test::letTimeGoBy(400);
    CHECK(rig.value() == 29);

    CHECK(rig.knob().keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    test::letTimeGoBy(400);
    CHECK(rig.value() == 28);

    rig.type("37,4 %");
    CHECK(rig.value() == 37.4);
    rig.type("2");
    CHECK(rig.value() == 5);
    rig.type("6.25");
    CHECK(rig.value() == 6.25);

    Pointer{rig.knob()}.doubleTap();
    rig.settle();
    CHECK(rig.value() == 50);

    for (const auto before : {6.25, 5.0, 37.4, 28.0, 29.0, 28.0, 50.0}) {
        rig.undo();
        CHECK(rig.value() == before);
    }
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a slow drag, the wheel and the arrow keys all stop at 25, 12.5 and 6.25%")
{
    WidthRig rig;
    std::set<double> seen;
    SUBCASE("a drag, pixel by pixel")
    {
        Pointer pointer{rig.knob()};
        pointer.press();
        for (int moved = 0; moved < 240; ++moved) {
            pointer.moveBy(-1, 0);
            seen.insert(rig.value());
        }
        pointer.release();
    }
    SUBCASE("the wheel")
    {
        for (int notch = 0; notch < 47; ++notch) {
            Pointer{rig.knob()}.turnWheel(-1);
            seen.insert(rig.value());
        }
    }
    SUBCASE("a key")
    {
        for (int press = 0; press < 47; ++press) {
            rig.knob().keyPressed(juce::KeyPress{juce::KeyPress::leftKey});
            seen.insert(rig.value());
        }
    }
    CHECK(rig.value() == 5);
    CHECK(seen.size() >= 47);
    for (const auto width : {25.0, 12.5, 6.25})
        CHECK(seen.contains(width));
}

TEST_CASE("the pictures of all waves with a width follow it during a drag, and noise stays")
{
    WidthRig rig;
    const auto square = rig.pictureOf("Pulse");
    const auto saw = rig.pictureOf("Saw");
    const auto hiss = rig.pictureOf("Hiss");
    Pointer pointer{rig.knob()};
    pointer.press();
    pointer.moveBy(-100, 0);
    rig.settle();
    const auto narrower = rig.pictureOf("Pulse");
    CHECK_FALSE(isSamePicture(narrower, square));
    pointer.moveBy(-100, 0);
    rig.settle();
    CHECK_FALSE(isSamePicture(rig.pictureOf("Pulse"), narrower));
    CHECK_FALSE(isSamePicture(rig.pictureOf("Saw"), saw));
    CHECK(isSamePicture(rig.pictureOf("Hiss"), hiss));
    pointer.release();
    rig.undo();
    CHECK(isSamePicture(rig.pictureOf("Pulse"), square));
    CHECK(isSamePicture(rig.pictureOf("Saw"), saw));
}

TEST_CASE("Width stays when another wave is chosen, and Undo takes back only the wave")
{
    WidthRig rig;
    rig.type("30");
    for (const auto* wave : {"Sine", "Metal", "Hiss", "Organ"}) {
        CAPTURE(wave);
        const auto steps = test::undoStepsIn(rig.app.editor);
        const auto before = rig.valueOf("waveform");
        rig.chooseWave(wave);
        CHECK(rig.value() == 30);
        CHECK(test::undoStepsIn(rig.app.editor) == steps + 1);
        rig.undo();
        CHECK(rig.valueOf("waveform") == before);
        CHECK(rig.value() == 30);
        rig.app.workspace.redo();
        rig.settle();
    }
}

TEST_CASE("Width counts as a change of a sound, but not where its wave is noise")
{
    WidthRig rig;
    const auto load = [&](std::string_view name) {
        const auto isWanted = [&](const Preset& preset) { return preset.sound.name == name; };
        rig.instrument.load(std::ranges::find_if(builtInPresets(), isWanted)->sound);
        rig.settle();
        return toText(name);
    };
    const auto saw = load("Buzz Bass");
    REQUIRE(rig.valueOf("waveform") == static_cast<double>(Waveform::saw));
    CHECK(rig.shownSoundName() == saw);
    rig.type("30");
    CHECK(rig.shownSoundName() == saw + " (changed)");
    rig.type("50");
    CHECK(rig.shownSoundName() == saw);

    const auto isNoise = [](const Preset& preset) {
        const auto wave = preset.sound.controls.find("waveform");
        return wave != preset.sound.controls.end() && wave->second == ControlValue("hiss");
    };
    const auto hiss = load(std::ranges::find_if(builtInPresets(), isNoise)->sound.name);
    rig.setWidth(30);
    CHECK(rig.shownSoundName() == hiss);
}

TEST_CASE("a sound of any wave is saved with its Width and comes back with it, and nothing needs repair")
{
    const auto rules = soundRulesOf(controlTable());
    const std::array widths{5.0, 6.25, 12.5, 25.0, 37.4, 50.0};
    for (int wave = 0; wave < static_cast<int>(Waveform::drawn); ++wave) {
        const auto width = widths[static_cast<std::size_t>(wave) % widths.size()];
        CAPTURE(wave);
        CAPTURE(width);
        WidthRig rig;
        rig.instrument.set(controlInfo(Control::waveform), wave);
        rig.instrument.set(controlInfo(Control::width), width);
        const auto text = soundToText(rig.sound(), rules);
        REQUIRE(text.ok());
        const auto opened = soundFromText(text.value(), rules);
        REQUIRE(opened.ok());
        CHECK_FALSE(opened.value().report.keepOriginal());

        WidthRig later;
        later.instrument.load(opened.value().sound);
        later.settle();
        CHECK(later.value() == (hasWidth(static_cast<Waveform>(wave)) ? width : 50));
        CHECK(later.valueOf("waveform") == wave);
    }
}

TEST_CASE("a typed Width moves to the next stop in the direction of an arrow key")
{
    WidthRig rig;
    const auto checkKey = [&](const juce::String& text, double typed, int keyCode, double expected) {
        CAPTURE(text);
        CAPTURE(keyCode);
        rig.type(text);
        REQUIRE(rig.value() == doctest::Approx(typed));
        rig.pressKey(keyCode);
        CHECK(rig.value() == expected);
    };

    checkKey("12.3", 12.3, juce::KeyPress::rightKey, 12.5);
    checkKey("12.3", 12.3, juce::KeyPress::upKey, 12.5);
    checkKey("12.3", 12.3, juce::KeyPress::leftKey, 12);
    checkKey("12.3", 12.3, juce::KeyPress::downKey, 12);
    checkKey("6.1", 6.1, juce::KeyPress::rightKey, 6.25);
    checkKey("6.1", 6.1, juce::KeyPress::leftKey, 6);
    checkKey("37.9", 37.9, juce::KeyPress::rightKey, 38);
    checkKey("37.9", 37.9, juce::KeyPress::leftKey, 37);
    checkKey("5.3", 5.3, juce::KeyPress::downKey, 5);
    checkKey("49.7", 49.7, juce::KeyPress::upKey, 50);

    rig.type("5.3");
    rig.pressKey(juce::KeyPress::downKey);
    rig.pressKey(juce::KeyPress::downKey);
    CHECK(rig.value() == 5);
    rig.type("49.7");
    rig.pressKey(juce::KeyPress::upKey);
    rig.pressKey(juce::KeyPress::upKey);
    CHECK(rig.value() == 50);
}

TEST_CASE("one notch of the wheel takes a typed Width to the next stop in its direction")
{
    WidthRig rig;
    const auto checkNotch = [&](const juce::String& text, double typed, int notches, double expected) {
        CAPTURE(text);
        CAPTURE(notches);
        rig.type(text);
        REQUIRE(rig.value() == doctest::Approx(typed));
        rig.turnWheel(notches);
        CHECK(rig.value() == expected);
    };

    checkNotch("12.3", 12.3, 1, 12.5);
    checkNotch("12.3", 12.3, -1, 12);
    checkNotch("6.1", 6.1, 1, 6.25);
    checkNotch("6.1", 6.1, -1, 6);
    checkNotch("37.9", 37.9, 1, 38);
    checkNotch("37.9", 37.9, -1, 37);
    checkNotch("5.3", 5.3, -1, 5);
    checkNotch("49.7", 49.7, 1, 50);

    SUBCASE("a small turn down from 37.9 stays there, and more gives 37")
    {
        rig.type("37.9");
        Pointer pointer{rig.knob()};
        for (int part = 0; part < 3; ++part) {
            pointer.turnWheelBy(-0.25f * Pointer::oneNotch);
            rig.settle();
            CHECK(rig.value() == 37.9);
        }
        pointer.turnWheelBy(-0.4f * Pointer::oneNotch);
        rig.settle();
        CHECK(rig.value() == 37);
    }
    SUBCASE("a small turn up from 37.9 stays there, and more gives 38")
    {
        rig.type("37.9");
        Pointer pointer{rig.knob()};
        for (int part = 0; part < 3; ++part) {
            pointer.turnWheelBy(0.25f * Pointer::oneNotch);
            rig.settle();
            CHECK(rig.value() == 37.9);
        }
        pointer.turnWheelBy(0.4f * Pointer::oneNotch);
        rig.settle();
        CHECK(rig.value() == 38);
    }
}

TEST_CASE("a drag of a typed Width leaves it until the next stop, then reaches that stop")
{
    WidthRig rig;
    const auto drag = [&](double from, float right, float down, double expected) {
        CAPTURE(from);
        CAPTURE(right);
        CAPTURE(down);
        rig.setWidth(from);
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(right, down);
        CHECK(rig.value() == expected);
        pointer.release();
        rig.settle();
    };

    drag(12.3, 5, 0, 12.5);
    drag(12.3, -5, 0, 12);
    drag(12.3, 0, -5, 12.5);
    drag(12.3, 0, 5, 12);
    drag(6.1, 5, 0, 6.25);
    drag(6.1, -5, 0, 6);

    SUBCASE("down from 37.9 stays there for a little, then gives 37 and never 38")
    {
        rig.type("37.9");
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(-4, 0);
        CHECK(rig.value() == 37.9);
        pointer.moveBy(-1, 0);
        CHECK(rig.value() == 37);
        pointer.release();
        rig.settle();
        CHECK(rig.value() == 37);
    }
    SUBCASE("up from 37.9 stays there for a little, then gives 38")
    {
        rig.type("37.9");
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(4, 0);
        CHECK(rig.value() == 37.9);
        pointer.moveBy(1, 0);
        CHECK(rig.value() == 38);
        pointer.release();
        rig.settle();
        CHECK(rig.value() == 38);
    }
    SUBCASE("first a little down, then up, starts again from the typed value and gives 38")
    {
        rig.type("37.9");
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(-4, 0);
        CHECK(rig.value() == 37.9);
        pointer.moveBy(1, 0);
        CHECK(rig.value() == 37.9);
        pointer.moveBy(8, 0);
        CHECK(rig.value() == 38);
        pointer.release();
        rig.settle();
        CHECK(rig.value() == 38);
    }
    SUBCASE("a value that is a stop moves as it did before, also with a change of direction")
    {
        rig.type("37");
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(4, 0);
        CHECK(rig.value() == 38);
        pointer.moveBy(-4, 0);
        CHECK(rig.value() == 37);
        pointer.moveBy(-4, 0);
        CHECK(rig.value() == 36);
        pointer.moveBy(4, 0);
        CHECK(rig.value() == 37);
        pointer.release();
        rig.settle();
        CHECK(rig.value() == 37);
    }
}

TEST_CASE("a drag of a typed Width is one undo step, and a drag that changes nothing leaves none")
{
    WidthRig rig;
    rig.type("37.9");
    {
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(-4, 0);
        CHECK(rig.value() == 37.9);
        pointer.release();
        rig.settle();
    }
    rig.undo();
    CHECK(rig.value() == 50);

    rig.type("37.9");
    {
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(-5, 0);
        CHECK(rig.value() == 37);
        pointer.moveBy(-5, 0);
        CHECK(rig.value() == 36);
        pointer.release();
        rig.settle();
    }
    CHECK(rig.value() == 36);
    rig.undo();
    CHECK(rig.value() == 37.9);
    rig.undo();
    CHECK(rig.value() == 50);
}

TEST_CASE("one step from every typed Width goes the right way and reaches the next stop")
{
    WidthRig rig;
    const ControlInfo& width = controlInfo(Control::width);
    const auto nextAbove = [&](double value) {
        for (const double stop : width.stops)
            if (stop > value)
                return stop;
        return width.stops.back();
    };
    const auto nextBelow = [&](double value) {
        double found = width.stops.front();
        for (const double stop : width.stops)
            if (stop < value)
                found = stop;
        return found;
    };

    for (int tenth = 50; tenth <= 500; ++tenth) {
        const double typed = tenth / 10.0;
        CAPTURE(typed);
        rig.setWidth(typed);
        REQUIRE(rig.value() == doctest::Approx(typed));
        rig.pressKey(juce::KeyPress::upKey);
        CHECK(rig.value() >= typed);
        CHECK(rig.value() == nextAbove(typed));

        rig.setWidth(typed);
        REQUIRE(rig.value() == doctest::Approx(typed));
        rig.pressKey(juce::KeyPress::downKey);
        CHECK(rig.value() <= typed);
        CHECK(rig.value() == nextBelow(typed));
    }
}

TEST_CASE("a drag that comes back to its start returns a typed Width")
{
    WidthRig rig;
    const auto roundTrip = [&](const juce::String& text, double start, float out, float back, double reached) {
        CAPTURE(text);
        CAPTURE(out);
        CAPTURE(back);
        rig.type(text);
        REQUIRE(rig.value() == doctest::Approx(start));
        Pointer pointer{rig.knob()};
        pointer.press();
        pointer.moveBy(out, 0);
        CHECK(rig.value() == reached);
        pointer.moveBy(back, 0);
        CHECK(rig.value() == doctest::Approx(start));
        pointer.release();
        rig.settle();
        CHECK(rig.value() == doctest::Approx(start));
    };

    roundTrip("37.9", 37.9, 5, -5, 38);
    roundTrip("37.9", 37.9, -5, 5, 37);
    roundTrip("12.3", 12.3, 5, -5, 12.5);
    roundTrip("12.3", 12.3, -5, 5, 12);
    roundTrip("6.1", 6.1, 5, -5, 6.25);
    roundTrip("6.1", 6.1, -5, 5, 6);
    roundTrip("12.3", 12.3, 10, -10, 13);
    roundTrip("12.3", 12.3, -10, 10, 11);
    roundTrip("6.1", 6.1, 10, -10, 7);
    roundTrip("6.1", 6.1, -10, 10, 5);
}

TEST_CASE("a drag of Pulse Width down and back to 50 leaves no stored Width and no undo step")
{
    WidthRig rig;
    CHECK(rig.value() == 50);
    REQUIRE_FALSE(rig.sound().controls.contains("width"));
    REQUIRE_FALSE(rig.app.editor.canUndo());

    Pointer pointer{rig.knob()};
    pointer.press();
    pointer.moveBy(-5, 0);
    CHECK(rig.value() == 49);
    pointer.moveBy(5, 0);
    CHECK(rig.value() == 50);
    pointer.release();
    rig.settle();

    CHECK_FALSE(rig.sound().controls.contains("width"));
    CHECK(rig.value() == 50);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("one notch down and up in the same wheel turn returns the Width and leaves no setting")
{
    WidthRig rig;
    {
        Pointer wheel{rig.knob()};
        wheel.turnWheel(-1);
        rig.settle();
        CHECK(rig.value() == 49);
        wheel.turnWheel(1);
        rig.settle();
        CHECK(rig.value() == 50);
        rig.knob().letGo();
        rig.settle();
        CHECK_FALSE(rig.sound().controls.contains("width"));
        CHECK_FALSE(rig.app.editor.canUndo());
    }

    rig.type("12.3");
    {
        Pointer wheel{rig.knob()};
        wheel.turnWheel(1);
        rig.settle();
        CHECK(rig.value() == 12.5);
        wheel.turnWheel(-1);
        rig.settle();
        CHECK(rig.value() == 12.3);
        rig.knob().letGo();
        rig.settle();
        CHECK(rig.value() == 12.3);
    }
}
