#pragma once

#include "../controls/ToolButton.h"

namespace iconsequence {

struct AppContext;

/// Switches Instrument Track Lock Mode of the open song on and off, and shows which it is. In a song with notes, it
/// asks before it switches the mode on.
class TrackLockButton final : public ToolButton, private juce::ChangeListener {
public:
    explicit TrackLockButton(AppContext&);
    ~TrackLockButton() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    const Editor& editor;
    juce::ChangeBroadcaster& songChanges;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackLockButton)
};

} // namespace iconsequence
