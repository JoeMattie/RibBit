#pragma once

#include "ControlsView.h"
#include "HoldToHearButton.h"
#include "InstrumentPicker.h"
#include "NameEntry.h"
#include "SoundList.h"

namespace iconsequence {

// The large panel where a person picks a preset, changes the sound and keeps it as their own.
//
// The title row holds the instrument, its preset and the buttons for the whole sound. Below it are either
// all the controls or the list of sounds. While somebody draws a wave, the title row holds its name.
class SynthPage final : public juce::Component,
                        public PanelTitleRow,
                        public PanelWithStepBack,
                        private juce::ChangeListener,
                        private Workspace::Listener {
public:
    enum class Shows { controls, sounds };

    SynthPage(AppContext&, OpenInstrument&, Shows);
    ~SynthPage() override;

    juce::Component& titleRow() override;
    bool goBack() override; // From drawing a wave.
    void show(Shows);

    void resized() override;

private:
    class TitleRow;

    void refresh();
    void startSavingAs();
    void startRenaming();
    void drawingBeganOrEnded();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void modeChanged() override { refresh(); }
    bool keepsInstrument() const override;

    OpenInstrument& instrument;
    Workspace& workspace;
    juce::ChangeBroadcaster& songChanges;
    NotePreview preview;
    WaveDrawing drawing;
    ControlsView controls;
    SoundList sounds;
    // Nobody keeps a list of drawn waves yet. A song and a sound keep theirs.
    struct NoOwnWaves : OwnPresetsInMemory {
        bool areKeptForNextTime() const override { return true; }
    };
    NoOwnWaves ownWaves;
    PresetList waves;
    std::unique_ptr<TitleRow> title;
    Shows wanted;
    bool isChoosingForNew = false; // The list is open because the instrument was, or is, an empty slot.
    std::optional<InstrumentNumber> numberOnPage;
    std::optional<Identity> soundOnPage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthPage)
};

} // namespace iconsequence
