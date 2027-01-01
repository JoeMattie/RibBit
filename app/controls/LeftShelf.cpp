#include "LeftShelf.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int buttonsInRow = 5;
constexpr int shelfRowCount = 5;
static_assert(buttonsInRow * shelfRowCount == ShelfHotkeys::count);

// What is drawn: every button equally large, and the same gaps everywhere. The gaps belong to the buttons, so that a
// finger always hits one.
constexpr int buttonWidth = 60, buttonHeight = 49;
constexpr int columnStep = 67, rowStep = 57;
constexpr int aboveFirstRow = 1;
constexpr int bankTop = rowStep - aboveFirstRow; // On the page the shared row stands above the bank.
static_assert(buttonWidth >= look::size::touchTarget && buttonHeight >= look::size::touchTarget);

// Where a finger goes from one row to the next. A large panel opens right under the first row. One without a title or a
// row of its own opens right under the second, so neither of them cuts a button in two.
constexpr std::array<int, shelfRowCount + 1> rowEdges{0, 51, 109, 166, 223, 280};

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

} // namespace

LeftShelf::LeftShelf(AppContext& contextToUse, ShelfHotkeys::LetterAt letterAt)
    : context(contextToUse),
      workspace(contextToUse.workspace),
      play(contextToUse.workspace),
      cloneToTheRight(Icon::cloneToTheRight, cloneWithArrow(), "Clone notes to the right",
                      "Copies the selected notes right behind themselves, over what is there. Gaps erase in Options "
                      "decides about their empty slots"),
      noteChanges(contextToUse.workspace)
{
    setTitle("Play and edit");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectPlaying();
    clear.setSignColour(&look::Skin::ribbitRed);
    connectEdit(clear, [this] { workspace.clear(); });
    for (auto* button : {&clone, &select, &rotate})
        button->setColourWhenOn(&look::Skin::ribbitRed);
    connect(clone, [this] { workspace.pressClone(); });
    connectEdit(cloneToTheRight, [this] { workspace.cloneToTheRight(); });
    connect(select, [this] {
        if (targetsPatterns)
            selectPatterns();
        else
            workspace.pressSelect();
    });
    connectEdit(rotate, [this] { rotate.setOn(!rotate.getToggleState()); });
    connectEdit(patternBreak, [this] { workspace.enterBreak(); });
    connectEdit(stopNote, [this] {
        if (workspace.side() == PatternSide::automation)
            workspace.putAutomationNote(workspace.cursor());
        else
            workspace.enterStop();
    });
    connectStepButton(stepBack, -1, stepBackPress);
    connectStepButton(stepForward, 1, stepForwardPress);
    addPitchButtons();
    addChildComponent(noteChanges);
    addChildComponent(autoStep);
    addChildComponent(write);
    autoStep.onClick = [this] {
        context.toggles.set(Toggle::moveCursorAfterNote, !autoStep.getToggleState());
    };
    write.setSignColour(&look::Skin::ribbitRed);
    write.setLitColours(&look::Skin::ribbitRed, &look::Skin::textOnActive);
    write.onClick = [this] { workspace.setWriting(!workspace.isWriting()); };
    context.toggles.addListener(this);
    togglesChanged();

    hotkeys.emplace(buttonsInOrder(), contextToUse.toggles, std::move(letterAt));
    keys.onDown = [this](const juce::KeyPress& key) {
        if (key != juce::KeyPress{juce::KeyPress::spaceKey})
            return hotkeys->press(key);
        workspace.togglePlay();
        return true;
    };
    keys.onRepeat = [this](int keyCode) { hotkeys->repeat(keyCode); };
    keys.onUp = [this](int keyCode) { hotkeys->letGo(keyCode); };

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

LeftShelf::~LeftShelf()
{
    context.toggles.removeListener(this);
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

void StepButton::placeInPad(juce::Rectangle<int> pad, Direction direction)
{
    const auto side = static_cast<float>(pad.getWidth());
    const float half = side / 2;
    const auto rotate = juce::AffineTransform::rotation(static_cast<float>(direction) * juce::MathConstants<float>::halfPi,
                                                        half, half);
    wedge.clear();
    wedge.addTriangle(0, 0, side, 0, half, half);
    wedge.applyTransform(rotate);
    const auto bounds = wedge.getBounds().toNearestInt();
    setBounds(bounds + pad.getPosition());
    const auto local = juce::AffineTransform::translation(-bounds.getPosition().toFloat());
    wedge.applyTransform(local);
    face.clear();
    face.addTriangle(5, 1, side - 5, 1, half, half - 4);
    face = face.createPathWithRoundedCorners(5.0f);
    face.applyTransform(rotate.followedBy(local));
    arrow.clear();
    arrow.addTriangle(half - 8, 22, half + 8, 22, half, 10);
    arrow.applyTransform(rotate.followedBy(local));
}

bool StepButton::hitTest(int x, int y)
{
    // Sample off the diagonal so adjacent triangles never both claim a pixel on the line.
    return wedge.isEmpty() || wedge.contains(static_cast<float>(x) + 0.25f, static_cast<float>(y) + 0.5f);
}

void StepButton::paintButton(juce::Graphics& g, bool hovered, bool pressed)
{
    if (wedge.isEmpty())
        return ToolButton::paintButton(g, hovered, pressed);
    g.setColour(pressed ? look::colour::active : look::colour::control);
    g.fillPath(face);
    g.setColour(hovered || hasKeyboardFocus(false) ? look::colour::focus : look::colour::outline);
    g.strokePath(face, juce::PathStrokeType{1.5f});
    const auto ink = pressed ? look::colour::textOnActive : look::colour::text;
    g.setColour(ink.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    g.strokePath(arrow, juce::PathStrokeType{2.0f});
}

void LeftShelf::setPatternTarget(bool patterns)
{
    if (targetsPatterns != patterns) {
        targetsPatterns = patterns;
        if (patterns) {
            pitchButtons[0]->setWords("Increase pattern number");
            pitchButtons[buttonsInRow]->setWords("Decrease pattern number");
        } else {
            pitchButtons[0]->setWords("Transpose up a semitone", "Changes the selected notes");
            pitchButtons[buttonsInRow]->setWords("Transpose down a semitone", "Changes the selected notes");
        }
        refresh();
    }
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
        if (rotate.getToggleState()) {
            if (!workspace.isDragging())
                workspace.rotate(steps);
            return;
        }
        if (targetsPatterns)
            return stepPattern(steps);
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
            connectEdit(*button, [this, semitones = factor * interval] {
                if (targetsPatterns && std::abs(semitones) == 1)
                    changePatternNumber(semitones);
                else
                    workspace.transpose(semitones);
            });
        }
    };
    addRow("+", "up", 1);
    addRow(minusSign(), "down", -1);
}

void LeftShelf::refresh()
{
    const bool canEdit = workspace.canEditNotes();
    const bool canSelect = !workspace.isGridCovered() && !workspace.cursorFollows();
    loop.setOn(workspace.isLooping());
    undo.setEnabled(!workspace.isHalfDone() && context.editor.canUndo());
    redo.setEnabled(!workspace.isHalfDone() && context.editor.canRedo());

    clear.setEnabled(canEdit && canSelect && workspace.isAnythingSelected());
    // A press on it also ends Select.
    clone.setEnabled(!workspace.isGridCovered() && (workspace.canClone() || workspace.isSelecting()));
    clone.setOn(workspace.isCloning());
    cloneToTheRight.setEnabled(!workspace.isGridCovered() && workspace.canCloneToTheRight());
    select.setEnabled(targetsPatterns || canSelect || workspace.isSelecting());
    select.setOn(workspace.isSelecting() || workspace.openPatternSelection());
    const bool showsNotes = workspace.side() == PatternSide::notes;
    write.setOn(workspace.isWriting());
    write.setEnabled(showsNotes || !workspace.isHalfDone());
    if (showsNotes)
        write.setWords("Write notes", "The keys put notes at the cursor. Off: they only play");
    else
        write.setWords("Write automation",
                       "Record control changes at the cursor or, with Follow during playback, at the playhead");
    patternBreak.setEnabled(canEdit && showsNotes);
    refreshStopNote(showsNotes);
    stopNote.setEnabled(canEdit);
    const bool canRotate = canEdit && workspace.selection().steps > 1;
    rotate.setEnabled(canRotate);
    if (!canRotate)
        rotate.setOn(false);
    const bool canTranspose = canEdit && workspace.isNoteSelected();
    const auto neededFirst = neededToReachNotes(workspace);
    for (auto* button : {&clear, &clone, &cloneToTheRight, &patternBreak, &stopNote, &rotate})
        button->setNeededFirst(neededFirst);
    select.setNeededFirst(targetsPatterns ? juce::String{} : neededFirst);
    for (auto* button : {&stepBack, &stepForward}) {
        button->setEnabled(targetsPatterns || (canSelect && !workspace.isCloning()));
        button->setNeededFirst(targetsPatterns ? juce::String{} : neededFirst);
    }
    for (int i = 0; i < pitchButtons.size(); ++i) {
        auto& button = *pitchButtons[i];
        const bool changesNumber = targetsPatterns && (i == 0 || i == buttonsInRow);
        button.setNeededFirst(changesNumber ? juce::String{} : neededFirst);
        button.setEnabled(changesNumber ? canChangePatternNumber(i == 0 ? 1 : -1) : canTranspose);
    }
    const bool showsChanges = !showsNotes;
    if (noteChanges.isVisible() != showsChanges) {
        for (auto* button : pitchButtons)
            button->setVisible(showsNotes);
        noteChanges.setVisible(showsChanges);
        resized();
    }
    if (!showsNotes)
        noteChanges.refresh();
}

/// The back has no stops, so the button puts what belongs there.
void LeftShelf::refreshStopNote(bool showsNotes)
{
    if (showsNotes)
        stopNote.change(Icon::stopNote, "Stop note", "Stop note",
                        "Ends the notes on the selected tracks, at the step of the cursor");
    else
        stopNote.change(Icon::automationNote, "New", "New automation event",
                        "Puts one at the cursor. When the song gets there, it changes the controls that you give it");
}

void LeftShelf::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

ShelfHotkeys::Buttons LeftShelf::buttonsInOrder()
{
    return {&toStart,        &play,           &loop,            &undo,           &redo,
            &clear,          &clone,          &cloneToTheRight, &stepBack,       &stepForward,
            &rotate,         nullptr,         &select,          &patternBreak,   &stopNote,
            pitchButtons[0], pitchButtons[1], pitchButtons[2],  pitchButtons[3], pitchButtons[4],
            pitchButtons[5], pitchButtons[6], pitchButtons[7],  pitchButtons[8], pitchButtons[9]};
}

void LeftShelf::togglesChanged()
{
    autoStep.setOn(context.toggles.isOn(Toggle::moveCursorAfterNote));
}

void LeftShelf::addPlayingColumn(ToolButton& setNotes, ToolButton& pads, ToolButton& computer, ToolButton& keytar)
{
    playingColumn = {&setNotes, &pads, &computer, &keytar};
    for (auto* button : playingColumn)
        addAndMakeVisible(button);
}

void LeftShelf::placeBank(bool showsNotes)
{
    autoStep.setVisible(showsNotes);
    stopNote.setVisible(showsNotes);
    write.setVisible(true);
    const auto place = [](ToolButton& button, int row, int x, int width) {
        const auto edge = rowEdges.begin() + row;
        const int y = aboveFirstRow + row * rowStep;
        const int top = std::max(edge[0], bankTop);
        button.setMargins({y - top, 3, edge[1] - y - buttonHeight, 3});
        button.setBounds(x, top - bankTop, width, edge[1] - top);
    };
    const int width = getWidth() / 4;
    int nextRow = 1;
    for (auto* button : playingColumn)
        place(*button, nextRow++, 3 * width, width);
    if (!showsNotes) {
        const int half = 3 * width / 2;
        place(patternBreak, 1, 0, half);
        place(write, 1, half, half);
        return;
    }

    const std::array actions{&stopNote, &patternBreak, &autoStep, &write};
    int row = 0;
    for (int i = 0; i < buttonsInRow; ++i) {
        auto& up = *pitchButtons[i];
        auto& down = *pitchButtons[i + buttonsInRow];
        if (intervals[static_cast<std::size_t>(i)] == 2) {
            // S and X still transpose by two. Keep their reach test under the same panel as the bank.
            up.setVisible(false);
            down.setVisible(false);
            up.setBounds(pitchButtons[0]->getBounds());
            down.setBounds(pitchButtons[buttonsInRow]->getBounds());
            continue;
        }
        place(down, row + 1, 0, width);
        place(up, row + 1, width, width);
        place(*actions[static_cast<std::size_t>(row)], row + 1, 2 * width, width);
        ++row;
    }
}

void LeftShelf::resized()
{
    constexpr int leftOfButton = (columnStep - buttonWidth) / 2;
    const bool onPage = playingColumn.front() != nullptr;
    const bool showsNotes = workspace.side() == PatternSide::notes;
    const auto all = buttonsInOrder();
    for (int index = 0; index < ShelfHotkeys::count; ++index) {
        const int column = index % buttonsInRow, row = index / buttonsInRow;
        if (onPage && row > 0)
            continue;
        const auto edge = rowEdges.begin() + row;
        const int x = look::size::gap + column * columnStep, y = aboveFirstRow + row * rowStep;
        auto* slot = all[static_cast<std::size_t>(index)];
        if (!slot)
            continue;
        auto& button = *slot;
        if (button.getParentComponent() != this)
            continue;
        button.setMargins({y - edge[0], leftOfButton, edge[1] - y - buttonHeight,
                           columnStep - buttonWidth - leftOfButton});
        button.setBounds(x - leftOfButton, edge[0], columnStep, edge[1] - edge[0]);
    }
    if (onPage)
        placeBank(showsNotes);
    const int rowsWithoutPitch = onPage ? 2 : 3;
    noteChanges.setBounds(look::size::gap, rowEdges[rowsWithoutPitch] + aboveFirstRow - (onPage ? bankTop : 0),
                          (onPage ? 3 * getWidth() / 4 : getWidth()) - 2 * look::size::gap,
                          rowEdges.back() - rowEdges[rowsWithoutPitch] - 2 * aboveFirstRow);
}

} // namespace iconsequence
