#include "ButtonGrid.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int buttonsInRow = 5;
constexpr int rowCount = 3;
constexpr int gapInRow = 7;
constexpr int gapBetweenRows = 6;
constexpr int marginAbove = 6;
constexpr int rowHeight = 51;
static_assert(rowHeight >= look::size::touchTarget);
static_assert(ButtonGrid::height == 2 * marginAbove + rowCount * rowHeight + (rowCount - 1) * gapBetweenRows);

// In semitones. The upper row goes up by these, the lower one down.
constexpr std::array<int, buttonsInRow> intervals{1, 2, 3, 5, 12};

juce::String nameOfInterval(int semitones)
{
    constexpr int octave = 12;
    if (semitones == 1)
        return "a semitone";
    return semitones == octave ? juce::String("an octave") : juce::String(semitones) + " semitones";
}

bool holdsAnything(const Slot& slot)
{
    return !std::holds_alternative<Empty>(slot);
}

} // namespace

ButtonGrid::ButtonGrid(AppContext& context) : workspace(context.workspace), songChanges(context.songChanges)
{
    setTitle("Edit notes");
    setFocusContainerType(FocusContainerType::focusContainer);

    clear.setSignColour(look::colour::ribbitRed);
    connect(clear, [this] { workspace.clear(); });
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
    const auto selected = copySlots(workspace.shownSlots(), workspace.selection()).slots;
    clear.setEnabled(std::ranges::any_of(selected, holdsAnything));
    const bool isNoteSelected = workspace.isNoteSelected();
    for (auto* button : pitchButtons)
        button->setEnabled(isNoteSelected);
}

void ButtonGrid::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void ButtonGrid::resized()
{
    juce::Array<juce::Component*> all{&clear, &patternBreak, &stopNote, &stepBack, &stepForward};
    all.addArray(pitchButtons);

    const auto area = getLocalBounds().reduced(look::size::gap, marginAbove);
    const int width = (area.getWidth() - (buttonsInRow - 1) * gapInRow) / buttonsInRow;
    for (int index = 0; index < all.size(); ++index)
        all[index]->setBounds(area.getX() + index % buttonsInRow * (width + gapInRow),
                              area.getY() + index / buttonsInRow * (rowHeight + gapBetweenRows), width, rowHeight);
}

} // namespace iconsequence
