#include "SynthRig.h"
#include "files/SynthRules.h"
#include "songfile/format/SoundText.h"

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
