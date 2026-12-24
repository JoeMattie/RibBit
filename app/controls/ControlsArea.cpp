#include "ControlsArea.h"

#include <algorithm>
#include <numeric>
#include <vector>

namespace iconsequence {

namespace {

constexpr auto spaceDoesTheSame = "The space bar does the same";

struct TransposeButton {
    int semitones;
    const char* label;
    const char* fullName;
};

// Any interval can be reached by pressing again. To offer others, change this list.
constexpr std::array transposeButtons{
    TransposeButton{-12, "Octave", "Transpose down an octave"},
    TransposeButton{-1, "Semi", "Transpose down a semitone"},
    TransposeButton{1, "Semi", "Transpose up a semitone"},
    TransposeButton{12, "Octave", "Transpose up an octave"},
};

juce::String withSign(int semitones)
{
    return (semitones < 0 ? minusSign() : juce::String("+")) + juce::String(std::abs(semitones));
}

struct Cell {
    juce::Component* component;
    int width;
};
using Group = std::vector<Cell>;

/// Places groups of controls from left to right and shares the room that is left between the groups.
void placeRow(juce::Rectangle<int> row, const std::vector<Group>& groups)
{
    constexpr int gapInGroup = 4;
    int used = 0;
    for (const Group& group : groups)
        for (const Cell& cell : group)
            used += cell.width + (&cell == &group.back() ? 0 : gapInGroup);
    const int gapCount = static_cast<int>(groups.size()) - 1;
    const int gapBetween = (row.getWidth() - used) / gapCount;
    jassert(gapBetween > gapInGroup); // The row is too full.

    for (const Group& group : groups) {
        for (const Cell& cell : group) {
            cell.component->setBounds(row.removeFromLeft(cell.width));
            if (&cell != &group.back())
                row.removeFromLeft(gapInGroup);
        }
        row.removeFromLeft(gapBetween);
    }
}

bool isNote(const Slot& slot)
{
    return std::holds_alternative<Note>(slot);
}

bool isFilled(const Slot& slot)
{
    return !std::holds_alternative<Empty>(slot);
}

} // namespace

class ControlsArea::Message final : public juce::Component, private juce::Timer {
public:
    Message()
    {
        setTitle("Message");
        setAlwaysOnTop(true);
    }

    void say(const juce::String& newText)
    {
        constexpr int shownMilliseconds = 5000;
        text = newText;
        setDescription(text);
        setVisible(true);
        repaint();
        startTimer(shownMilliseconds);
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
    }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced(look::size::outline);
        g.setColour(look::colour::panel);
        g.fillRect(getLocalBounds());
        g.setColour(look::colour::warning);
        g.drawRoundedRectangle(area, look::size::corner, look::size::outline);
        g.setFont(look::font::body());
        g.drawFittedText(text, getLocalBounds().reduced(12, 2), juce::Justification::centredLeft, 2);
    }

private:
    void mouseDown(const juce::MouseEvent&) override { hide(); }
    void timerCallback() override { hide(); }

    void hide()
    {
        stopTimer();
        setVisible(false);
    }

    juce::String text;
};

ControlsArea::ControlsArea(AppContext& contextToUse)
    : context(contextToUse), workspace(contextToUse.workspace), message(std::make_unique<Message>())
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectPlaying();
    connectNumbers();
    connectNoteTools();
    addChildComponent(*message);

    keys.onDown = [this](const juce::KeyPress& key) {
        const bool isPlayKey = key == juce::KeyPress{juce::KeyPress::spaceKey};
        if (isPlayKey)
            workspace.togglePlay();
        return isPlayKey;
    };

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

ControlsArea::~ControlsArea()
{
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
}

void ControlsArea::connect(ToolButton& button, std::function<void()> action)
{
    button.onClick = std::move(action);
    addAndMakeVisible(button);
}

// These do nothing while a finger holds the grid. A second finger would edit what the first one is dragging,
// or the selection from before it.
void ControlsArea::connectEdit(ToolButton& button, std::function<void()> action)
{
    connect(button, [this, edit = std::move(action)] {
        if (!workspace.isDragging())
            edit();
    });
}

void ControlsArea::connectPlaying()
{
    connect(toStart, [this] { workspace.backToStart(); });
    connect(play, [this] { workspace.togglePlay(); });
    connect(record, [this] { workspace.setRecordOn(!workspace.isRecordOn()); });
    connect(loop, [this] { workspace.setLooping(!workspace.isLooping()); });
    connectEdit(undo, [this] { workspace.undo(); });
    connectEdit(redo, [this] { workspace.redo(); });
    connect(slower, [this] { workspace.change(setTempo(Tempo::clamped(tempo.value() - 1))); });
    connect(faster, [this] { workspace.change(setTempo(Tempo::clamped(tempo.value() + 1))); });
    slower.setRepeatSpeed(400, 60);
    faster.setRepeatSpeed(400, 60);
}

void ControlsArea::connectNumbers()
{
    tempo.onChange = [this](int value) { workspace.change(setTempo(Tempo::clamped(value)), tempo.heldSlider()); };
    shuffle.onChange = [this](int value) {
        workspace.change(setShuffle(Shuffle::clamped(value)), shuffle.heldSlider());
    };
    velocity.onChange = [this](int value) {
        if (workspace.isDragging())
            velocity.show(workspace.velocity().value());
        else
            workspace.setVelocity(Velocity::clamped(value), velocity.heldSlider());
    };
    for (auto* number : {&tempo, &shuffle, &velocity}) {
        number->onLetGo = [this, number] { workspace.letGoOfSlider(number); };
        addAndMakeVisible(number);
    }
}

void ControlsArea::connectNoteTools()
{
    connectEdit(glide, [this] {
        if (const auto note = workspace.noteAtCursor())
            workspace.setGlideAtCursor(!note->glide);
    });
    connectStepButton(stepBack, -1, stepBackPress);
    connectStepButton(stepForward, 1, stepForwardPress);
    connectEdit(stopNote, [this] { workspace.enterStop(); });
    connectEdit(patternBreak, [this] { workspace.enterBreak(); });
    connectEdit(clear, [this] { workspace.clear(); });
    connectEdit(cut, [this] { workspace.cut(); });
    connectEdit(copy, [this] { workspace.copy(); });
    connectEdit(paste, [this] { workspace.paste(); });
    for (const TransposeButton& info : transposeButtons)
        connectEdit(*transposes.add(new ToolButton(withSign(info.semitones), info.label, info.fullName,
                                                   "Changes the selected notes")),
                    [this, semitones = info.semitones] { workspace.transpose(semitones); });
    connectEdit(rotateLeft, [this] { workspace.rotate(-1); });
    connectEdit(rotateRight, [this] { workspace.rotate(1); });
    connectEdit(selectTrack, [this] { workspace.selectTrack(); });
    connectEdit(selectAll, [this] { workspace.selectAll(); });
    connect(dragAction, [this] {
        workspace.setDragAction(workspace.dragAction() == DragAction::move ? DragAction::copy : DragAction::move);
    });
}

// The step sounds for as long as the button is held.
void ControlsArea::connectStepButton(ToolButton& button, int steps, Press& press)
{
    button.setTriggeredOnMouseDown(true);
    button.onStateChange = [this, &button, &press] {
        if (!button.isDown())
            workspace.letGo(std::exchange(press, Press::none));
    };
    connectEdit(button, [this, steps, &press] { press = workspace.pressStep(steps); });
}

void ControlsArea::refresh()
{
    const Song& song = context.editor.song();
    tempo.show(song.tempo.value());
    slower.setEnabled(song.tempo > Tempo(Tempo::lowest));
    faster.setEnabled(song.tempo < Tempo(Tempo::highest));
    shuffle.show(song.shuffle.value());
    velocity.show(workspace.velocity().value());

    if (workspace.isPlaying())
        play.change(Icon::stop, "Stop", "Stop", spaceDoesTheSame);
    else
        play.change(Icon::play, "Play", "Play", spaceDoesTheSame);
    play.setOn(workspace.isPlaying());
    loop.setOn(workspace.isLooping());
    refreshRecord();
    refreshDragAction();

    const auto note = workspace.noteAtCursor();
    glide.setEnabled(note.has_value());
    glide.setOn(note && note->glide);

    undo.setEnabled(context.editor.canUndo());
    redo.setEnabled(context.editor.canRedo());
    paste.setEnabled(workspace.canPaste());

    const auto selected = copySlots(workspace.shownPattern(), workspace.selection()).slots;
    const bool canRotate = workspace.selection().steps > 1;
    rotateLeft.setEnabled(canRotate);
    rotateRight.setEnabled(canRotate);
    clear.setEnabled(std::ranges::any_of(selected, isFilled));
    for (auto* transpose : transposes)
        transpose->setEnabled(std::ranges::any_of(selected, isNote));
}

void ControlsArea::refreshRecord()
{
    if (workspace.isRecording())
        record.change(Icon::record, "Recording", "Recording", "Press to stop recording. The song plays on");
    else if (!workspace.isRecordOn())
        record.change(Icon::record, "Record", "Record", "Notes you play on the keys while the song plays go into it");
    else if (workspace.isWriting())
        record.change(Icon::recordReady, "Ready", "Record: ready", "Recording begins when the song plays");
    else
        record.change(Icon::recordReady, "Ready", "Record: ready, but Write is off", "Turn on Write to record");
    record.setOn(workspace.isRecordOn(), workspace.isRecording() ? look::colour::warning : look::colour::active);
}

void ControlsArea::refreshDragAction()
{
    if (workspace.dragAction() == DragAction::move)
        dragAction.change(Icon::dragMoves, "Drag: Move", "Dragging moves notes", "Press to make dragging copy them");
    else
        dragAction.change(Icon::dragCopies, "Drag: Copy", "Dragging copies notes", "Press to make dragging move them");
}

void ControlsArea::messageToShow(const juce::String& text)
{
    message->say(text);
}

void ControlsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void ControlsArea::resized()
{
    constexpr int button = 60;
    constexpr int narrow = 48;
    auto area = getLocalBounds().reduced(look::size::gap, 6);
    const auto top = area.removeFromTop(look::size::touchTarget);
    const auto bottom = area.removeFromBottom(look::size::touchTarget);

    placeRow(top, {{{&toStart, button}, {&play, 72}, {&record, 72}, {&loop, button}},
                   {{&tempo, 180}, {&slower, narrow}, {&faster, narrow}},
                   {{&shuffle, 160}},
                   {{&velocity, 220}, {&glide, button}},
                   {{&undo, button}, {&redo, button}}});

    Group transposeGroup;
    for (auto* transpose : transposes)
        transposeGroup.push_back({transpose, 52});
    placeRow(bottom, {{{&stepBack, 56}, {&stepForward, 56}},
                      {{&stopNote, 72}, {&patternBreak, 88}, {&clear, button}},
                      {{&cut, 56}, {&copy, 56}, {&paste, 56}},
                      transposeGroup,
                      {{&rotateLeft, button}, {&rotateRight, button}},
                      {{&selectTrack, 56}, {&selectAll, 56}, {&dragAction, 76}}});

    message->setBounds(top.withLeft(shuffle.getX()).withRight(glide.getRight()));
}

} // namespace iconsequence
