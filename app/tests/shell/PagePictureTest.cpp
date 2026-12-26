#include "../Messages.h"
#include "../controls/Rig.h"
#include "../grid/HiddenWindow.h"
#include "keyboard/Piano.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(juce::Component& component, const juce::String& name)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds());
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

juce::Button& buttonThatSays(juce::Component& parent, const juce::String& text)
{
    juce::Button* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
                found = button;
            search(*child);
        }
    };
    search(parent);
    REQUIRE_MESSAGE(found, "No button says ", text);
    return *found;
}

void pressText(juce::Component& parent, const juce::String& text) { buttonThatSays(parent, text).onClick(); }

// The whole page with a few notes, one of them selected.
struct PageWithNotes : Rig {
    PageWithNotes()
    {
        juce::LookAndFeel::setDefaultLookAndFeel(&look);
        page = std::make_unique<PageView>(model);
        for (int step = 0; step < stepCount; step += 4)
            put(0, step, noteWith(36));
        for (int step = 2; step < stepCount; step += 4)
            put(1, step, noteWith(66, 80));
        int step = 0;
        for (const int pitch : {60, 64, 67, 72, 71, 67, 64, 62})
            put(3, 4 * step++, noteWith(pitch));
        app.workspace.tapSlot({3, 8});
        deliverMessages();
    }
    ~PageWithNotes() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }

    void keepInEverySize(const juce::String& name)
    {
        for (const auto& [width, height] : {std::pair{960, 600}, {1000, 700}, {1280, 800}, {2560, 1600}}) {
            page->setSize(width, height);
            keepToLookAt(*page, name + "-" + juce::String(width) + "x" + juce::String(height));
        }
        page->setSize(layout::pageWidth, layout::pageHeight);
    }

    look::AppLookAndFeel look;
    std::unique_ptr<PageView> page;
};
} // namespace

TEST_CASE("pictures of the page to check by eye")
{
    PageWithNotes rig;
    rig.keepInEverySize("page");
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.keepInEverySize("two-rows");
    for (const auto& [name, chosen] : {std::pair{"d-minor", RootAndScale{.root = 2, .scale = Scale::minor}},
                                       std::pair{"g-7", RootAndScale{.root = 7, .scale = Scale::seventh}},
                                       std::pair{"off", RootAndScale{.scale = Scale::off}}}) {
        rig.app.toggles.setRootAndScale(chosen);
        rig.keepInEverySize("two-rows-" + juce::String(name));
    }
    for (const juce::String button : {"Octave down", "Octave up"}) {
        while (find(*rig.page, button).isEnabled())
            click(*rig.page, button);
        rig.keepInEverySize("two-rows-off-" + juce::String(button == "Octave up" ? "highest" : "lowest"));
    }
    for (int octave = 0; octave < 4; ++octave)
        click(*rig.page, "Octave down");
    rig.app.toggles.setRootAndScale({});
    rig.app.toggles.setComputerKeysPlayNotes(true);
    rig.keepInEverySize("two-rows-letters");
    rig.app.toggles.setComputerKeysPlayNotes(false);
    click(*rig.page, "Options");
    rig.keepInEverySize("two-rows-options-open");
    click(*rig.page, "Options");
    rig.app.toggles.set(Toggle::twoRowKeyboard, false);
    click(*rig.page, "Options");
    rig.keepInEverySize("options-open");
    click(*rig.page, "Options");

    rig.app.workspace.togglePlay();
    deliverMessages();
    rig.keepInEverySize("playing");
    pressText(*rig.page, "Edit");
    rig.keepInEverySize("playing-synth-open");
    const auto keepWith = [&](const char* control, const ControlValue& value, const juce::String& name) {
        REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, control, value)));
        deliverMessages();
        rig.keepInEverySize(name);
    };
    keepWith("width", 10.0, "playing-synth-open-narrow-pulse");
    keepWith("waveform", "saw", "playing-synth-open-saw");
    click(*rig.page, "Options");
    pressText(*rig.page, "Sound settings");
    rig.keepInEverySize("playing-sound-settings-open");
    click(*rig.page, "Options");
    pressText(*rig.page, "About");
    rig.keepInEverySize("playing-about-open");
    buttonThatSays(*rig.page, "Notice").setToggleState(true, juce::sendNotificationSync);
    rig.keepInEverySize("playing-about-notice");
    pressText(*rig.page, "Mixer");
    rig.keepInEverySize("playing-mixer-open");
    click(*rig.page, "Options");
    rig.keepInEverySize("mixer-and-options-open");
}

TEST_CASE("pictures of the two rows in D Minor, with a dark key held in each of them")
{
    PageWithNotes rig;
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
    auto& keys = find<Piano>(*rig.page, "Two rows of keys");
    keys.touch(0, Key(Pitch(56)));
    keys.touch(1, Key(Pitch(59), KeyRow::top));
    rig.keepInEverySize("two-rows-d-minor-held");
}

TEST_CASE("pictures of Play and Clear: greyed out, and with the ring that shows where the keyboard is")
{
    PageWithNotes rig;
    HiddenWindow window{*rig.page};
    for (const auto& [title, name] : {std::pair{"Play", "ring-on-play"}, {"Clear", "ring-on-clear"}}) {
        auto& button = find(*rig.page, title);
        button.grabKeyboardFocus();
        REQUIRE(button.hasKeyboardFocus(false));
        rig.keepInEverySize(name);
    }
    window.grabKeyboardFocus();
    rig.app.workspace.tapSlot({3, 9});
    deliverMessages();
    REQUIRE_FALSE(find(*rig.page, "Clear").isEnabled());
    rig.keepInEverySize("clear-greyed-out");
}
