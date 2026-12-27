// A sound that has a drawn wave, on the synth page.

#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"
#include "synth/WaveShape.h"

#include <algorithm>

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
const DrawnWave hills{"Two hills", {0, 9'000, 2'000, 7'000, 0, -4'000, 0}};
const DrawnWave steps{"", {-5'000, -5'000, 5'000, 5'000}};
const juce::Rectangle<float> area{10, 20, 200, 60};

struct DrawnRig : SynthRig {
    DrawnRig() : SynthRig{controlTable(), builtInPresets()} { openPage(); }

    void put(const char* id, const ControlValue& value)
    {
        REQUIRE(app.workspace.change(setInstrumentControl(instrument.number(), id, value)));
        settle();
    }
    juce::Button* waveCalled(const juce::String& name)
    {
        for (auto* child : choices("waveform")->getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child); child->isVisible() && button->getButtonText() == name)
                return button;
        return nullptr;
    }
    juce::Image pictureOf(juce::Component& component)
    {
        test::letTimeGoBy(700); // Until the light of the display is out.
        return component.createComponentSnapshot(component.getLocalBounds());
    }
    juce::Component& display() { return test::find<SynthDisplay>(*page, "Display"); }
};

bool isSame(const juce::Image& one, const juce::Image& other)
{
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return one.getBounds() == other.getBounds();
}
} // namespace

TEST_CASE("the list has a drawn wave only when the open oscillator has one, under its name, and nothing else moves")
{
    DrawnRig rig;
    CHECK(rig.waveCalled("Drawn") == nullptr);
    const auto beside = rig.tile("tune")->getBounds();
    const auto first = rig.waveCalled("Sine")->getBounds();
    rig.put("drawn_wave", steps);
    REQUIRE(rig.waveCalled("Drawn") != nullptr); // It has no name.
    rig.put("drawn_wave", hills);
    auto* button = rig.waveCalled("Two hills");
    REQUIRE(button != nullptr);
    CHECK(rig.waveCalled("Drawn") == nullptr);
    CHECK(button->getTitle() == "Wave Two hills");
    CHECK_FALSE(button->getToggleState());
    CHECK(rig.choices("waveform")->getLocalBounds().contains(button->getBounds()));
    CHECK(rig.tile("tune")->getBounds() == beside);
    CHECK(rig.waveCalled("Sine")->getBounds() == first);

    rig.instrument.switchOscillator(1, true);
    rig.instrument.openOscillator(1);
    rig.settle();
    CHECK(rig.waveCalled("Two hills") != nullptr); // It starts as a copy of the first.
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.waveCalled("Two hills") == nullptr);
    CHECK(rig.waveCalled("Drawn") == nullptr);
}

TEST_CASE("a drawn wave can be chosen like the others, and stays when another one is chosen")
{
    DrawnRig rig;
    rig.put("drawn_wave", hills);
    rig.waveCalled("Two hills")->onClick();
    rig.settle();
    CHECK(rig.sound().controls.at("waveform") == ControlValue("drawn"));
    CHECK(rig.waveCalled("Two hills")->getToggleState());
    CHECK(rig.display().getDescription().startsWith("One cycle of Two hills, Width 50%"));
    CHECK(rig.tile("width")->isEnabled());

    rig.waveCalled("Saw")->onClick();
    rig.settle();
    CHECK(rig.sound().controls.at("drawn_wave") == ControlValue(hills));
    CHECK(rig.waveCalled("Two hills") != nullptr);
}

TEST_CASE("while an automation note is armed, the choice of a wave goes into the note, and the sound keeps its drawing")
{
    for (const bool wasDrawn : {true, false}) {
        CAPTURE(wasDrawn);
        DrawnRig rig;
        rig.put("drawn_wave", hills);
        rig.put("waveform", wasDrawn ? "drawn" : "saw");
        const auto before = rig.sound();
        rig.armNote();
        const juce::String chosen = wasDrawn ? "Saw" : "Two hills";
        rig.waveCalled(chosen)->onClick();
        rig.settle();
        CHECK(rig.inArmedNote() == ControlChanges{{"instrument.1.waveform", wasDrawn ? "saw" : "drawn"}});
        CHECK(rig.waveCalled(chosen)->getToggleState());
        CHECK(rig.sound() == before);
    }
}

TEST_CASE("the wheel and the keys go as far as the last wave that there is, and back at once")
{
    for (const bool hasDrawn : {false, true}) {
        CAPTURE(hasDrawn);
        DrawnRig rig;
        if (hasDrawn)
            rig.put("drawn_wave", hills);
        rig.instrument.set(controlInfo(Control::waveform), static_cast<double>(Waveform::hiss));
        rig.settle();
        auto& waves = *rig.choices("waveform");
        for (int press = 0; press < 4; ++press)
            CHECK(waves.keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
        CHECK(rig.sound().controls.at("waveform") == ControlValue(hasDrawn ? "drawn" : "clap"));
        CHECK(waves.keyPressed(juce::KeyPress{juce::KeyPress::leftKey}));
        CHECK(rig.sound().controls.at("waveform") == ControlValue(hasDrawn ? "clap" : "hiss"));
    }
}

TEST_CASE("the display and the list show the drawn wave as it is now")
{
    DrawnRig rig;
    rig.put("drawn_wave", hills);
    rig.put("waveform", "drawn");
    const auto display = rig.pictureOf(rig.display());
    const auto button = rig.pictureOf(*rig.waveCalled("Two hills"));
    rig.put("drawn_wave", DrawnWave{"Two hills", steps.points});
    CHECK_FALSE(isSame(rig.pictureOf(rig.display()), display));
    CHECK_FALSE(isSame(rig.pictureOf(*rig.waveCalled("Two hills")), button));
    rig.app.workspace.undo();
    rig.settle();
    CHECK(isSame(rig.pictureOf(rig.display()), display));
    CHECK(isSame(rig.pictureOf(*rig.waveCalled("Two hills")), button));
}

TEST_CASE("the picture of a drawn wave goes through its points, fills the height and rests where the sound does")
{
    const auto shape = waveShape({Waveform::drawn, 50, {0, 10'000, 0}}, area);
    CHECK(shape.line.getBounds().getHeight() == doctest::Approx(area.getHeight()));
    CHECK(shape.silence == doctest::Approx(area.getCentreY()));
    CHECK(shape.line.getPointAlongPath(0) == area.getBottomLeft());
    CHECK(shape.line.getPointAlongPath(shape.line.getLength() / 2).getDistanceFrom({area.getCentreX(), area.getY()}) < 0.1f);

    const auto low = waveShape({Waveform::drawn, 50, {9'000, 9'100, 9'000}}, area);
    CHECK(low.line == shape.line); // However low it is, and wherever it stands.

    const auto narrow = waveShape({Waveform::drawn, 20, {0, 10'000, 0}}, area);
    CHECK(narrow.line.getPointAlongPath(area.getHeight() + 10).x < area.getX() + 0.3f * area.getWidth());

    const WaveLook flat{Waveform::drawn, 50, {4'000, 4'000}};
    CHECK(waveShape(flat, area).line.getBounds().getY() == doctest::Approx(area.getCentreY()));
    for (const auto corner : waveCorners(flat, 64))
        CHECK(corner.y == 0);
}

TEST_CASE("a drawn wave that this version cannot use looks like the usual wave, which is heard, and stays in the song")
{
    DrawnRig rig;
    const auto usual = rig.pictureOf(rig.display());
    const auto description = rig.display().getDescription();
    const ControlValue damaged = UnknownValue{R"({"name":"A","points":[0]})"};
    rig.put("drawn_wave", damaged);
    rig.put("waveform", std::string{drawnWaveform});

    CHECK_FALSE(rig.instrument.isReadable(controlInfo(Control::waveform)));
    CHECK(rig.waveCalled("Drawn") == nullptr);
    for (auto* child : rig.choices("waveform")->getChildren())
        CHECK_FALSE(dynamic_cast<juce::Button&>(*child).getToggleState());
    CHECK(rig.display().getDescription() == description);
    CHECK(isSame(rig.pictureOf(rig.display()), usual));
    CHECK(rig.sound().controls.at("drawn_wave") == damaged);

    test::press(*rig.page, "Wave Saw");
    rig.settle();
    CHECK(rig.waveCalled("Saw")->getToggleState());
    CHECK(rig.sound().controls.at("drawn_wave") == damaged);
}

TEST_CASE("a sound with another drawing differs from its preset")
{
    const Instrument preset{.name = "Hills", .controls = {{"waveform", "drawn"}, {"drawn_wave", hills}}};
    const std::vector<Preset> builtIn{{.purpose = "Test", .sound = preset}};
    SynthRig rig{controlTable(), builtIn};
    rig.instrument.load(preset);
    rig.settle();
    CHECK_FALSE(rig.instrument.differsFromPreset());
    REQUIRE(rig.app.workspace.change(setInstrumentControl(rig.instrument.number(), "drawn_wave", steps)));
    CHECK(rig.instrument.differsFromPreset());
    rig.instrument.load(preset);
    CHECK_FALSE(rig.instrument.differsFromPreset());
    CHECK(rig.sound().controls.at("drawn_wave") == ControlValue(hills));
}
