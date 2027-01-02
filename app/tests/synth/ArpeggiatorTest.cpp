#include "SynthRig.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "files/SynthRules.h"
#include "shell/Picture.h"
#include "songfile/format/SongText.h"
#include "synth/ToText.h"
#include "synth/ValueText.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
const std::vector<Preset> plain{{"Test", {.name = "Test", .controls = {{"waveform", "saw"}}}}};
constexpr std::array pitches{"arpeggio_2", "arpeggio_3", "arpeggio_4", "arpeggio_5"}; // Pitch 1 to 4.
const juce::String howToHearArp = "Set Pitch 1 to hear Arp";

// Its new sounds had 4 per step, so that is what its files meant without a speed.
SoundRules rulesOfTest54()
{
    auto rules = soundRulesOf(controlTable());
    auto& speed = *std::ranges::find(rules.settings, std::string{"arpeggio_speed"}, &SettingRule::id);
    speed.startingValue = speed.whenMissing;
    return rules;
}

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
    // The colour of each notch in the bar of a box, from the left.
    std::vector<juce::Colour> notchesOf(std::string_view id)
    {
        auto& box = *tile(id);
        const auto picture = box.createComponentSnapshot(box.getLocalBounds());
        const auto colourAt = [&](int x) { return picture.getPixelAt(x, box.getHeight() - 8); };
        const auto besideThem = colourAt(2);
        std::vector<juce::Colour> notches;
        int left = 0;
        for (int x = 2; x < box.getWidth() - 1; ++x) {
            if (colourAt(x) == besideThem && colourAt(x + 1) != besideThem)
                left = x + 1;
            if (colourAt(x) != besideThem && colourAt(x + 1) == besideThem)
                notches.push_back(colourAt((left + x) / 2));
        }
        return notches;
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

TEST_CASE("Speed is one pitch in a step until somebody turns it, and a double click brings back that of the sound")
{
    const auto speedAfterDoubleClick = [](const std::vector<Preset>& sounds) {
        SynthRig rig{controlTable(), sounds};
        rig.openPage();
        rig.instrument.load(sounds.front().sound);
        rig.instrument.set(controlInfo(Control::arpeggioSpeed), controlInfo(Control::arpeggioSpeed).highest);
        rig.settle();
        Pointer{*rig.tile("arpeggio_speed")}.doubleTap();
        rig.settle();
        CHECK(rig.shownSoundName() == toText(sounds.front().sound.name));
        return toStore(controlInfo(Control::arpeggioSpeed), rig.valueOf("arpeggio_speed"));
    };
    ArpeggioRig rig;
    CHECK(toStore(controlInfo(Control::arpeggioSpeed), rig.valueOf("arpeggio_speed")) == ControlValue("1_per_step"));
    for (const auto& preset : builtInPresets()) {
        CAPTURE(preset.sound.name);
        const bool isArcade = preset.sound.name.starts_with("Arcade");
        CHECK(speedAfterDoubleClick({preset}) == ControlValue(isArcade ? "4_per_step" : "1_per_step"));
    }
}

TEST_CASE("the built-in sounds in a song of test 54 do not count as changed, but for one that is heard at 4 per step")
{
    auto song = makeNewSong();
    song.instruments.clear();
    for (const auto& preset : builtInPresets())
        song.instruments.push_back(preset.sound);
    int heard = 0;
    SUBCASE("without an arp note") {}
    SUBCASE("with an arp note")
    {
        heard = 5;
        song.patterns.front().at({0, 0}) = Note{.instrument = InstrumentNumber{heard}, .arp = ArpPitches{}};
    }
    const auto text = songToText(song, rulesOfTest54());
    REQUIRE(text.ok());
    const auto opened = songFromText(text.value(), soundRulesOf(controlTable()));
    REQUIRE(opened.ok());

    SynthRig rig{controlTable(), builtInPresets()};
    REQUIRE(rig.app.workspace.openSong(opened.value().song).ok());
    rig.openPage();
    for (int number = 1; number <= static_cast<int>(song.instruments.size()); ++number) {
        rig.app.workspace.setInstrument(InstrumentNumber{number});
        rig.settle();
        const auto name = toText(song.instruments[static_cast<size_t>(number - 1)].name);
        CHECK(rig.shownSoundName() == name + (number == heard ? " (changed)" : ""));
    }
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
    rig.drag("arpeggio_2", -500);
    CHECK(rig.sound().controls.at("arpeggio_2") == ControlValue(24.0));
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

    rig.app.workspace.tapSlot({0, 0});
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

    rig.drag("arpeggio_2", -500);
    rig.drag("arpeggio_speed", -500);
    const ControlChanges both{{"instrument.1.arpeggio_2", 24.0},
                              {"instrument.1.arpeggio_speed", std::string{"all_at_once"}}};
    CHECK(rig.app.workspace.shownAutomation().at(place).changes == both);
    CHECK(test::undoStepsIn(rig.app.editor) == steps + 2);
    CHECK(rig.sound() == sound);
}

TEST_CASE("the pitches can go into a note when an earlier one switched Arp on, but not when it says Off itself")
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
    rig.app.workspace.setArmed(false); // It is still selected, so what it changes belongs to it.
    rig.settle();
    CHECK(rig.tile("arpeggio_3")->isEnabled());
    CHECK_FALSE(rig.tile("arpeggio_4")->isEnabled());
    rig.app.workspace.setArmed(true);
    rig.settle();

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
        if (!isOfArpeggiator(info.control) || info.hidden)
            continue;
        const auto room = static_cast<float>(rig.tile(info.id)->getWidth() - 2 * besideText);
        for (auto value = info.lowest; value <= info.highest; ++value) {
            const auto text = valueText(info, value);
            CAPTURE(text);
            CHECK(narrowestLetters * juce::GlyphArrangement::getStringWidth(look::font::body(), text) <= room);
        }
    }
}

TEST_CASE("Speed is as wide as two pitches, with one notch for each speed, and only that of the chosen one is green")
{
    ArpeggioRig rig;
    const auto& speed = controlInfo(Control::arpeggioSpeed);
    const auto& box = *rig.tile("arpeggio_speed");
    CHECK(box.getX() == rig.tile("arpeggio_4")->getX());
    CHECK(box.getRight() == rig.tile("arpeggio_5")->getRight());
    for (size_t chosen = 0; chosen < speed.choices.size(); ++chosen) {
        CAPTURE(chosen);
        rig.instrument.set(speed, static_cast<double>(chosen));
        rig.settle();
        const auto notches = rig.notchesOf("arpeggio_speed");
        REQUIRE(notches.size() == speed.choices.size());
        for (size_t notch = 0; notch < notches.size(); ++notch) {
            CAPTURE(notch);
            CHECK(notches[notch] == (notch == chosen ? look::colour::active : look::colour::page));
        }
    }
}

TEST_CASE("the far left of a pitch is Off, and one step up from there are two octaves down")
{
    ArpeggioRig rig;
    rig.tapArp();
    rig.instrument.set(controlInfo(Control::arpeggio2), 0);
    rig.settle();
    rig.drag("arpeggio_2", 500);
    CHECK(rig.sound().controls.at("arpeggio_2") == ControlValue("off"));
    CHECK(rig.tile("arpeggio_2")->keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(rig.sound().controls.at("arpeggio_2") == ControlValue(-24.0));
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
    rig.instrument.set(controlInfo(Control::arpeggio2), -24);
    rig.settle();
    const auto filled = rig.barAt("arpeggio_2", 0.3f);
    rig.instrument.set(controlInfo(Control::arpeggio2), controlInfo(Control::arpeggio2).lowest);
    rig.settle();
    CHECK(rig.barAt("arpeggio_2", 0.3f) != filled);
    CHECK(rig.barAt("arpeggio_2", 0.3f) == rig.barAt("arpeggio_2", 0.8f));
}

namespace {
/// Arp is on, and the pitches of the sound are Off.
struct SilentArpRig : ArpeggioRig {
    SilentArpRig() { tapArp(); }

    // A screen reader reads it out. It is drawn in the place of the heading.
    juce::String hint() { return test::find<juce::Component>(*page, "Controls").getDescription(); }
    juce::Rectangle<int> headingBounds()
    {
        const auto below = tile("arpeggio_2")->getBounds().getUnion(tile("arpeggio_3")->getBounds());
        return below.withTop(0).withBottom(below.getY());
    }
    std::vector<juce::uint32> pixelsOfHeading()
    {
        const auto picture = test::find<juce::Component>(*page, "Controls").createComponentSnapshot(headingBounds());
        std::vector<juce::uint32> pixels;
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x)
                pixels.push_back(picture.getPixelAt(x, y).getARGB());
        return pixels;
    }
    std::vector<juce::Rectangle<int>> placesOfBoxes()
    {
        std::vector<juce::Rectangle<int>> places;
        for (const auto& info : controlTable())
            if (const auto* box = info.hidden ? nullptr : tile(info.id))
                places.push_back(box->getBounds());
        return places;
    }
    void putNote(const ControlChanges& changes)
    {
        const auto place = app.workspace.shownPlace();
        REQUIRE(app.workspace.change(setAutomationNote(place, {0, 4}, {.changes = changes})));
        settle();
    }
};
} // namespace

TEST_CASE("while Arp is on without a pitch, its heading says how to hear it, and the first pitch takes that away")
{
    SilentArpRig rig;
    const auto withHint = rig.pixelsOfHeading();
    CHECK(rig.hint() == howToHearArp);
    const auto places = rig.placesOfBoxes();
    rig.tapArp();
    const auto withHeading = rig.pixelsOfHeading();
    CHECK(rig.hint().isEmpty());
    CHECK(withHeading != withHint);
    CHECK(rig.placesOfBoxes() == places);

    rig.tapArp();
    CHECK(rig.pixelsOfHeading() == withHint);
    for (const auto* id : pitches) {
        CAPTURE(id);
        rig.instrument.set(*std::ranges::find(controlTable(), std::string_view{id}, &ControlInfo::id), 7);
        rig.settle();
        CHECK(rig.hint().isEmpty());
        CHECK(rig.pixelsOfHeading() == withHeading);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.hint() == howToHearArp);
    }
}

TEST_CASE("the line about Arp is whole over its block, with the letters of this system")
{
    SilentArpRig rig;
    const auto width = juce::GlyphArrangement::getStringWidth(look::font::label(), howToHearArp);
    CHECK(width <= static_cast<float>(rig.headingBounds().getWidth()));
}

TEST_CASE("an automation note anywhere in the song that sets a pitch of this instrument counts for the line about Arp")
{
    SilentArpRig rig;
    rig.putNote({{"instrument.1.arpeggio_3", 7.0}});
    CHECK(rig.hint().isEmpty());
    rig.putNote({{"instrument.1.arpeggio_3", std::string{"off"}}});
    CHECK(rig.hint() == howToHearArp);
    rig.putNote({{"instrument.2.arpeggio_3", 7.0}});
    CHECK(rig.hint() == howToHearArp);
    rig.putNote({{"instrument.1.arpeggio_speed", std::string{"all_at_once"}}});
    CHECK(rig.hint() == howToHearArp);
}

TEST_CASE("with Track Lock, a pitch in an automation note counts for the instrument of its track")
{
    SilentArpRig rig;
    REQUIRE(rig.app.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    rig.app.workspace.tapSlot({0, 0});
    rig.settle();
    REQUIRE(rig.instrument.number().value() == 1);
    if (!rig.arp().getToggleState())
        rig.tapArp();
    REQUIRE(rig.hint() == howToHearArp);
    rig.putNote({{"instrument.2.arpeggio_2", 12.0}});
    CHECK(rig.hint() == howToHearArp);
    rig.putNote({{"instrument.1.arpeggio_2", 12.0}});
    CHECK(rig.hint().isEmpty());
}

TEST_CASE("Arp in an armed note brings the line too, and the pitch that takes it away goes into the note")
{
    constexpr SlotPosition place{0, 4};
    SilentArpRig rig;
    rig.tapArp(); // Off in the sound.
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote(place);
    rig.app.workspace.setArmed(true);
    rig.settle();
    CHECK(rig.hint().isEmpty());
    rig.tapArp();
    CHECK(rig.hint() == howToHearArp);
    rig.drag("arpeggio_2", -500);
    CHECK(rig.app.workspace.shownAutomation().at(place).changes.at("instrument.1.arpeggio_2") == ControlValue(24.0));
    CHECK(rig.hint().isEmpty());
}

TEST_CASE("an arp note keeps its name over its pitches, also when it has only its root")
{
    SilentArpRig rig;
    constexpr SlotPosition arpSlot{1, 4}, emptySlot{1, 8};
    REQUIRE(rig.app.editor.apply(setSlot(0, arpSlot, Note{.pitch = Pitch{67}, .arp = ArpPitches{}})).ok());
    for (const auto slot : {emptySlot, arpSlot, emptySlot}) {
        CAPTURE(slot.step);
        rig.app.workspace.tapSlot(slot);
        rig.settle();
        CHECK(rig.instrument.arpNoteName() == (slot == arpSlot ? "G-2" : ""));
        CHECK(rig.hint() == (slot == arpSlot ? juce::String{} : howToHearArp));
    }
}

// Draws the page with Arp on and no pitch set when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_synth_tests -tc="pictures of Arp*"
TEST_CASE("pictures of Arp without a pitch")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;

    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        AppModel model{std::make_unique<juce::PropertySet>()};
        PageView view{model};
        view.setSize(size.x, size.y);
        test::press(view, "Instrument Edit");
        test::press(test::find<SoundList>(view, "Sounds"), "Edit");
        test::buttonNamed(view, "Arp").triggerClick();
        test::deliverMessages();
        const auto name = "arp-without-a-pitch-" + juce::String(size.x) + ".png";
        CHECK(savePicture(view, juce::File{folder}.getChildFile(name)).wasOk());
    }
}
