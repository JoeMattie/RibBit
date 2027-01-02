#include "../Messages.h"
#include "../controls/Rig.h"
#include "../HiddenWindow.h"
#include "controls/LeftShelf.h"
#include "files/FilesArea.h"
#include "keyboard/ComputerKeyboard.h"
#include "keyboard/ComputerKeys.h"
#include "keyboard/KeyRange.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"
#include "synth/ControlTile.h"

#include <string_view>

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
        click(page, "Instrument Edit");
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

    /// The key at a place of the lowest row, as JUCE reports it on the keyboard that this computer uses now.
    void typeAt(char place, bool goesUp = true)
    {
        const auto keys = computerKeysForTwoRows(Pitch(48), [](char at) { return systemLetterAt(at); });
        type(keys.at(std::string_view{"ZXCVBNM,./"}.find(place)).keyCode, systemLetterAt(place), goesUp);
    }
    /// The octaves in view after the key that shows higher ones.
    juce::String viewAfterOctaveUp()
    {
        const auto keys = computerKeysForTwoRows(Pitch(48), [](char at) { return systemLetterAt(at); });
        type(keys.back().keyCode, systemLetterAt(']'));
        return find<KeyRange>(page, "Range of the piano keys").getDescription();
    }
    void type(int keyCode, char32_t letter, bool goesUp = true)
    {
        const auto character = static_cast<juce::juce_wchar>(letter);
        window.getPeer()->handleKeyPress(juce::KeyPress{keyCode, {}, character});
        if (goesUp)
            letGoOfKeys();
        deliverMessages();
    }
    /// What the system says about every key press from now on.
    void setRepeating(bool isRepeating)
    {
        for (auto* keys :
             {&find<FilesArea>(page, "Files").windowKeys(), &find<LeftShelf>(page, "Play and edit").windowKeys(),
              &find<KeyboardArea>(page, "Keyboard").windowKeys()})
            keys->isRepeat = [isRepeating] { return isRepeating; };
    }

    /// What a key can change.
    struct State {
        Song song;
        bool canUndo, canRedo, isPlaying;
        juce::String keysInView;
        bool operator==(const State&) const = default;
    };
    State state()
    {
        return {app.editor.song(), app.editor.canUndo(), app.editor.canRedo(), app.workspace.isPlaying(),
                find<KeyRange>(page, "Range of the piano keys").getDescription()};
    }

    void letGoOfKeys()
    {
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
        rig.type(static_cast<int>(key), key);
        CHECK(control.isTyping());
        CHECK(rig.noteAt(0, 0) == nullptr);
    }
}

TEST_CASE("while no control of the sound is chosen, the key of the full stop plays a note")
{
    SoundPage rig;
    rig.window.grabKeyboardFocus();
    rig.typeAt('.');
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(56)); // G#1
}

TEST_CASE("a chosen control of a sound leaves the letters to the two rows")
{
    SoundPage rig;
    auto& control = rig.chosenControl();
    rig.typeAt('Z');
    CHECK_FALSE(control.isTyping());
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
}

TEST_CASE("a key that went down for a shortcut does nothing on the whole page while it repeats alone")
{
    using Mods = juce::ModifierKeys;
    struct Shortcut {
        char place;
        int modifiers;
    };
    constexpr int command = Mods::commandModifier, shift = Mods::shiftModifier;
    for (const bool isComputerOn : {true, false})
        for (const bool hasTwoRows : {true, false})
            for (const Shortcut& shortcut :
                 {Shortcut{'Z', command}, Shortcut{'Z', command | shift}, Shortcut{'X', command},
                  Shortcut{'C', command}, Shortcut{'V', command}, Shortcut{'A', command}, Shortcut{'[', command},
                  Shortcut{'Z', shift}, Shortcut{'S', shift}, Shortcut{'[', shift}, Shortcut{' ', shift}}) {
                CAPTURE(isComputerOn);
                CAPTURE(hasTwoRows);
                CAPTURE(shortcut.place);
                CAPTURE(shortcut.modifiers);
                SoundPage rig;
                rig.app.toggles.setComputerKeysPlayNotes(isComputerOn);
                rig.app.toggles.set(Toggle::twoRowKeyboard, hasTwoRows);
                rig.window.grabKeyboardFocus();
                for (const int step : {0, 1, 2})
                    rig.put(0, step, noteWith(48));
                rig.app.workspace.undo();
                REQUIRE(rig.app.editor.canRedo());

                const char32_t letter = shortcut.place == ' ' ? U' ' : systemLetterAt(shortcut.place);
                const auto character = static_cast<juce::juce_wchar>(letter);
                const int keyCode = static_cast<int>(juce::CharacterFunctions::toUpperCase(character));
                for (const bool isRepeat : {false, true}) {
                    rig.setRepeating(isRepeat);
                    rig.window.getPeer()->handleKeyPress(juce::KeyPress{keyCode, shortcut.modifiers, 0});
                }
                const auto before = rig.state();
                for (int time = 0; time < 3; ++time)
                    rig.type(keyCode, letter, false);
                CHECK(rig.state() == before);

                rig.letGoOfKeys();
                rig.setRepeating(false);
                rig.type(keyCode, letter);
                if (shortcut.place == '[' || shortcut.place == ' ')
                    CHECK_FALSE(rig.state() == before);
            }
}

TEST_CASE("a held key does not act again when somebody taps Shift or Alt")
{
    for (const bool isComputerOn : {true, false})
        for (const bool forgetsKeys : {true, false}) // JUCE does at each change of a modifier on a Mac.
            for (const char place : {'Z', '[', ' '})
                for (const int modifier : {juce::ModifierKeys::shiftModifier, juce::ModifierKeys::altModifier}) {
                    CAPTURE(isComputerOn);
                    CAPTURE(forgetsKeys);
                    CAPTURE(place);
                    CAPTURE(modifier);
                    SoundPage rig;
                    rig.app.toggles.setComputerKeysPlayNotes(isComputerOn);
                    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
                    rig.window.grabKeyboardFocus();
                    const char32_t letter = place == ' ' ? U' ' : systemLetterAt(place);
                    const auto character = static_cast<juce::juce_wchar>(letter);
                    const int keyCode = static_cast<int>(juce::CharacterFunctions::toUpperCase(character));

                    rig.type(keyCode, letter, false);
                    const auto afterPress = rig.state();
                    rig.setRepeating(true);
                    if (forgetsKeys)
                        rig.letGoOfKeys();
                    rig.window.getPeer()->handleKeyPress(juce::KeyPress{keyCode, modifier, 0});
                    if (forgetsKeys)
                        rig.letGoOfKeys();
                    for (int time = 0; time < 3; ++time)
                        rig.type(keyCode, letter, false);
                    CHECK(rig.state() == afterPress);
                }
}

TEST_CASE("the keys for the octave work beside an open panel, but not while a number is typed")
{
    for (const bool isOn : {true, false}) {
        CAPTURE(isOn);
        SoundPage rig;
        rig.app.toggles.setComputerKeysPlayNotes(isOn);
        auto& control = rig.chosenControl();
        CHECK(rig.viewAfterOctaveUp() == "B-1 to D#4");

        rig.type('1', U'1');
        REQUIRE(control.isTyping());
        CHECK(rig.viewAfterOctaveUp() == "B-1 to D#4");
    }
}

TEST_CASE("a panel or the drawer that opens or closes while keys are held leaves no note behind")
{
    for (const char* button : {"Mixer", "Options", "About", "Piano"}) {
        CAPTURE(juce::String(button));
        SoundPage rig;
        rig.app.workspace.setWriting(false);
        rig.window.grabKeyboardFocus();
        auto& keys = find<Piano>(rig.page, "Two rows of keys");
        const auto place = keys.getLocalBounds().toFloat().getBottomRight().translated(-5, -5);
        const auto isHeard = [&rig] {
            rig.runSteps(1);
            return rig.run(1000) > 0.0001f;
        };

        rig.window.pressAt(keys, place, 1000);
        rig.typeAt('Z', false);
        rig.typeAt('C', false);
        REQUIRE(isHeard());
        if (juce::String(button) == "About")
            rig.buttonSaying("Options").onClick();
        rig.buttonSaying(button).onClick();
        deliverMessages();
        CHECK(isHeard());

        rig.window.releaseAt(keys, place, 1100);
        CHECK(isHeard()); // The letters.
        rig.letGoOfKeys();
        CHECK_FALSE(isHeard());
    }
}
