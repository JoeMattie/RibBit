#pragma once

#include "ChoiceButtons.h"
#include "ControlLayout.h"
#include "ControlTile.h"
#include "NotePreview.h"
#include "OscillatorChoice.h"
#include "SynthDisplay.h"

namespace iconsequence {

// Every control of the open instrument. What there is and where it goes comes from the control table alone.
class ControlsView final : public juce::Component {
public:
    ControlsView(OpenInstrument&, NotePreview&);

    // Call when the song, the presets or the open instrument changed.
    void refresh();
    // The same for the cursor. An arp note there shows its chord in the pitches of the arpeggiator.
    void followCursor();
    // Ends drags and typing before another instrument is shown.
    void letGo();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // The controls that count now. LFO speed has one for its speed in Hz and one for its length in steps.
    std::vector<const ControlInfo*> shownControls() const;
    void makeControls();
    juce::Component& componentFor(const synthpage::ControlPlace&);
    ChoiceButtons& buttonsFor(const synthpage::ControlPlace&);
    ChoiceButtons::DrawPicture pictureFor(const ControlInfo&) const;
    ChoiceButtons* waves() const;
    void placeWavesAndDisplay(const synthpage::ControlPlace&, int order);
    void scrollToChosenWave();
    void showWidth();
    juce::String headingOf(const synthpage::ControlBlock&) const;

    OpenInstrument& instrument;
    NotePreview& preview;
    std::vector<const ControlInfo*> shown;
    std::vector<synthpage::ControlBlock> blocks;
    std::vector<std::unique_ptr<ControlTile>> tiles;
    std::vector<std::unique_ptr<ChoiceButtons>> buttons;
    OscillatorChoice oscillators;
    juce::Viewport waveList;
    SynthDisplay display;
    juce::Rectangle<int> displayHeading;
    double width; // In the pictures of the waves.
    std::optional<OpenInstrument::ArpNoteAt> arpNote; // Whose chord is in view.
    juce::String arpNoteName;
    std::optional<double> waveInView; // The last one that the list scrolled to.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsView)
};

} // namespace iconsequence
