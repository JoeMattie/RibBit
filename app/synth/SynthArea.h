#pragma once

#include "InstrumentPicker.h"
#include "OpenInstrument.h"
#include "SynthPage.h"

namespace iconsequence {

struct AppContext;

// The slim strip under the grid: which instrument is open, its sound, and a button for the synth page.
class SynthArea final : public juce::Component, private juce::ChangeListener, private Workspace::Listener {
public:
    explicit SynthArea(AppContext&);
    ~SynthArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void refresh();
    void openPage(SynthPage::Shows);
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void modeChanged() override { refresh(); }

    AppContext& context;
    OwnPresetsInMemory ownPresets;
    PresetList presets;
    OpenInstrument instrument;
    InstrumentPicker picker;
    SoundNameButton sound;
    juce::TextButton edit{"Edit"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthArea)
};

} // namespace iconsequence
