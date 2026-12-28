#pragma once

#include "../mixer/ListeningVolumeControl.h"
#include "../mixer/MixerButton.h"
#include "ArmButton.h"
#include "NumberControl.h"
#include "ToolButton.h"
#include "Workspace.h"

namespace iconsequence {

struct AppContext;

/// Live recording, the note tools for whole selections, velocity, glide, the switch to the back of the patterns, how
/// loud everything is heard, shuffle, tempo and the way to the mixer. No large panel covers its upper row or the Mixer
/// button. Play, undo and what edits step by step are in the LeftShelf beside it.
class ControlsArea final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit ControlsArea(AppContext&);
    ~ControlsArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    /// Again when a panel opens or closes, because it can cover the lower row.
    void placeMessage();

private:
    /// Says for a few seconds why something did not happen.
    class Message;
    /// The small field beside Cut that shows all hotkeys.
    class KeysField;

    void connect(ToolButton&, std::function<void()> action);
    void connectEdit(ToolButton&, std::function<void()> action);
    void connectNumbers();
    void connectRecord();
    void connectBack();
    void changeSpeed(const Command&, HeldSlider = nullptr);
    void connectNoteTools();
    void connectOptions();
    void refresh();
    void refreshDragAction();

    void modeChanged() override { refresh(); }
    void selectionChanged() override { showOtherNote(); }
    void shownPlaceChanged() override { showOtherNote(); }
    void otherSongInView() override;
    void showOtherNote();
    void messageToShow(const juce::String&) override;
    void messageToTakeBack(const juce::String&) override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    AppContext& context;
    Workspace& workspace;

    ToolButton record{Icon::record, "Record", "Record",
                      "While the song plays and Write is on, keys write their notes on the steps where you hear them"};
    NumberControl tempo{"Tempo", "Tempo in beats per minute", {Tempo::lowest, Tempo::highest, 120}};
    ToolButton slower{minusSign(), "Slower", "Slower", "One beat per minute less"};
    ToolButton faster{"+", "Faster", "Faster", "One beat per minute more"};
    NumberControl shuffle{
        "Shuffle %", "How late every second step plays, in percent", {Shuffle::lowest, Shuffle::highest, 0}};
    NumberControl velocity{"Velocity",
                           "Loudness of the next note, and of the note at the cursor",
                           {Velocity::lowest, Velocity::highest, Velocity::highest}};
    ToolButton glide{Icon::glide, "Glide", "Glide", "The note at the cursor slides from the note before it"};
    ToolButton automation{Icon::automationNote, "Automation", "Automation",
                          "Turns the pattern over. On its back are the notes that change the sound of the song"};
    ArmButton arm; // Where the velocity is on the front, because automation notes have none.
    ToolButton cut{Icon::cut, "Cut", "Cut"};
    ToolButton copy{Icon::copy, "Copy", "Copy"};
    ToolButton paste{Icon::paste, "Paste", "Paste", "Puts the copied notes at the cursor"};
    ToolButton selectTrack{Icon::selectTrack, "Track", "Select track"};
    ToolButton selectAll{Icon::selectAll, "All", "Select all"};
    ToolButton dragAction{Icon::dragMoves, "", ""}; // refresh() names it.
    ToolButton options{Icon::options, "Options", "Options",
                       "Shows the switches for editing and for the playhead, Settings and About"};
    ListeningVolumeControl volume;
    MixerButton mixer;

    std::unique_ptr<KeysField> keysField;
    std::unique_ptr<Message> message;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsArea)
};

} // namespace iconsequence
