#pragma once

#include "../keyboard/RootAndScale.h"

#include <span>

namespace iconsequence {

/// The editing switches behind the Options button, in the order it shows them.
///
/// To add one, add a name here and a row to the table in Toggles.cpp. The drawer finds room for it.
/// Two are still to come, because what they act on does not exist yet: transpose also changes drums, and live
/// recording wipes old notes.
enum class Toggle {
    moveCursorAfterNote,
    pastedGapsErase,
    playFromPatternStart,
    hearTappedNote,
    hearStep,
    tapSwitchesInstrument,
    velocityChangesSelection,
    tapMovesPlayhead,
    twoRowKeyboard
};

struct ToggleInfo {
    Toggle toggle;
    const char* key;         ///< Names it in the settings file. Never change it once a release has used it.
    const char* label;       ///< Short, for its square.
    const char* explanation; ///< A full sentence, for the tooltip and screen readers.
    bool onAtFirst;
};

/// Every toggle, in the order of the Toggle list.
std::span<const ToggleInfo> toggleTable();
const ToggleInfo& toggleInfo(Toggle);

/// The line glides with the sound. The box and the dash mark the step that plays.
enum class PlayheadStyle { line, box, dash };

/// How the person likes the app to work. Remembered between runs, and never part of a song.
///
/// Every change goes straight into the storage. Give it a juce::PropertiesFile to remember things, or
/// a plain juce::PropertySet for pictures and tests, which then always start from the defaults.
class Toggles {
public:
    explicit Toggles(juce::PropertySet& storage);

    bool isOn(Toggle) const;
    void set(Toggle, bool shouldBeOn);

    PlayheadStyle playheadStyle() const;
    void setPlayheadStyle(PlayheadStyle);

    /// Whether letters on the computer's keyboard play notes. Off at first. The switch is by the piano keys.
    bool computerKeysPlayNotes() const;
    void setComputerKeysPlayNotes(bool);

    /// Which of the two rows' keys are light. C Major at first, as on a piano. The choices are by the keys.
    RootAndScale rootAndScale() const;
    void setRootAndScale(RootAndScale);

    class Listener {
    public:
        virtual ~Listener() = default;
        /// Anything above changed.
        virtual void togglesChanged() = 0;
    };
    void addListener(Listener* listener) { listeners.add(listener); }
    void removeListener(Listener* listener) { listeners.remove(listener); }

private:
    void store(const char* key, const juce::var& value);

    juce::PropertySet& stored;
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Toggles)
};

} // namespace iconsequence
