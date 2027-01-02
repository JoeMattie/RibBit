#pragma once

#include "../controls/ToolButton.h"
#include "Toggles.h"
#include "TrackLockButton.h"

namespace iconsequence {

struct AppContext;

/// The buttons in the drawer of the Options button: the editing toggles and the playhead style, which show their state,
/// and in the last row Instrument Track Lock Mode, which belongs to the song, and the way to Settings, About and Help.
///
/// It makes itself as large as the table in Toggles.cpp needs.
class OptionsArea final : public juce::Component, private Toggles::Listener {
public:
    explicit OptionsArea(AppContext&);
    ~OptionsArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void togglesChanged() override;

    Toggles& toggles;
    juce::OwnedArray<ToolButton> switches; // In the order of toggleTable().
    ToolButton playhead;
    std::unique_ptr<juce::Button> fullscreen;
    TrackLockButton trackLock;
    ToolButton settings{Icon::settings, "Settings", "Settings", "The sound device, the MIDI keyboards and the folders"};
    ToolButton about{Icon::about, "About", "About", "The version and the licences"};
    ToolButton help{Icon::help, "Help", "Help", "Opens the manual in the browser"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OptionsArea)
};

} // namespace iconsequence
