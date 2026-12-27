#include "ButtonGrid.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int buttonsInRow = 5;
constexpr int rowCount = 4;
constexpr int rowHeight = 58;
static_assert(rowHeight >= look::size::touchTarget);
static_assert(ButtonGrid::height == rowCount * rowHeight + 3);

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

ButtonGrid::ButtonGrid(AppContext& context)
    : workspace(context.workspace),
      songChanges(context.songChanges),
      cloneToTheRight(Icon::cloneToTheRight, cloneWithArrow(), "Clone notes to the right",
                      "Copies the selected notes right behind themselves, over what is there. Gaps erase in Options "
                      "decides about their empty slots")
{
    setTitle("Edit notes");
    setFocusContainerType(FocusContainerType::focusContainer);

    clear.setSignColour(look::colour::ribbitRed);
    connect(clear, [this] { workspace.clear(); });
    for (auto* button : {&clone, &select})
        button->setColourWhenOn(look::colour::ribbitRed);
    clone.onClick = [this] { workspace.pressClone(); };
    addAndMakeVisible(clone);
    connect(cloneToTheRight, [this] { workspace.cloneToTheRight(); });
    select.onClick = [this] { workspace.pressSelect(); };
    addAndMakeVisible(select);
    connect(rotateLeft, [this] { workspace.rotate(-1); });
    connect(rotateRight, [this] { workspace.rotate(1); });
    connect(patternBreak, [this] { workspace.enterBreak(); });
    connect(stopNote, [this] { workspace.enterStop(); });
    connectStepButton(stepBack, -1, stepBackPress);
    connectStepButton(stepForward, 1, stepForwardPress);
    addPitchButtons();

    workspace.addListener(this);
    songChanges.addChangeListener(this);
    refresh();
}

ButtonGrid::~ButtonGrid()
{
    songChanges.removeChangeListener(this);
    workspace.removeListener(this);
}

void ButtonGrid::connect(ToolButton& button, std::function<void()> edit)
{
    button.onClick = unlessDragging(workspace, std::move(edit));
    addAndMakeVisible(button);
}

// The step sounds for as long as the button is held.
void ButtonGrid::connectStepButton(ToolButton& button, int steps, Press& press)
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

void ButtonGrid::addPitchButtons()
{
    const auto addRow = [this](const juce::String& sign, const juce::String& direction, int factor) {
        for (const int interval : intervals) {
            auto* button = pitchButtons.add(new ToolButton(sign + juce::String(interval), "",
                                                           "Transpose " + direction + " " + nameOfInterval(interval),
                                                           "Changes the selected notes"));
            connect(*button, [this, semitones = factor * interval] { workspace.transpose(semitones); });
        }
    };
    addRow("+", "up", 1);
    addRow(minusSign(), "down", -1);
}

void ButtonGrid::refresh()
{
    const bool canEdit = !workspace.isHalfDone();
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

void ButtonGrid::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds().withTrimmedTop(1)); // The line above it parts it from the controls.
}

void ButtonGrid::resized()
{
    juce::Array<ToolButton*> all{&clear,      &clone,       &cloneToTheRight, &stepBack,     &stepForward,
                                 &rotateLeft, &rotateRight, &select,          &patternBreak, &stopNote};
    all.addArray(pitchButtons);

    constexpr int leftOfButton = gapInRow / 2, aboveButton = gapBetweenRows / 2;
    const juce::BorderSize<int> margins{aboveButton, leftOfButton, gapBetweenRows - aboveButton,
                                        gapInRow - leftOfButton};
    const int width = (getWidth() - 2 * look::size::gap + gapInRow) / buttonsInRow;
    for (int index = 0; index < all.size(); ++index) {
        all[index]->setMargins(margins);
        all[index]->setBounds(look::size::gap - leftOfButton + index % buttonsInRow * width,
                              index / buttonsInRow * rowHeight, width, rowHeight);
    }
}

} // namespace iconsequence
