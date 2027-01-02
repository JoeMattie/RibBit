#pragma once

#include "../controls/RightClick.h"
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

#include <array>
#include <map>
#include <vector>

namespace iconsequence {

struct AppContext;

class InstrumentPads final : public juce::Component {
public:
    InstrumentPads();
    void show(const Song&);
    WithRightClick<juce::TextButton>& button(PadNumber);
    void setHeld(PadNumber, bool);
    void setLetter(PadNumber, const juce::String&);
    void resized() override;

private:
    struct Pad final : WithRightClick<juce::TextButton> {
        void paintButton(juce::Graphics&, bool hovered, bool down) override;
        std::optional<juce::Colour> colour;
        KeyState state;
    };
    std::array<Pad, trackCount> buttons;
};

class KeyboardArea final : public juce::Component,
                           private Workspace::Listener,
                           private juce::ChangeListener,
                           private Toggles::Listener,
                           private MidiKeyboards::Listener,
                           private juce::FocusChangeListener,
                           private juce::Timer {
public:
    /// `letterAt` says what stands on the computer's keyboard. Tests can bring a German or a French one.
    explicit KeyboardArea(
        AppContext&, std::function<char32_t(char place)> letterAt = [](char place) { return systemLetterAt(place); });
    ~KeyboardArea() override;

    struct SurfaceButtons {
        ToolButton &pads, &computer, &keytar;
    };
    SurfaceButtons surfaceButtons() { return {showPads, computerKeys, keytar}; }
    juce::Component& entryButtons();
    struct PlayingState {
        enum class Surface { piano, keytar, pads };
        Surface surface;
        bool computerKeys;
        InstrumentNumber instrument;
        std::optional<PadNumber> pad;
        int song;
    };
    PlayingState playingState() const;
    void restorePlayingState(const PlayingState&);
    void showPiano();
    bool showsPiano() const { return piano.isVisible() && piano.hasLayout(pianoLayout); }
    std::function<void()> onSurfaceChange;

    /// For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    /// A question, the SONG window or an export has just closed. Keys from before that do not count.
    void coverClosed();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void choosePadInstrument(PadNumber);
    void hitPad(int finger, PadNumber, const KeyTouch& = {});
    void releasePad(int finger, const KeyTouch& = {});
    void showFrom(int pitch);
    void showView();
    void showLetters();
    std::vector<ComputerKey> keysOfComputer() const;
    bool noticeKeyboard();
    void timerCallback() override { noticeKeyboard(); }
    std::optional<Key> play(int finger, std::optional<Key>, const KeyTouch&);
    bool pressComputerKey(const juce::KeyPress&);
    void letGoOfKeys() override { letGoOfAll(); }
    void keyStaysSilent(Press) override;
    void togglesChanged() override;
    void midiCame(int keyboard, const juce::MidiMessage&, std::chrono::microseconds age) override;
    void midiKeyboardGone(int keyboard) override { letGoOfMidi(keyboard); }
    void midiKeyboardsChanged() override;
    void letGoOfMidi(int keyboard);
    std::optional<Key> keyOfMidi(int number) const;
    void globalFocusChanged(juce::Component*) override;
    void look(WaitingKeys::Time now);
    bool isAway() const;
    bool isCovered() const;
    bool midiHitCounts(std::chrono::microseconds age, WaitingKeys::Time when) const;
    void letGoOfNonMidi();
    bool letGoOfLetters();
    void letGoOfAll();

    AppContext& app;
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
    std::map<int, PadNumber> padFingers;
    std::array<Press, trackCount> padPresses{};
    InstrumentPads pads;
    /// When RibBit last saw that it was away or covered. MIDI keys from before that do not count.
    std::optional<WaitingKeys::Time> lastBlockedAt;
    bool wasAway = false; ///< At the last look.
    PianoLayout pianoLayout;
    TwoRowLayout twoRowLayout;
    Piano piano{pianoLayout};
    KeyRange range{pianoLayout};
    juce::Component entryStrip;
    ToolButton octaveDown{Icon::stepBack, "Octave", "Octave down", "Shows lower keys"};
    ToolButton octaveUp{Icon::stepForward, "Octave", "Octave up", "Shows higher keys"};
    class SnapButton;
    std::unique_ptr<SnapButton> recSnap;
    ChoiceButton root;
    ChoiceButton scale;
    ToolButton scaleOnly{"Scale", "Only", "Scale only", "Hide notes outside the chosen scale or chord"};
    ToolButton keytar{Icon::twoRowsOfKeys, "", "Keytar", "Switch between two rows of keys and the piano"};
    ToolButton computerKeys{Icon::computerKeys, "", "Computer keys"};

    ToolButton showPads{Icon::pads, "", "Pads", "Switch between sixteen pads and the piano"};
    WindowKeys keys{*this};
    /// Looks while a MIDI keyboard is connected, also one that RibBit cannot use, at least every 1/30 s. Menus and
    /// windows of the system do not say when they close, so what the last look saw counts.
    juce::TimedCallback watchForBehind{[this] { look(workspace.keyClock()); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyboardArea)
};

} // namespace iconsequence
