#pragma once

#include "../controls/ReverseButton.h"
#include "InstrumentPicker.h"
#include "OpenInstrument.h"
#include "SynthPage.h"

namespace iconsequence {

struct AppContext;

// The slim strip under the grid: which instrument is open, its sound, the metronome, half speed, Reverse, and a button
// for the synth page.
class SynthArea final : public juce::Component, private juce::ChangeListener, private Workspace::Listener {
public:
    explicit SynthArea(AppContext&);
    ~SynthArea() override;

    struct PlaybackButtons {
        ToolButton &metronome, &halfSpeed, &reverse;
    };
    PlaybackButtons playbackButtons() { return {metronome, halfSpeed, reverse}; }

    ViewButton& editButton() { return edit; }
    void addEntryButtons(juce::Component& buttons);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void refresh();
    void openPage(SynthPage::Shows);
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void modeChanged() override { refresh(); }

    AppContext& context;
    PresetList presets;
    OpenInstrument instrument;
    InstrumentPicker picker;
    ArrowButton previous{"Previous sound", ArrowButton::Points::left};
    SoundNameButton sound;
    ArrowButton next{"Next sound", ArrowButton::Points::right};
    juce::Component* entryStrip = nullptr;
    ToolButton metronome{Icon::metronome, "Metro", "Metronome",
                         "A click on every fourth step while the song plays. Exported files never have it"};
    ToolButton halfSpeed{juce::String::fromUTF8("½"), "Speed", "Half speed",
                         "Everything plays at half the tempo, so that you can record a hard part slowly. The song keeps "
                         "its tempo, and exported files are at full speed"};
    ReverseButton reverse;
    SafePointer<SynthPage> editor;
    ViewButton edit{"", "Edit", "Instrument Edit", "Opens every control of this instrument"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthArea)
};

} // namespace iconsequence
