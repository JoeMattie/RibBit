#include "../Messages.h"
#include "../controls/Rig.h"
#include "../grid/HiddenWindow.h"
#include "keyboard/ComputerKeyboard.h"
#include "synth/ControlTile.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The whole page with the sound open, the two rows and Computer on. Keys go the way that JUCE sends them.
struct SoundPage : Rig {
    SoundPage()
    {
        app.toggles.set(Toggle::twoRowKeyboard, true);
        app.toggles.setComputerKeysPlayNotes(true);
        window.setWantsKeyboardFocus(true); // As the real one does.
        buttonSaying("Edit").onClick();
        deliverMessages();
    }

    juce::Button& buttonSaying(const juce::String& text)
    {
        juce::Button* found = nullptr;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
                    found = button;
                search(*child);
            }
        };
        search(page);
        REQUIRE_MESSAGE(found, "No button says ", text);
        return *found;
    }

    ControlTile& chosenControl()
    {
        auto& tune = find<ControlTile>(page, "Sound Tune");
        tune.grabKeyboardFocus();
        REQUIRE(tune.hasKeyboardFocus(false));
        return tune;
    }

    void type(char32_t letter)
    {
        const auto character = static_cast<juce::juce_wchar>(letter);
        window.getPeer()->handleKeyPress(juce::KeyPress{static_cast<int>(letter), {}, character});
        window.getPeer()->handleKeyUpOrDown(false);
        deliverMessages();
    }

    PageView page{model};
    HiddenWindow window{page};
};

} // namespace

TEST_CASE("a chosen control of a sound takes digits, minus and full stop, and they play no note")
{
    for (const char32_t key : {U'1', U'-', U'.'}) {
        CAPTURE(static_cast<char>(key));
        SoundPage rig;
        auto& control = rig.chosenControl();
        rig.type(key);
        CHECK(control.isTyping());
        CHECK(rig.noteAt(0, 0) == nullptr);
    }
}

TEST_CASE("while no control of the sound is chosen, the key of the full stop plays a note")
{
    SoundPage rig;
    rig.window.grabKeyboardFocus();
    rig.type(systemLetterAt('.')); // What it says on this computer.
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(56)); // G#1
}

TEST_CASE("a chosen control of a sound leaves the letters to the two rows")
{
    SoundPage rig;
    auto& control = rig.chosenControl();
    rig.type(systemLetterAt('Z'));
    CHECK_FALSE(control.isTyping());
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
}
