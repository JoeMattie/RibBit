#pragma once

#include "ToolButton.h"
#include "Workspace.h"

namespace iconsequence {

struct AppContext;

/// The buttons that edit a pattern step by step, in three rows of five: clear, end the pattern or a note, step around,
/// and move notes up and down.
class ButtonGrid final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    explicit ButtonGrid(AppContext&);
    ~ButtonGrid() override;

    /// What the rows need, with the margins above and below them.
    static constexpr int height = 177;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void connect(ToolButton&, std::function<void()> edit);
    void connectStepButton(ToolButton&, int steps, Press&);
    void addPitchButtons();
    void refresh();

    void selectionChanged() override { refresh(); }
    void shownPlaceChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    Workspace& workspace;
    juce::ChangeBroadcaster& songChanges;

    ToolButton clear{Icon::clear, "Clear", "Clear", "Empties the selected slots"};
    ToolButton patternBreak{Icon::patternBreak, "Break", "Pattern break",
                            "Ends the whole column before this step, on all tracks"};
    ToolButton stopNote{Icon::stopNote, "Stop note", "Stop note",
                        "Ends the notes on the selected tracks, at the step of the cursor"};
    ToolButton stepBack{Icon::stepBack, "Step", "Step back", "Moves the cursor one step left"};
    ToolButton stepForward{Icon::stepForward, "Step", "Step forward", "Moves the cursor one step right"};
    juce::OwnedArray<ToolButton> pitchButtons; // The row that goes up, then the row that goes down.
    Press stepBackPress = Press::none;
    Press stepForwardPress = Press::none;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButtonGrid)
};

} // namespace iconsequence
