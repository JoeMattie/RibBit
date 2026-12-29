#pragma once

#include "ChoiceButtons.h"
#include "ControlLayout.h"
#include "ControlTile.h"
#include "NotePreview.h"
#include "OscillatorChoice.h"
#include "SynthDisplay.h"
#include "WaveListButtons.h"

namespace iconsequence {

// Every control of the open instrument. What there is and where it goes comes from the control table alone.
class ControlsView final : public juce::Component, private juce::AsyncUpdater {
public:
    ControlsView(OpenInstrument&, NotePreview&, WaveDrawing&);

    // Somebody has drawn a wave in the display.
    std::function<void()> onDraw = [] {};

    // Call when the song, the presets or the open instrument changed, and when drawing a wave has begun or ended.
    void refresh();
    // Call when automation may have moved some of them, up to once per screen refresh.
    void followHeard();
    // The same as refresh() for the cursor. An arp note there shows its chord in the pitches of the arpeggiator.
    void followCursor();
    // Ends drags, typing and drawing before another instrument is shown.
    void letGo();

    void paint(juce::Graphics&) override;
    void resized() override;
    void focusOfChildComponentChanged(FocusChangeType) override;

private:
    // The controls that count now. LFO speed has one for its speed in Hz and one for its length in steps.
    std::vector<const ControlInfo*> shownControls() const;
    // Whether a hand is on a box that this one takes the place of, or gives it to.
    bool waitsForHand(const ControlInfo&) const;
    void handleAsyncUpdate() override;
    void letGoOfControls(); // A drawing goes on.
    void showAll();
    void makeControls();
    juce::Component& componentFor(const synthpage::ControlPlace&);
    ChoiceButtons& buttonsFor(const synthpage::ControlPlace&);
    ChoiceButtons::DrawPicture pictureFor(const ControlInfo&) const;
    ChoiceButtons* waves() const;
    void placeWavesAndDisplay(const synthpage::ControlPlace&, int order);
    // While somebody draws a wave, the display also takes the place of the list, which can choose nothing then.
    void showListOrDrawing();
    void scrollToChosenWave();
    void scrollTo(juce::Rectangle<int> wave);
    std::vector<WaveLook> looksNow() const;
    void redrawWaves();
    juce::String headingOf(const synthpage::ControlBlock&) const;
    // What to do in the block now, in the place of its heading. Mostly empty.
    juce::String hintFor(const synthpage::ControlBlock&) const;
    void followArp();

    OpenInstrument& instrument;
    NotePreview& preview;
    WaveDrawing& drawing;
    std::vector<const ControlInfo*> shown;
    std::vector<synthpage::ControlBlock> blocks;
    std::vector<std::unique_ptr<ControlTile>> tiles;
    std::vector<std::unique_ptr<ChoiceButtons>> buttons;
    OscillatorChoice oscillators;
    NewWaveButton newWave;
    DeleteWaveButton deleteWave;
    juce::Viewport waveList;
    SynthDisplay display;
    juce::Rectangle<int> displayPlace; // Beside the list.
    juce::Rectangle<int> displayHeading;
    int wavesInList = 0;
    std::vector<WaveLook> looks; // Of the waves in the list.
    std::optional<OpenInstrument::ArpNoteAt> arpNote; // Whose chord is in view.
    juce::String arpNoteName;
    bool needsArpPitch = false;            // Arp is on, and nobody can hear it.
    std::optional<bool> arpPitchIsInNotes; // Of the song. Empty until somebody has to know it after a refresh().
    std::optional<double> waveInView; // The last one that the list scrolled to.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsView)
};

} // namespace iconsequence
