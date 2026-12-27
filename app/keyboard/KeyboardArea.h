#pragma once

#include "../controls/ToolButton.h"
#include "../controls/WindowKeys.h"
#include "../controls/Workspace.h"
#include "../midi/MidiKeyboards.h"
#include "../options/Toggles.h"
#include "ChoiceButton.h"
#include "ComputerKeyboard.h"
#include "KeyRange.h"
#include "Piano.h"
#include "PianoLayout.h"
#include "TwoRowLayout.h"

#include <map>

namespace iconsequence {

struct AppContext;

class KeyboardArea final : public juce::Component,
                           private Workspace::Listener,
                           private Toggles::Listener,
                           private MidiKeyboards::Listener,
                           private juce::FocusChangeListener,
                           private juce::Timer {
public:
    /// `letterAt` says what stands on the computer's keyboard. Tests can bring a German or a French one.
    explicit KeyboardArea(
        AppContext&, std::function<char32_t(char place)> letterAt = [](char place) { return systemLetterAt(place); });
    ~KeyboardArea() override;

    /// For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void showFrom(int pitch);
    void showView();
    void showLetters();
    std::vector<ComputerKey> keysOfComputer() const;
    bool noticeKeyboard();
    void timerCallback() override { noticeKeyboard(); }
    std::optional<Key> play(int finger, std::optional<Key>, const KeyTouch&);
    bool pressComputerKey(const juce::KeyPress&);
    void modeChanged() override;
    void letGoOfKeys() override { letGoOfAll(); }
    void keyStaysSilent(Press) override;
    void togglesChanged() override;
    void midiCame(int keyboard, const juce::MidiMessage&, std::chrono::microseconds age) override;
    void midiKeyboardGone(int keyboard) override { letGoOfMidi(keyboard); }
    void letGoOfMidi(int keyboard);
    std::optional<Key> keyOfMidi(int number) const;
    void globalFocusChanged(juce::Component*) override;
    void observeFront(WaitingKeys::Time now);
    void letGoWhenBehind();
    bool letGoOfLetters();
    void letGoOfAll();

    Workspace& workspace;
    Toggles& toggles;
    MidiKeyboards& midi;
    PanelHost& panels;
    std::function<char32_t(char place)> letterOnComputer;
    /// What stood on it when we last asked.
    std::vector<ComputerKey> knownKeyboard;
    /// A key was held when the keyboard changed, and can repeat as another letter now.
    bool isWaitingForRelease = false;
    struct HeldKey {
        Press press = Press::none;
        std::optional<Key> key; ///< Only when it sounds.
    };
    std::map<int, HeldKey> fingers;
    /// When RibBit came back to the front, if it had been behind. Hits before this do not count.
    std::optional<WaitingKeys::Time> cameBackAt;
    /// What the window was last seen to be, so that a return to the front stands out.
    bool wasInFront = true;
    PianoLayout pianoLayout;
    TwoRowLayout twoRowLayout;
    Piano piano{pianoLayout};
    KeyRange range{pianoLayout};
    ToolButton octaveDown{Icon::stepBack, "Octave", "Octave down", "Shows lower keys"};
    ToolButton octaveUp{Icon::stepForward, "Octave", "Octave up", "Shows higher keys"};
    ChoiceButton root;
    ChoiceButton scale;
    ToolButton computerKeys{Icon::computerKeys, "Computer", "Computer keys"};
    ToolButton write{Icon::write, "Write", "Write notes", "The keys put notes at the cursor. Off: they only play"};

    WindowKeys keys{*this};
    /// Runs while a MIDI key is held. JUCE says nothing when the window goes behind and no part of it had the focus.
    juce::TimedCallback watchForBehind{[this] { letGoWhenBehind(); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyboardArea)
};

} // namespace iconsequence
