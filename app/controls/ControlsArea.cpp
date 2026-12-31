#include "ControlsArea.h"
#include "../options/OptionsArea.h"

#include <vector>

namespace iconsequence {

namespace {

struct Cell {
    juce::Component* component;
    int width;
};
struct Group {
    int x; // Where its first control begins.
    std::vector<Cell> cells;
};

void placeRow(juce::Rectangle<int> row, const std::vector<Group>& groups)
{
    constexpr int gapInGroup = 4;
    for (const Group& group : groups) {
        auto place = row.withLeft(group.x);
        for (const Cell& cell : group.cells) {
            cell.component->setBounds(place.removeFromLeft(cell.width));
            place.removeFromLeft(gapInGroup);
        }
    }
}

} // namespace

ControlsArea::ControlsArea(AppContext& contextToUse)
    : context(contextToUse),
      workspace(contextToUse.workspace),
      arm(contextToUse.workspace),
      mixer(contextToUse),
      keysField(contextToUse.panels)
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectNumbers();
    connectBack();
    connectNoteTools();
    connectOptions();
    addAndMakeVisible(mixer);
    addAndMakeVisible(keysField);

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

ControlsArea::~ControlsArea()
{
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
    for (auto* number : {&tempo, &shuffle, &velocity})
        number->endRunOfWheel();
}

void ControlsArea::connect(ToolButton& button, std::function<void()> action)
{
    button.onClick = std::move(action);
    addAndMakeVisible(button);
}

void ControlsArea::connectEdit(ToolButton& button, std::function<void()> action)
{
    connect(button, unlessDragging(workspace, std::move(action)));
}

void ControlsArea::connectNumbers()
{
    connect(slower, [this] { changeSpeed(setTempo(Tempo::clamped(tempo.value() - 1))); });
    connect(faster, [this] { changeSpeed(setTempo(Tempo::clamped(tempo.value() + 1))); });
    slower.setRepeatSpeed(400, 60);
    faster.setRepeatSpeed(400, 60);
    tempo.onChange = [this](int value) { changeSpeed(setTempo(Tempo::clamped(value)), tempo.heldSlider()); };
    shuffle.onChange = [this](int value) { changeSpeed(setShuffle(Shuffle::clamped(value)), shuffle.heldSlider()); };
    velocity.onChange = [this](int value) {
        if (workspace.isDragging())
            velocity.show(workspace.velocity().value());
        else
            workspace.setVelocity(Velocity::clamped(value), velocity.heldSlider());
    };
    velocity.onTakeBack = [this](int valueBefore) {
        if (!workspace.isDragging())
            workspace.takeBackVelocity(Velocity::clamped(valueBefore), velocity.heldSlider());
    };
    for (auto* number : {&tempo, &shuffle, &velocity}) {
        number->onLetGo = [this, number] { workspace.letGoOfSlider(number); };
        addAndMakeVisible(number);
    }
}

void ControlsArea::changeSpeed(const Command& command, HeldSlider slider)
{
    if (workspace.refusesWhileArmed())
        refresh(); // The slider shows again what the song has.
    else
        workspace.change(command, slider);
}

void ControlsArea::connectBack()
{
    automation.setLitColours(&look::Skin::automation, &look::Skin::textOnAutomation);
    connectEdit(automation, [this] {
        if (workspace.isGridCovered()) {
            context.panels.showMixerBoard(false);
            workspace.showSide(PatternSide::automation);
            return;
        }
        const bool showsNotes = workspace.side() == PatternSide::notes;
        workspace.showSide(showsNotes ? PatternSide::automation : PatternSide::notes);
    });
    addChildComponent(arm);
}

void ControlsArea::connectNoteTools()
{
    connectEdit(glide, [this] {
        if (const auto isGliding = workspace.glideAtCursor())
            workspace.setGlideAtCursor(!*isGliding);
    });
    connectEdit(cut, [this] { workspace.cut(); });
    connectEdit(copy, [this] { workspace.copy(); });
    connectEdit(paste, [this] { workspace.paste(); });
    wrap.onClick = unlessDragging(workspace, [this] { workspace.togglePasteWrap(); });
    connectEdit(selectTrack, [this] { workspace.selectTrack(); });
    connectEdit(selectAll, [this] { workspace.selectAll(); });
    for (const auto& [button, letter] : {std::pair{&cut, "X"}, {&copy, "C"}, {&paste, "V"}, {&selectAll, "A"}})
        button->keyNow = [key = withCommandKey(letter)] { return key; };
    connect(dragAction, [this] {
        workspace.setDragAction(workspace.dragAction() == DragAction::move ? DragAction::copy : DragAction::move);
    });
}

void ControlsArea::connectOptions()
{
    options.setOn(false);
    connect(options, [this] {
        if (context.panels.isDrawerOpen())
            context.panels.closeDrawer();
        else
            context.panels.openDrawer(options, std::make_unique<OptionsArea>(context));
    });
}

void ControlsArea::setPatternTarget(bool patterns)
{
    patternTarget = patterns;
    velocity.setVisible(!patterns && workspace.side() == PatternSide::notes);
    for (auto* button : {&cut, &selectTrack, &selectAll})
        button->setVisible(!patterns);
    refreshClipboardVisibility();
}

void ControlsArea::refreshClipboardVisibility()
{
    const bool showPaste = !patternTarget && workspace.canPaste();
    copy.setVisible(!patternTarget && workspace.isAnythingSelected());
    paste.setVisible(showPaste);
    wrap.setVisible(showPaste && workspace.side() == PatternSide::notes);
}

void ControlsArea::refresh()
{
    const Song& song = context.editor.song();
    tempo.show(song.tempo.value());
    slower.setEnabled(song.tempo > Tempo(Tempo::lowest));
    faster.setEnabled(song.tempo < Tempo(Tempo::highest));
    shuffle.show(song.shuffle.value());
    velocity.show(workspace.velocity().value());
    refreshDragAction();

    const bool canEdit = workspace.canEditNotes();
    const bool canSelect = canEdit && !workspace.cursorFollows();
    const bool showsNotes = workspace.side() == PatternSide::notes;
    const auto isGliding = canSelect ? workspace.glideAtCursor() : std::nullopt;
    automation.setOn(!showsNotes && !workspace.isGridCovered());
    automation.setEnabled(!workspace.isHalfDone());
    velocity.setVisible(showsNotes && !patternTarget);
    velocity.setEnabled(canEdit);
    arm.setVisible(!showsNotes);
    arm.refresh();
    glide.setEnabled(isGliding.has_value());
    glide.setOn(isGliding.value_or(false));

    const auto neededFirst = neededToReachNotes(workspace);
    velocity.setNeededFirst(neededFirst);
    for (auto* button : {&glide, &cut, &copy, &paste, &wrap, &selectTrack, &selectAll})
        button->setNeededFirst(neededFirst);

    refreshClipboardVisibility();
    paste.setEnabled(canEdit && workspace.canPaste());
    wrap.setOn(workspace.wrapsPaste());
    wrap.setEnabled(canEdit);
    for (auto* button : {&cut, &copy, &selectTrack, &selectAll})
        button->setEnabled(canSelect);
}

/// What a hand has begun here was meant for the song that was in view before.
void ControlsArea::letGoOfSong()
{
    for (auto* number : {&tempo, &shuffle, &velocity})
        number->forgetInput();
    for (auto* button : {&slower, &faster})
        button->endPress();
}

/// Velocity is the one of another note now, so what the wheel does there is a step of its own.
void ControlsArea::showOtherNote()
{
    velocity.endRunOfWheel();
    refresh();
}

void ControlsArea::refreshDragAction()
{
    if (workspace.dragAction() == DragAction::move)
        dragAction.change(Icon::dragMoves, "Drag: Move", "Dragging moves notes and patterns",
                          "Press to make dragging copy them");
    else
        dragAction.change(Icon::dragCopies, "Drag: Copy", "Dragging copies notes and patterns",
                          "Press to make dragging move them");
}

void ControlsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void ControlsArea::placeFooter(FooterButtons buttons, juce::Rectangle<int> views)
{
    for (auto* button : {&buttons.select, &buttons.rotateLeft, &buttons.rotateRight, &buttons.metronome,
                         &buttons.halfSpeed, &buttons.reverse}) {
        button->setMargins({});
        addAndMakeVisible(button);
    }
    auto row = getLocalBounds().withY(4).withHeight(look::size::touchTarget);
    auto tools = row.withRight(views.getX()).withTrimmedLeft(2);
    const auto place = [&tools](juce::Component& part, int width) {
        part.setBounds(tools.removeFromLeft(width));
        tools.removeFromLeft(2);
    };
    selectAll.setMargins({});
    place(selectAll, 38);
    place(selectTrack, 40);
    place(buttons.select, 40);
    place(buttons.rotateLeft, 40);
    place(buttons.rotateRight, 40);
    place(dragAction, 48);
    place(glide, 40);
    place(velocity, 90);
    arm.setBounds(velocity.getBounds());
    place(buttons.metronome, 42);
    place(buttons.halfSpeed, 42);
    place(buttons.reverse, 48);
    place(options, 40);

    auto numbers = tools.expanded(0, 2).withTrimmedRight(4);
    auto steps = numbers.removeFromLeft(25);
    slower.setButtonText({});
    faster.setButtonText({});
    faster.setBounds(steps.removeFromTop(23));
    slower.setBounds(steps.removeFromBottom(23));
    tempo.setBounds(numbers.removeFromTop(24));
    shuffle.setBounds(numbers);

    // With stacked controls, JUCE's top-to-bottom order jumps to Tempo before Select.
    int order = 1;
    for (auto* part : std::initializer_list<juce::Component*>{
             &selectAll, &selectTrack, &buttons.select, &buttons.rotateLeft, &buttons.rotateRight, &dragAction, &glide,
             &velocity, &arm, &buttons.metronome, &buttons.halfSpeed, &buttons.reverse, &options,
             &slower, &faster, &tempo, &shuffle})
        part->setExplicitFocusOrder(order++);
}

void ControlsArea::resized()
{
    if (copy.getParentComponent() != this)
        return; // PageView places the shared controls in a single row.
    constexpr int button = 60, tool = 56;
    constexpr int inBlock = 72; // For the word Automation. Slower and Faster are as wide as the two above them.
    constexpr int number = NumberControl::numberWidth + 115; // So all three sliders are equally long.
    auto area = getLocalBounds().reduced(look::size::gap, 6);
    mixer.setBounds(area.removeFromRight(93)); // As tall as both rows.
    const auto top = area.removeFromTop(look::size::touchTarget);
    const auto bottom = area.removeFromBottom(look::size::touchTarget);

    constexpr int numbers = 281, block = 468, lastNumbers = 624; // Where these begin in both rows.
    constexpr int selection = 72; // The drag switch ends above the right edge of Options.
    placeRow(top, {{selection, {{&selectTrack, tool}, {&selectAll, tool}}}});
    placeRow(top, {{selection + 2 * (tool + 4), {{&dragAction, 77}}},
                   {numbers, {{&velocity, number}}},
                   {block, {{&glide, inBlock}, {&automation, inBlock}}}});
    placeRow(bottom, {{KeysField::width + tool + 4, {{&copy, tool}, {&paste, tool}}}});
    placeRow(bottom, {{KeysField::width, {{&cut, tool}}},
                      {KeysField::width + 3 * (tool + 4), {{&options, button}}},
                      {numbers, {{&shuffle, number}}},
                      {block, {{&slower, inBlock}, {&faster, inBlock}}},
                      {lastNumbers, {{&tempo, number}}}});
    arm.setBounds(velocity.getBounds());
    keysField.setBounds(bottom.withX(0).withWidth(KeysField::width));
}

} // namespace iconsequence
