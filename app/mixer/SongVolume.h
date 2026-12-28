#pragma once

#include "VolumeControl.h"

namespace iconsequence {

struct AppContext;

/// The volume of the whole song in the upper row of controls: Master of the mixer in a second place, within reach while
/// the mixer is closed. It looks like the numbers beside it, so a click on its slider jumps there.
class SongVolume final : public mixer::VolumeControl, private juce::ChangeListener, private juce::Timer {
public:
    explicit SongVolume(AppContext&);
    ~SongVolume() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void change(Volume);
    void endUndoStepAfterPause();
    void endUndoStep();
    void showSong();

    void changeListenerCallback(juce::ChangeBroadcaster*) override { showSong(); }
    void timerCallback() override { endUndoStep(); }

    AppContext& context;
    Identity shownSong;
    int shownArmings = context.workspace.armings();
    bool isHeld = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongVolume)
};

} // namespace iconsequence
