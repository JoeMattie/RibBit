#pragma once

#include "../keyboard/ComputerKeyboard.h"
#include "../options/Toggles.h"
#include "NoteChanges.h"
#include "PlayButton.h"
#include "ShelfHotkeys.h"
#include "WindowKeys.h"

namespace iconsequence {

struct AppContext;

class StepButton final : public ToolButton {
public:
    using ToolButton::ToolButton;

    enum class Direction { up, right, down, left };
    void placeInPad(juce::Rectangle<int>, Direction);
    bool isInPad() const { return !wedge.isEmpty(); }
    bool hitTest(int x, int y) override;
    void paintButton(juce::Graphics&, bool hovered, bool pressed) override;

private:
    juce::Path wedge, face, arrow;
};

/// The buttons to the left of the piano and their keyboard shortcuts. The page places the transport buttons
/// in the header, but they keep their keys. On the back of a pattern, the automation note's changes replace
/// the pitch buttons.
class LeftShelf final : public juce::Component, private Workspace::Listener, private juce::ChangeListener,
                        private Toggles::Listener {
public:
    /// `letterAt` says what stands on the computer's keyboard. Tests can bring a German or a French one.
    explicit LeftShelf(
        AppContext&, ShelfHotkeys::LetterAt letterAt = [](char place) { return systemLetterAt(place); });
    ~LeftShelf() override;

    // The page places these in the header. They keep their shelf shortcuts.
    struct TransportButtons {
        ToolButton &play, &loop;
        StepButton &stepBack, &stepForward;
        ToolButton &undo, &redo;
    };
    TransportButtons transportButtons() { return {play, loop, stepBack, stepForward, undo, redo}; }

    void addPlayingColumn(ToolButton& setNotes, ToolButton& pads, ToolButton& computer, ToolButton& keytar,
                          ToolButton& metronome);
    void setPatternTarget(bool patterns);
    void refresh();
    void setNewAutomationButton(ToolButton& button) { hotkeys->newAutomation = &button; }
    std::function<bool()> canRotatePatterns;
    std::function<void()> selectPatterns;
    std::function<void(int)> stepPattern;
    std::function<void(int)> changePatternNumber;
    std::function<bool(int)> canChangePatternNumber;

    /// For tests, which have no real keys.
    WindowKeys& windowKeys() { return keys; }

    struct EditButtons {
        ToolButton &toStart, &clone, &cloneToTheRight, &clear;
    };
    EditButtons editButtons() { return {toStart, clone, cloneToTheRight, clear}; }

    struct SelectionButtons {
        ToolButton &select, &rotate;
    };
    SelectionButtons selectionButtons() { return {select, rotate}; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void connect(ToolButton&, std::function<void()> action);
    void connectEdit(ToolButton&, std::function<void()> edit);
    void connectPlaying();
    void connectStepButton(ToolButton&, int steps, Press&);
    void addPitchButtons();
    ShelfHotkeys::Buttons buttonsInOrder();
    void placeBank(bool showsNotes);
    void togglesChanged() override;
    void refreshStopNote(bool showsNotes);

    void selectionChanged() override { refresh(); }
    void modeChanged() override { refresh(); }
    void shownPlaceChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    AppContext& context;
    Workspace& workspace;

    ToolButton toStart{Icon::toStart, "To start", "Back to start"};
    PlayButton play;
    ToolButton loop{Icon::loop, "Loop", "Loop", "Repeats the selected group, or else the column on screen"};
    ToolButton undo{Icon::undo, "Undo", "Undo"};
    ToolButton redo{Icon::redo, "Redo", "Redo"};

    ToolButton clear{Icon::clear, "Delete", "Delete notes", "Empties the selected slots"};
    ToolButton clone{
        Icon::clone, "Clone", "Clone notes",
        "Puts a copy of the selected notes on the pointer. Click where it should go. Its empty slots erase "
        "nothing there. Or press an arrow key to place it right beside the notes. Escape puts it away"};
    ToolButton cloneToTheRight;
    ToolButton select{Icon::selectBetween, "Select", "Select between two slots",
                      "Press it, click another slot or go there with Step, and press it again. Escape cancels"};
    ToolButton rotate{Icon::rotate, "Rotate", "Rotate",
                      "Use the left and right arrows to wrap the selected steps around. Press Rotate again to move the cursor"};
    ToolButton patternBreak{Icon::patternBreak, "Break", "Pattern break",
                            "Ends the whole column before this step, on all tracks"};
    ToolButton stopNote{Icon::stopNote, "", ""}; // refresh() names it.
    ToolButton autoStep{Icon::cursorMovesOn, "Auto Step", "Auto Step", "Advance after each note or stop"};
    StepButton stepBack{Icon::stepBack, "Step", "Step back", "Moves the cursor one step left"};
    StepButton stepForward{Icon::stepForward, "Step", "Step forward", "Moves the cursor one step right"};
    juce::OwnedArray<ToolButton> pitchButtons; // The row that goes up, then the row that goes down.
    std::array<ToolButton*, 4> playingColumn{};
    ToolButton* metronome = nullptr;
    NoteChanges noteChanges; // In their place on the back, where nothing has a pitch.
    bool targetsPatterns = false;
    Press stepBackPress = Press::none;
    Press stepForwardPress = Press::none;
    std::optional<ShelfHotkeys> hotkeys; // When all buttons are there.
    WindowKeys keys{*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeftShelf)
};

} // namespace iconsequence
