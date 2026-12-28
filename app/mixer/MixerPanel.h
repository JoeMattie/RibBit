#pragma once

#include "TrackStrip.h"

namespace iconsequence {

// The volume of every track, with MUTE and SOLO, and of the whole song. MixerButton opens it. What is changed here goes
// into the automation note that is armed, if there is one. See Workspace::setArmed().
class MixerPanel final : public juce::Component,
                         public PanelWithoutTitle,
                         private juce::ChangeListener,
                         private juce::Timer {
public:
    explicit MixerPanel(AppContext&);
    ~MixerPanel() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void add(mixer::VolumeControl&, const ControlName&);
    void change(mixer::VolumeControl&, const ControlName&, Volume);
    void press(const ControlName&, bool isOn);
    void grab();
    void letGo();
    void endUndoStep();
    void timerCallback() override { endUndoStep(); }

    void changeListenerCallback(juce::ChangeBroadcaster*) override { showSong(); }
    void showSong();

    AppContext& context;
    Identity shownSong;
    int shownArmings = context.workspace.armings();

    // One turn of a fader is one step to undo. Two faders that are held at the same time are one step together,
    // or every small move would be a step of its own.
    int heldFaders = 0;
    mixer::VolumeControl* turned = nullptr; // By the wheel or the arrow keys, a moment ago.

    // Last, because a fader that is held when the panel closes still says that it was let go.
    juce::OwnedArray<mixer::TrackStrip> tracks;
    mixer::VolumeControl master;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerPanel)
};

} // namespace iconsequence
