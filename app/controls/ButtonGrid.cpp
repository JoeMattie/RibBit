#include "ButtonGrid.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int buttonsInRow = 5;
constexpr int rowCount = 3;
constexpr int gapInGrid = 7;
constexpr int rowHeight = 51;
static_assert(rowHeight >= look::size::touchTarget);
static_assert(ButtonGrid::height == look::size::gap + rowCount * rowHeight + (rowCount - 1) * gapInGrid);

// In semitones. The upper row goes up by these, the lower one down.
constexpr std::array<int, buttonsInRow> intervals{1, 2, 3, 5, 12};

juce::String nameOfInterval(int semitones)
{
    constexpr int octave = 12;
    if (semitones == 1)
        return "a semitone";
    return semitones == octave ? juce::String("an octave") : juce::String(semitones) + " semitones";
}

bool holdsNote(const Slot& slot)
{
    return std::holds_alternative<Note>(slot);
}

bool holdsAnything(const Slot& slot)
{
    return !std::holds_alternative<Empty>(slot);
}

} // namespace

ButtonGrid::ButtonGrid(AppContext& context)
    : workspace(context.workspace), songChanges(context.songChanges), play(context.workspace)
{
    setTitle("Edit and play");
    setFocusContainerType(FocusContainerType::focusContainer);

    clear.setSignColour(look::colour::clearSign);
    connect(clear, [this] { workspace.clear(); });
    connectStepButton(stepBack, -1, stepBackPress);
    addAndMakeVisible(play);
    connectStepButton(stepForward, 1, stepForwardPress);
    connect(stopNote, [this] { workspace.enterStop(); });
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
    connect(button, [this, steps, &press] { press = workspace.pressStep(steps); });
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
    const auto selected = copySlots(workspace.shownPattern(), workspace.selection()).slots;
    clear.setEnabled(std::ranges::any_of(selected, holdsAnything));
    const bool isNoteSelected = std::ranges::any_of(selected, holdsNote);
    for (auto* button : pitchButtons)
        button->setEnabled(isNoteSelected);
}

void ButtonGrid::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void ButtonGrid::resized()
{
    juce::Array<juce::Component*> all{&clear, &stepBack, &play, &stepForward, &stopNote};
    all.addArray(pitchButtons);

    const auto area = getLocalBounds().reduced(look::size::gap);
    const int width = (area.getWidth() - (buttonsInRow - 1) * gapInGrid) / buttonsInRow;
    for (int index = 0; index < all.size(); ++index)
        all[index]->setBounds(area.getX() + index % buttonsInRow * (width + gapInGrid),
                              area.getY() + index / buttonsInRow * (rowHeight + gapInGrid), width, rowHeight);
}

} // namespace iconsequence
