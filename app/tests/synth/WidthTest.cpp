#include "SynthRig.h"
#include "files/SynthRules.h"
#include "songfile/format/SoundText.h"

#include <array>
#include <random>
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

    void turnWheel(float notches)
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

TEST_CASE("there are 15 waves, and Pulse stands where Square was, after Stair Saw")
{
    WidthRig rig;
    const auto& waves = controlInfo(Control::waveform).choices;
    CHECK(waves.size() == 15);
    CHECK(waves[4].name == "Stair Saw");
    CHECK(waves[5].name == "Pulse");
    CHECK(test::buttonNamed(*rig.page, "Wave Pulse").getToggleState());
}

TEST_CASE("Width stands beside Glide while the wave is Pulse, and not with another one")
{
    WidthRig rig;
    const auto glide = rig.tile("glide_time")->getBounds();
    const auto beside = rig.knob().getBounds();
    CHECK(beside.getY() == glide.getY());
    CHECK(beside.getHeight() == glide.getHeight());
    CHECK(beside.getX() > glide.getRight());
    CHECK(beside.getX() - glide.getRight() < 10);

    const auto tune = rig.tile("tune")->getBounds();
    rig.chooseWave("Saw");
    CHECK(rig.tile("width") == nullptr);
    CHECK(rig.tile("glide_time")->getRight() == beside.getRight()); // It takes the room.
    CHECK(rig.tile("tune")->getBounds() == tune);

    rig.chooseWave("Pulse");
    CHECK(rig.knob().getBounds() == beside);
    CHECK(rig.tile("glide_time")->getBounds() == glide);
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
    test::wait(400);
    CHECK(rig.value() == 29);

    CHECK(rig.knob().keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    test::wait(400);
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

TEST_CASE("the picture of Pulse follows Width during a drag, and the other pictures stay")
{
    WidthRig rig;
    const auto square = rig.pictureOf("Pulse");
    const auto saw = rig.pictureOf("Saw");
    Pointer pointer{rig.knob()};
    pointer.press();
    pointer.moveBy(-100, 0);
    rig.settle();
    const auto narrower = rig.pictureOf("Pulse");
    CHECK_FALSE(isSamePicture(narrower, square));
    pointer.moveBy(-100, 0);
    rig.settle();
    CHECK_FALSE(isSamePicture(rig.pictureOf("Pulse"), narrower));
    CHECK(isSamePicture(rig.pictureOf("Saw"), saw));
    pointer.release();
    rig.undo();
    CHECK(isSamePicture(rig.pictureOf("Pulse"), square));
}

TEST_CASE("Width comes back with Pulse, and does not count as a change of a sound with another wave")
{
    WidthRig rig;
    const auto isBuzz = [](const Preset& preset) { return preset.sound.name == "Buzz Bass"; };
    rig.instrument.load(std::ranges::find_if(builtInPresets(), isBuzz)->sound);
    rig.settle();
    REQUIRE(rig.tile("width") == nullptr);
    rig.chooseWave("Pulse");
    rig.type("30");
    CHECK(rig.shownSoundName() == "Buzz Bass (changed)");
    rig.chooseWave("Saw");
    CHECK(rig.shownSoundName() == "Buzz Bass");
    rig.chooseWave("Pulse");
    CHECK(rig.value() == 30);
}

TEST_CASE("a sound is saved with its Width and comes back with it, and nothing needs repair")
{
    const auto rules = soundRulesOf(controlTable());
    for (const auto width : {5.0, 6.25, 12.5, 25.0, 37.4, 50.0}) {
        CAPTURE(width);
        WidthRig rig;
        rig.instrument.set(controlInfo(Control::width), width);
        const auto text = soundToText(rig.sound(), rules);
        REQUIRE(text.ok());
        const auto opened = soundFromText(text.value(), rules);
        REQUIRE(opened.ok());
        CHECK_FALSE(opened.value().report.keepOriginal());

        WidthRig later;
        later.instrument.load(opened.value().sound);
        later.settle();
        CHECK(later.value() == width);
        CHECK(later.valueOf("waveform") == static_cast<double>(Waveform::pulse));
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
    const auto checkNotch = [&](const juce::String& text, double typed, float notches, double expected) {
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
            pointer.turnWheel(-0.25f);
            rig.settle();
            CHECK(rig.value() == 37.9);
        }
        pointer.turnWheel(-0.4f);
        rig.settle();
        CHECK(rig.value() == 37);
    }
    SUBCASE("a small turn up from 37.9 stays there, and more gives 38")
    {
        rig.type("37.9");
        Pointer pointer{rig.knob()};
        for (int part = 0; part < 3; ++part) {
            pointer.turnWheel(0.25f);
            rig.settle();
            CHECK(rig.value() == 37.9);
        }
        pointer.turnWheel(0.4f);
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

TEST_CASE("many random drags whose sum is 0 leave the sound and Undo as they were")
{
    std::mt19937 dice(240);
    const auto pick = [&](int lowest, int highest) {
        return std::uniform_int_distribution<int>{lowest, highest}(dice);
    };
    const std::array starts{10.4, 12.3, 21.7, 25.0, 37.9, 41.3};

    for (int trial = 0; trial < 30; ++trial) {
        CAPTURE(trial);
        WidthRig rig;
        const double start = starts[static_cast<std::size_t>(trial) % starts.size()];
        rig.setWidth(start);
        const auto beforeSound = rig.sound();
        const auto beforeSteps = test::undoStepsIn(rig.app.editor);
        REQUIRE(rig.value() == doctest::Approx(start));

        Pointer pointer{rig.knob()};
        pointer.press();
        int total = 0;
        const int first = (pick(0, 1) ? 1 : -1) * pick(4, 6);
        pointer.moveBy(static_cast<float>(first), 0);
        total += first;
        const int more = pick(2, 5);
        for (int move = 0; move < more; ++move) {
            const int pixels = (pick(0, 1) ? 1 : -1) * pick(1, 4);
            pointer.moveBy(static_cast<float>(pixels), 0);
            total += pixels;
        }
        if (total == 0) {
            pointer.moveBy(1, 0);
            total += 1;
        }
        pointer.moveBy(static_cast<float>(-total), 0);
        pointer.release();
        rig.settle();

        CHECK(rig.value() == doctest::Approx(start));
        CHECK(rig.sound() == beforeSound);
        CHECK(test::undoStepsIn(rig.app.editor) == beforeSteps);
    }
}
