#pragma once

#include "../controls/ToolButton.h"
#include "../controls/WindowKeys.h"
#include "../controls/Workspace.h"
#include "../options/Toggles.h"
#include "KeyRange.h"
#include "Piano.h"

#include <map>

namespace iconsequence {

struct AppContext;

class KeyboardArea final : public juce::Component, private Workspace::Listener, private Toggles::Listener {
public:
    explicit KeyboardArea(AppContext&);
    ~KeyboardArea() override;

    /// For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void showFrom(int firstWhiteKey);
    void play(int finger, std::optional<Pitch>, Piano::Moment);
    bool pressComputerKey(const juce::KeyPress&);
    void modeChanged() override;
    void togglesChanged() override;

    Workspace& workspace;
    Toggles& toggles;
    std::map<int, Press> presses; // By finger.
    Piano piano;
    KeyRange range;
    ToolButton octaveDown{Icon::stepBack, "Octave", "Octave down", "Shows lower keys"};
    ToolButton octaveUp{Icon::stepForward, "Octave", "Octave up", "Shows higher keys"};
    ToolButton computerKeys{Icon::computerKeys, "Computer", "Computer keys",
                            "Letters on the computer's keyboard play the notes marked on the keys. "
                            "Z and X change the octave"};
    ToolButton write{
        Icon::write, "Write", "Write notes",
        "The keys put notes in the song: at the cursor, or where it plays while recording. Off: they only play"};

    WindowKeys keys{*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyboardArea)
};

} // namespace iconsequence
