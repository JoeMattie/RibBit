#pragma once

#include "ChoiceButtons.h"
#include "ControlLayout.h"
#include "ControlTile.h"

namespace iconsequence {

// Every control of the open instrument. What there is and where it goes comes from the control table alone.
class ControlsView final : public juce::Component {
public:
    explicit ControlsView(OpenInstrument&);

    // Call when the song, the presets or the open instrument changed.
    void refresh();
    // Ends drags and typing before another instrument is shown.
    void letGo();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // The controls that count now. LFO speed has one for its speed in Hz and one for its length in steps.
    std::vector<const ControlInfo*> shownControls() const;
    void makeControls();
    juce::Component& componentFor(const synthpage::ControlPlace&);

    OpenInstrument& instrument;
    std::vector<const ControlInfo*> shown;
    std::vector<synthpage::ControlBlock> blocks;
    std::vector<std::unique_ptr<ControlTile>> tiles;
    std::vector<std::unique_ptr<ChoiceButtons>> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsView)
};

} // namespace iconsequence
