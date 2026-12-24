#pragma once

#include "NumberControl.h"
#include "ToolButton.h"
#include "WindowKeys.h"
#include "Workspace.h"

namespace iconsequence {

struct AppContext;

/// Playing, tempo, shuffle, velocity, undo and all the note tools. Nothing is hidden in a menu.
class ControlsArea final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit ControlsArea(AppContext&);
    ~ControlsArea() override;

    /// For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    /// Says for a few seconds why something did not happen.
    class Message;

    void connect(ToolButton&, std::function<void()> action);
    void connectEdit(ToolButton&, std::function<void()> action);
    void connectPlaying();
    void connectNumbers();
    void connectNoteTools();
    void connectStepButton(ToolButton&, int steps, Press&);
    void refresh();
    void refreshRecord();
    void refreshDragAction();

    void modeChanged() override { refresh(); }
    void selectionChanged() override { refresh(); }
    void shownPatternChanged() override { refresh(); }
    void messageToShow(const juce::String&) override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    AppContext& context;
    Workspace& workspace;

    ToolButton toStart{Icon::toStart, "To start", "Back to start"};
    ToolButton play{Icon::play, "", ""};     // refresh() names it.
    ToolButton record{Icon::record, "", ""}; // refresh() names it.
    ToolButton loop{Icon::loop, "Loop", "Loop", "Repeats this pattern"};
    NumberControl tempo{"Tempo", "Tempo in beats per minute", {Tempo::lowest, Tempo::highest, 120}};
    ToolButton slower{minusSign(), "Slower", "Slower", "One beat per minute less"};
    ToolButton faster{"+", "Faster", "Faster", "One beat per minute more"};
    NumberControl shuffle{
        "Shuffle %", "How late every second step plays, in percent", {Shuffle::lowest, Shuffle::highest, 0}};
    NumberControl velocity{"Velocity",
                           "Loudness of the next note, and of the note at the cursor",
                           {Velocity::lowest, Velocity::highest, Velocity::highest}};
    ToolButton glide{Icon::glide, "Glide", "Glide", "The note at the cursor slides from the note before it"};
    ToolButton undo{Icon::undo, "Undo", "Undo"};
    ToolButton redo{Icon::redo, "Redo", "Redo"};

    ToolButton stepBack{Icon::stepBack, "Step", "Step back", "Moves the cursor one step left"};
    ToolButton stepForward{Icon::stepForward, "Step", "Step forward", "Moves the cursor one step right"};
    Press stepBackPress = Press::none;
    Press stepForwardPress = Press::none;
    ToolButton stopNote{Icon::stopNote, "Stop note", "Stop note", "Ends the note playing on this track"};
    ToolButton patternBreak{Icon::patternBreak, "Pattern break", "Pattern break",
                            "Ends the whole pattern before this step"};
    ToolButton clear{Icon::clear, "Clear", "Clear", "Empties the selected slots"};
    ToolButton cut{Icon::cut, "Cut", "Cut"};
    ToolButton copy{Icon::copy, "Copy", "Copy"};
    ToolButton paste{Icon::paste, "Paste", "Paste", "Puts the copied notes at the cursor"};
    juce::OwnedArray<ToolButton> transposes;
    ToolButton rotateLeft{Icon::rotateLeft, "Rotate", "Rotate left",
                          "Moves the selected steps one left. The first comes back at the end"};
    ToolButton rotateRight{Icon::rotateRight, "Rotate", "Rotate right",
                           "Moves the selected steps one right. The last comes back at the start"};
    ToolButton selectTrack{Icon::selectTrack, "Track", "Select track"};
    ToolButton selectAll{Icon::selectAll, "All", "Select all"};
    ToolButton dragAction{Icon::dragMoves, "", ""}; // refresh() names it.

    std::unique_ptr<Message> message;
    WindowKeys keys{*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlsArea)
};

} // namespace iconsequence
