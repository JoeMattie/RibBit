#include "LeftShelf.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int buttonsInRow = 5;

// The first row stands beside the upper row of the controls and looks like it.
constexpr int aboveFirstRow = 6, firstRowHeight = 44, buttonWidth = 60, gapInFirstRow = 4;

constexpr int aboveOtherRows = 51;
constexpr int rowHeight = 58;
static_assert(rowHeight >= look::size::touchTarget);

// They can be seen between the buttons, and belong to them, so that a finger always hits one.
constexpr int gapInRow = 7;
constexpr int gapBetweenRows = 6;

// In semitones. The upper row goes up by these, the lower one down.
constexpr std::array<int, buttonsInRow> intervals{1, 2, 3, 5, 12};

juce::String nameOfInterval(int semitones)
{
    constexpr int octave = 12;
    if (semitones == 1)
        return "a semitone";
    return semitones == octave ? juce::String("an octave") : juce::String(semitones) + " semitones";
}

juce::String cloneWithArrow()
{
    constexpr juce::juce_wchar arrowToTheRight = 0x2192;
    return "Clone " + juce::String::charToString(arrowToTheRight);
}

bool holdsAnything(const Slot& slot)
{
    return !std::holds_alternative<Empty>(slot);
}

} // namespace

LeftShelf::LeftShelf(AppContext& contextToUse)
    : context(contextToUse),
      workspace(contextToUse.workspace),
      play(contextToUse.workspace),
      cloneToTheRight(Icon::cloneToTheRight, cloneWithArrow(), "Clone notes to the right",
                      "Copies the selected notes right behind themselves, over what is there. Gaps erase in Options "
                      "decides about their empty slots")
{
    setTitle("Play and edit");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectPlaying();
    clear.setSignColour(look::colour::ribbitRed);
    connectEdit(clear, [this] { workspace.clear(); });
    for (auto* button : {&clone, &select})
        button->setColourWhenOn(look::colour::ribbitRed);
    connect(clone, [this] { workspace.pressClone(); });
    connectEdit(cloneToTheRight, [this] { workspace.cloneToTheRight(); });
    connect(select, [this] { workspace.pressSelect(); });
    connectEdit(rotateLeft, [this] { workspace.rotate(-1); });
    connectEdit(rotateRight, [this] { workspace.rotate(1); });
    connectEdit(patternBreak, [this] { workspace.enterBreak(); });
    connectEdit(stopNote, [this] { workspace.enterStop(); });
    connectStepButton(stepBack, -1, stepBackPress);
    connectStepButton(stepForward, 1, stepForwardPress);
    addPitchButtons();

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

LeftShelf::~LeftShelf()
{
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
}

void LeftShelf::connect(ToolButton& button, std::function<void()> action)
{
    button.onClick = std::move(action);
    addAndMakeVisible(button);
}

void LeftShelf::connectEdit(ToolButton& button, std::function<void()> edit)
{
    connect(button, unlessDragging(workspace, std::move(edit)));
}

void LeftShelf::connectPlaying()
{
    connect(toStart, [this] { workspace.backToStart(); });
    addAndMakeVisible(play);
    connect(loop, [this] { workspace.setLooping(!workspace.isLooping()); });
    connectEdit(undo, [this] { workspace.undo(); });
    connectEdit(redo, [this] { workspace.redo(); });
}

// The step sounds for as long as the button is held.
void LeftShelf::connectStepButton(ToolButton& button, int steps, Press& press)
{
    button.setTriggeredOnMouseDown(true);
    button.onStateChange = [this, &button, &press] {
        if (!button.isDown())
            workspace.letGo(std::exchange(press, Press::none));
    };
    button.onClick = [this, steps, &press] {
        if (!workspace.isDragging() || workspace.isSelecting())
            press = workspace.pressStep(steps);
    };
    addAndMakeVisible(button);
}

void LeftShelf::addPitchButtons()
{
    const auto addRow = [this](const juce::String& sign, const juce::String& direction, int factor) {
        for (const int interval : intervals) {
            auto* button = pitchButtons.add(new ToolButton(sign + juce::String(interval), "",
                                                           "Transpose " + direction + " " + nameOfInterval(interval),
                                                           "Changes the selected notes"));
            connectEdit(*button, [this, semitones = factor * interval] { workspace.transpose(semitones); });
        }
    };
    addRow("+", "up", 1);
    addRow(minusSign(), "down", -1);
}

void LeftShelf::refresh()
{
    const bool canEdit = !workspace.isHalfDone();
    loop.setOn(workspace.isLooping());
    undo.setEnabled(canEdit && context.editor.canUndo());
    redo.setEnabled(canEdit && context.editor.canRedo());

    const auto selected = copySlots(workspace.shownSlots(), workspace.selection()).slots;
    clear.setEnabled(canEdit && std::ranges::any_of(selected, holdsAnything));
    clone.setEnabled(workspace.canClone() || workspace.isSelecting()); // A press on it also ends Select.
    clone.setOn(workspace.isCloning());
    cloneToTheRight.setEnabled(workspace.canCloneToTheRight());
    select.setOn(workspace.isSelecting());
    for (auto* button : {&stepBack, &stepForward})
        button->setEnabled(!workspace.isCloning());
    for (auto* button : {&patternBreak, &stopNote})
        button->setEnabled(canEdit);
    const bool canRotate = canEdit && workspace.selection().steps > 1;
    rotateLeft.setEnabled(canRotate);
    rotateRight.setEnabled(canRotate);
    const bool canTranspose = canEdit && workspace.isNoteSelected();
    for (auto* button : pitchButtons)
        button->setEnabled(canTranspose);
}

void LeftShelf::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void LeftShelf::resized()
{
    int nextX = look::size::gap;
    for (ToolButton* button : std::initializer_list<ToolButton*>{&toStart, &play, &loop, &undo, &redo}) {
        button->setBounds(nextX, aboveFirstRow, buttonWidth, firstRowHeight);
        nextX += buttonWidth + gapInFirstRow;
    }

    juce::Array<ToolButton*> others{&clear,      &clone,       &cloneToTheRight, &stepBack,     &stepForward,
                                    &rotateLeft, &rotateRight, &select,          &patternBreak, &stopNote};
    others.addArray(pitchButtons);

    constexpr int leftOfButton = gapInRow / 2, aboveButton = gapBetweenRows / 2;
    const juce::BorderSize<int> margins{aboveButton, leftOfButton, gapBetweenRows - aboveButton,
                                        gapInRow - leftOfButton};
    const int width = buttonWidth + gapInRow;
    for (int index = 0; index < others.size(); ++index) {
        others[index]->setMargins(margins);
        others[index]->setBounds(look::size::gap - leftOfButton + index % buttonsInRow * width,
                                 aboveOtherRows + index / buttonsInRow * rowHeight, width, rowHeight);
    }
}

} // namespace iconsequence
