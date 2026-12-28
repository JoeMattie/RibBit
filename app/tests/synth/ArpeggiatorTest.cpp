#include "SynthRig.h"
#include "synth/ValueText.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
const std::vector<Preset> plain{{"Test", {.name = "Test", .controls = {{"waveform", "saw"}}}}};
constexpr std::array pitches{"arpeggio_1", "arpeggio_2", "arpeggio_3", "arpeggio_4", "arpeggio_5"};

struct ArpeggioRig : SynthRig {
    ArpeggioRig() : SynthRig{controlTable(), plain} { openPage(); }

    juce::Button& arp() { return inTitle("Arp"); }
    void tapArp()
    {
        arp().triggerClick();
        settle();
    }
    void drag(std::string_view id, float down)
    {
        Pointer pointer{*tile(id)};
        pointer.press();
        pointer.moveBy(0, down);
        pointer.release();
        settle();
    }
    juce::Colour barAt(std::string_view id, float along)
    {
        auto& box = *tile(id);
        const auto picture = box.createComponentSnapshot(box.getLocalBounds());
        return picture.getPixelAt(juce::roundToInt(along * static_cast<float>(box.getWidth())), box.getHeight() - 8);
    }
};
} // namespace

TEST_CASE("Arp stands beside Drum, and one tap switches the arpeggiator on, in one undo step")
{
    ArpeggioRig rig;
    CHECK(rig.arp().getX() > rig.inTitle("Drum").getRight());
    CHECK(rig.arp().getHeight() == look::size::touchTarget);
    CHECK_FALSE(rig.arp().getToggleState());
    const auto steps = test::undoStepsIn(rig.app.editor);

    rig.tapArp();
    CHECK(rig.arp().getToggleState());
    CHECK(rig.sound().controls.at("arpeggio") == ControlValue("on"));
    CHECK(rig.shownSoundName() == "Test (changed)");
    CHECK(test::undoStepsIn(rig.app.editor) == steps + 1);

    rig.app.workspace.undo();
    rig.settle();
    CHECK_FALSE(rig.arp().getToggleState());
    CHECK(rig.sound().controls == plain[0].sound.controls);
}

TEST_CASE("the pitches of the arpeggiator are grey while Arp is off, and keep their values")
{
    ArpeggioRig rig;
    for (const auto* id : pitches) {
        CAPTURE(id);
        CHECK_FALSE(rig.tile(id)->isEnabled());
        rig.drag(id, -40);
    }
    CHECK(rig.sound().controls == plain[0].sound.controls);

    rig.tapArp();
    for (const auto* id : pitches)
        CHECK(rig.tile(id)->isEnabled());
    rig.drag("arpeggio_2", -200);
    const auto turned = rig.valueOf("arpeggio_2");
    CHECK(turned > controlInfo(Control::arpeggio2).defaultValue);
    rig.tapArp();
    CHECK_FALSE(rig.tile("arpeggio_2")->isEnabled());
    CHECK(rig.valueOf("arpeggio_2") == turned);
}

TEST_CASE("Speed can be turned while Arp is off, because a note can bring its own chord")
{
    ArpeggioRig rig;
    CHECK(rig.tile("arpeggio_speed")->isEnabled());
    rig.drag("arpeggio_speed", -500);
    CHECK(rig.sound().controls.at("arpeggio_speed") == ControlValue("all_at_once"));
    CHECK_FALSE(rig.arp().getToggleState());
}

TEST_CASE("the arpeggiator belongs to the whole sound, whichever oscillator is open")
{
    ArpeggioRig rig;
    rig.instrument.switchOscillator(1, true);
    rig.instrument.openOscillator(1);
    rig.settle();
    const auto other = rig.sound().otherOscillators[0];
    rig.tapArp();
    CHECK(rig.arp().getToggleState());
    rig.drag("arpeggio_1", 500);
    CHECK(rig.sound().controls.at("arpeggio_1") == ControlValue("off"));
    CHECK(rig.sound().otherOscillators[0] == other);
}

TEST_CASE("while an automation note is armed, Arp goes into the note, and the sound stays as it is")
{
    constexpr SlotPosition place{0, 4};
    ArpeggioRig rig;
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote(place);
    rig.app.workspace.setArmed(true);
    rig.settle();
    const auto sound = rig.sound();

    rig.tapArp();
    CHECK(rig.app.workspace.shownAutomation().at(place).changes ==
          ControlChanges{{"instrument.1.arpeggio", std::string{"on"}}});
    CHECK(rig.sound() == sound);
    CHECK(rig.arp().getToggleState());
    CHECK(rig.tile("arpeggio_3")->isEnabled());

    rig.app.workspace.setArmed(false);
    rig.settle();
    CHECK_FALSE(rig.arp().getToggleState());
}

TEST_CASE("a pitch and Speed that somebody turns while a note is armed go into the note")
{
    constexpr SlotPosition place{0, 4};
    ArpeggioRig rig;
    rig.tapArp();
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote(place);
    rig.app.workspace.setArmed(true);
    rig.settle();
    const auto sound = rig.sound();
    const auto steps = test::undoStepsIn(rig.app.editor);

    rig.drag("arpeggio_1", 500);
    rig.drag("arpeggio_speed", -500);
    const ControlChanges both{{"instrument.1.arpeggio_1", std::string{"off"}},
                              {"instrument.1.arpeggio_speed", std::string{"all_at_once"}}};
    CHECK(rig.app.workspace.shownAutomation().at(place).changes == both);
    CHECK(test::undoStepsIn(rig.app.editor) == steps + 2);
    CHECK(rig.sound() == sound);
}

TEST_CASE("the pitches can go into an armed note when an earlier one switched Arp on, but not when it says Off itself")
{
    ArpeggioRig rig;
    rig.app.workspace.showSide(PatternSide::automation);
    const auto arm = [&](SlotPosition place) {
        rig.app.workspace.setArmed(false);
        rig.app.workspace.putAutomationNote(place);
        rig.app.workspace.setArmed(true);
        rig.settle();
        REQUIRE(rig.app.workspace.isArmed());
    };
    arm({0, 4});
    rig.tapArp();

    constexpr SlotPosition later{0, 8};
    arm(later);
    CHECK_FALSE(rig.arp().getToggleState());
    for (const auto* id : pitches) {
        CAPTURE(id);
        CHECK(rig.tile(id)->isEnabled());
    }
    rig.drag("arpeggio_3", 500);
    const ControlChanges onlyPitch{{"instrument.1.arpeggio_3", std::string{"off"}}};
    CHECK(rig.app.workspace.shownAutomation().at(later).changes == onlyPitch);

    rig.tapArp();
    CHECK(rig.tile("arpeggio_3")->isEnabled());
    rig.tapArp();
    CHECK(rig.app.workspace.shownAutomation().at(later).changes.at("instrument.1.arpeggio") == ControlValue("off"));
    CHECK_FALSE(rig.tile("arpeggio_3")->isEnabled());

    rig.app.workspace.setArmed(false);
    rig.settle();
    CHECK_FALSE(rig.tile("arpeggio_3")->isEnabled());
}

TEST_CASE("Arp has a ring while the armed note changes it")
{
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    ArpeggioRig rig;
    const auto pictureOfArp = [&] {
        auto& row = rig.page->titleRow();
        const auto picture = row.createComponentSnapshot(rig.arp().getBounds());
        std::vector<juce::uint32> pixels;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                pixels.push_back(picture.getPixelAt(x, y).getARGB());
        return pixels;
    };
    rig.tapArp();
    const auto withoutNote = pictureOfArp();
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote({0, 4});
    rig.app.workspace.setArmed(true);
    rig.settle();
    CHECK(pictureOfArp() == withoutNote);
    rig.instrument.setArpeggiator(true);
    rig.settle();
    CHECK(pictureOfArp() != withoutNote);
}

TEST_CASE("every value of the arpeggiator is whole in its box, with the letters of this system")
{
    constexpr float narrowestLetters = 0.7f; // JUCE makes them no narrower. After that, it cuts the text.
    constexpr int besideText = 4;
    ArpeggioRig rig;
    for (const auto& info : controlTable()) {
        if (!isOfArpeggiator(info.control) || info.control == Control::arpeggio)
            continue;
        const auto room = static_cast<float>(rig.tile(info.id)->getWidth() - 2 * besideText);
        for (auto value = info.lowest; value <= info.highest; ++value) {
            const auto text = valueText(info, value);
            CAPTURE(text);
            CHECK(narrowestLetters * juce::GlyphArrangement::getStringWidth(look::font::body(), text) <= room);
        }
    }
}

TEST_CASE("the far left of a pitch is Off, and one step up from there are two octaves down")
{
    ArpeggioRig rig;
    rig.tapArp();
    rig.drag("arpeggio_1", 500);
    CHECK(rig.sound().controls.at("arpeggio_1") == ControlValue("off"));
    CHECK(rig.tile("arpeggio_1")->keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(rig.sound().controls.at("arpeggio_1") == ControlValue(-24.0));
}

TEST_CASE("a screen reader steps a pitch down to Off and up again")
{
    ArpeggioRig rig;
    rig.tapArp();
    const auto handler = rig.tile("arpeggio_4")->createAccessibilityHandler();
    auto& value = *handler->getValueInterface();
    value.setValueAsString("-24 st");
    rig.settle();
    CHECK(value.getCurrentValueAsString() == "-24 st");
    value.setValue(value.getCurrentValue() - value.getRange().getInterval());
    rig.settle();
    CHECK(value.getCurrentValueAsString() == "Off");
    value.setValue(value.getCurrentValue() + value.getRange().getInterval());
    rig.settle();
    CHECK(value.getCurrentValueAsString() == "-24 st");
}

TEST_CASE("a pitch that is Off has no bar, and the lowest one has")
{
    ArpeggioRig rig;
    rig.tapArp();
    rig.instrument.set(controlInfo(Control::arpeggio1), -24);
    rig.settle();
    const auto filled = rig.barAt("arpeggio_1", 0.3f);
    rig.instrument.set(controlInfo(Control::arpeggio1), controlInfo(Control::arpeggio1).lowest);
    rig.settle();
    CHECK(rig.barAt("arpeggio_1", 0.3f) != filled);
    CHECK(rig.barAt("arpeggio_1", 0.3f) == rig.barAt("arpeggio_1", 0.8f));
}
