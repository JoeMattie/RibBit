#pragma once

#include "ChoiceButtons.h"
#include "ControlLayout.h"
#include "ControlTile.h"
#include "NotePreview.h"

namespace iconsequence {

// Every control of the open instrument. What there is and where it goes comes from the control table alone.
class ControlsView final : public juce::Component {
public:
    ControlsView(OpenInstrument&, NotePreview&);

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
    ChoiceButtons::DrawPicture pictureFor(const ControlInfo&) const;
    void showWidthOfPulse();

    OpenInstrument& instrument;
    NotePreview& preview;
    std::vector<const ControlInfo*> shown;
    std::vector<synthpage::ControlBlock> blocks;
    std::vector<std::unique_ptr<ControlTile>> tiles;
    std::vector<std::unique_ptr<ChoiceButtons>> buttons;
    double pulseWidth; // In the picture of the wave Pulse, also while another wave is chosen.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsView)
};

} // namespace iconsequence
