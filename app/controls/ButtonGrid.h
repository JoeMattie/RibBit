#pragma once

#include "PlayButton.h"

namespace iconsequence {

struct AppContext;

/// The buttons that edit a pattern step by step, in three rows of five: step around, clear, stop a note, play, and
/// move notes up and down.
class ButtonGrid final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit ButtonGrid(AppContext&);
    ~ButtonGrid() override;

    /// What the rows need, with the margin above them. Anything below that is free for the page.
    static constexpr int height = 175;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void connect(ToolButton&, std::function<void()> edit);
    void connectStepButton(ToolButton&, int steps, Press&);
    void addPitchButtons();
    void refresh();

    void selectionChanged() override { refresh(); }
    void shownPatternChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    Workspace& workspace;
    juce::ChangeBroadcaster& songChanges;

    ToolButton clear{Icon::clear, "Clear", "Clear", "Empties the selected slots"};
    ToolButton stepBack{Icon::stepBack, "Step", "Step back", "Moves the cursor one step left"};
    PlayButton play;
    ToolButton stepForward{Icon::stepForward, "Step", "Step forward", "Moves the cursor one step right"};
    ToolButton stopNote{Icon::stopNote, "Stop note", "Stop note", "Ends the note playing on this track"};
    juce::OwnedArray<ToolButton> pitchButtons; // The row that goes up, then the row that goes down.
    Press stepBackPress = Press::none;
    Press stepForwardPress = Press::none;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButtonGrid)
};

} // namespace iconsequence
