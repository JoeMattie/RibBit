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
#include <memory>
#include <vector>

namespace iconsequence {

struct AppContext;

class KeyboardArea final : public juce::Component,
                           private Workspace::Listener,
                           private Toggles::Listener,
                           private MidiKeyboards::Listener,
                           private juce::FocusChangeListener,
                           private juce::ComponentListener,
                           private juce::Timer {
public:
    /// `letterAt` says what stands on the computer's keyboard. Tests can bring a German or a French one.
    explicit KeyboardArea(
        AppContext&, std::function<char32_t(char place)> letterAt = [](char place) { return systemLetterAt(place); });
    ~KeyboardArea() override;

    /// For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    /// A question, a window or an export has just closed. That moment counts as seen covered.
    void coverClosed();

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
    void midiKeyboardsChanged() override;
    void letGoOfMidi(int keyboard);
    std::optional<Key> keyOfMidi(int number) const;
    void globalFocusChanged(juce::Component*) override;
    void componentVisibilityChanged(juce::Component&) override;
    void look(WaitingKeys::Time now);
    void watchModalComponents();
    bool isAway() const;
    bool isCovered() const;
    bool midiHitCounts(std::chrono::microseconds age, WaitingKeys::Time when) const;
    void letGoOfNonMidi();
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
    enum class Seen { none, away, covered };
    /// What RibBit was last seen to be of away, covered or either.
    Seen seen = Seen::none;
    /// When RibBit was last seen away or covered, including when a covered page closed.
    std::optional<WaitingKeys::Time> lastBlockedAt;
    /// Whether the last covered look was because the main window had lost the focus to a dialog.
    bool coveredByFocus = false;
    struct WatchedModal {
        juce::Component::SafePointer<juce::Component> component;
        std::shared_ptr<bool> isClosed;
    };
    /// Menus and other modal components whose closing has to be noticed when it happens.
    std::vector<WatchedModal> watchedModals;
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
    /// Looks while a MIDI keyboard is connected, about 30 times a second.
    juce::TimedCallback watchForBehind{[this] { look(workspace.keyClock()); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyboardArea)
};

} // namespace iconsequence
