#pragma once

#include "../shell/PanelHost.h"

namespace iconsequence {

/// The small field in the Mixer that shows all hotkeys.
///
/// Only the pointer uses it, or a finger that is held on it. A click does nothing, so nobody leaves the keys on by
/// accident. Who cannot see them hears each key at its button.
class KeysField final : public juce::Component {
public:
    explicit KeysField(PanelHost&);

    static constexpr int width = 29; ///< With as much space at each side as between two buttons.

    void paint(juce::Graphics&) override;

private:
    void mouseEnter(const juce::MouseEvent&) override { showKeys(true); }
    void mouseExit(const juce::MouseEvent&) override { showKeys(false); }
    void showKeys(bool areShown);

    PanelHost& panels;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeysField)
};

} // namespace iconsequence
