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
// all the controls or the list of sounds, which also shows where a sound goes that is being saved. While somebody
// draws a wave, the title row holds its name.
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
    void toggleSounds(PanelHost&);

    void resized() override;

private:
    class TitleRow;

    void refresh();
    void save();
    void showSaved(const OpenInstrument::SaveAnswer&, const std::optional<OpenInstrument::SoundAt>& pressedFor);
    // `asked` is the answer of the button Save when it has led here.
    void startSavingAs(const SoundFolder&, const juce::String& suggestion,
                       const OpenInstrument::SaveAnswer& asked = {});
    void startRenaming();
    void startNewFolder();
    void startRenamingFolder(const std::string& folder);
    void dropSound(const OpenInstrument::AnySound&, const SoundFolder&);
    void moveSound(OwnPresetNumber, const std::string& folder);
    void drawingBeganOrEnded();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void modeChanged() override { refresh(); }
    void selectionChanged() override { controls.followCursor(); }
    void shownPlaceChanged() override { controls.followCursor(); }
    void heardControlsMoved() override;
    bool keepsInstrument() const override;

    OpenInstrument& instrument;
    Workspace& workspace;
    juce::ChangeBroadcaster& songChanges;
    NotePreview preview;
    WaveDrawing drawing;
    ControlsView controls;
    SoundList sounds;
    const HeardControls::Token isInView = workspace.showInPlay(HeardControls::Part::instrument);
    std::unique_ptr<TitleRow> title;
    Shows wanted;
    bool isChoosingForNew = false; // The list is open because the instrument was, or is, an empty slot.
    std::optional<InstrumentNumber> numberOnPage;
    std::optional<Identity> soundOnPage;
    int songsShown = 0; // See Workspace::songsShown().

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthPage)
};

} // namespace iconsequence
