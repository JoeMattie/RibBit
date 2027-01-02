#include "ControlsArea.h"
#include "../options/OptionsArea.h"

#include <numeric>
#include <vector>

namespace iconsequence {

namespace {

constexpr int playbackWidth = 204;
constexpr int playbackGap = 11;

juce::String offsetText(int index)
{
    const int parts = NoteOffset::choices[static_cast<size_t>(index)];
    if (parts == 0)
        return "0";
    const int divisor = std::gcd(parts, 24);
    return juce::String(parts / divisor) + "/" + juce::String(24 / divisor);
}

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
      offset("Offset", "Delay the note by a fraction of its step",
             {0, static_cast<int>(NoteOffset::choices.size()) - 1, 0}, offsetText),
      mixer(contextToUse)
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectNumbers();
    connectBack();
    connectNoteTools();
    connectOptions();
    addAndMakeVisible(mixer);

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

ControlsArea::~ControlsArea()
{
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
    for (auto* number : {&tempo, &shuffle, &velocity, &offset})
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
    offset.onChange = [this](int index) {
        if (!workspace.isDragging())
            workspace.setOffset(NoteOffset{NoteOffset::choices[static_cast<size_t>(index)]}, offset.heldSlider());
        refresh();
    };
    offset.onTakeBack = [this](int) {
        workspace.takeBackSlider(offset.heldSlider());
        refresh();
    };
    for (auto* number : {&tempo, &shuffle, &velocity, &offset}) {
        number->onLetGo = [this, number] { workspace.letGoOfSlider(number); };
        addChildComponent(number);
        number->setVisible(number != &offset);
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
        if (workspace.isGridCovered() && !mixer.showsRack()) {
            context.panels.showMixerLayout(MixerLayout::faders);
            return;
        }
        const bool showsNotes = workspace.side() == PatternSide::notes;
        workspace.showSide(showsNotes ? PatternSide::automation : PatternSide::notes);
    });
    write.setLitColours(&look::Skin::armed, &look::Skin::text);
    write.onClick = [this] { workspace.setWriting(!workspace.isWriting()); };
    addChildComponent(write);
}

void ControlsArea::connectNoteTools()
{
    connectEdit(setInstrument, [this] { workspace.setInstrumentOfNotes(); });
    connectEdit(glide, [this] {
        if (const auto isGliding = workspace.glideAtCursor())
            workspace.setGlideAtCursor(!*isGliding);
    });
    connectEdit(cut, [this] { workspace.cut(); });
    connectEdit(copy, [this] { workspace.copy(); });
    connectEdit(paste, [this] { workspace.paste(); });
    wrap.onClick = unlessDragging(workspace, [this] { workspace.togglePasteWrap(); });
    connectEdit(selectAll, [this] { workspace.selectAll(); });
    for (const auto& [button, letter] : {std::pair{&cut, "X"}, {&copy, "C"}, {&paste, "V"}, {&selectAll, "A"}})
        button->keyNow = [key = withCommandKey(letter)] { return key; };
    connect(dragAction, [this] {
        workspace.setDragAction(workspace.dragAction() == DragAction::move ? DragAction::copy : DragAction::move);
    });
}

void ControlsArea::connectOptions()
{
    options.setToggleable(true);
    options.setTitle("Options");
    options.setMouseClickGrabsKeyboardFocus(false);
    addAndMakeVisible(options);
    options.setTooltip("Shows the switches for editing and for the playhead, Settings and About");
    options.onClick = [this] {
        if (context.panels.isDrawerOpen())
            context.panels.closeDrawer();
        else
            context.panels.openDrawer(options, std::make_unique<OptionsArea>(context));
    };
}

void ControlsArea::setPatternTarget(bool patterns)
{
    patternTarget = patterns;
    layoutFooter();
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
    automation.setOn(!showsNotes);
    automation.setEnabled(!workspace.isHalfDone());
    const bool selected = workspace.isNoteSelected();
    velocity.setEnabled(canEdit && (footer.empty() || selected));
    const auto note = workspace.noteForOffset();
    const auto& choices = NoteOffset::choices;
    const auto parts = note ? note->offset.parts() : 0;
    offset.show(static_cast<int>(std::ranges::find(choices, parts) - choices.begin()));
    offset.setEnabled(canSelect && note.has_value());
    write.setOn(workspace.isWriting());
    write.setEnabled(showsNotes || !workspace.isHalfDone());
    if (showsNotes)
        write.setWords("Write notes", "The keys put notes at the cursor. Off: they only play");
    else
        write.setWords("Write automation controls",
                       "Record control changes on the selected track at the cursor. With Follow on during playback, "
                       "record at the playhead instead");
    setInstrument.setEnabled(selected && !workspace.isHalfDone() && !song.trackLock);
    setInstrument.setTooltip(song.trackLock
                                 ? "Instrument Track Lock Mode is on, so a note has the instrument of its track"
                             : selected ? "Gives the selected notes this instrument"
                                        : "Select a note first, to give it this instrument");
    glide.setEnabled(isGliding.has_value());
    glide.setOn(isGliding.value_or(false));

    const auto neededFirst = neededToReachNotes(workspace);
    velocity.setNeededFirst(neededFirst);
    offset.setNeededFirst(neededFirst);
    for (auto* button : {&glide, &cut, &copy, &paste, &wrap, &selectAll})
        button->setNeededFirst(neededFirst);

    paste.setEnabled(canEdit && workspace.canPaste());
    wrap.setOn(workspace.wrapsPaste());
    wrap.setEnabled(footer.empty() ? canEdit : showsNotes && paste.isEnabled());
    newAutomation.setEnabled(canEdit && !showsNotes &&
                             std::holds_alternative<Empty>(workspace.shownContents(workspace.cursor())));
    const bool canCopy = canSelect && (footer.empty() || workspace.isAnythingSelected());
    cut.setEnabled(canCopy);
    copy.setEnabled(canCopy);
    selectAll.setEnabled(canSelect);
    if (footer.empty()) {
        velocity.setVisible(showsNotes);
        write.setVisible(!showsNotes);
        copy.setVisible(workspace.isAnythingSelected());
        paste.setVisible(workspace.canPaste());
        wrap.setVisible(workspace.canPaste() && showsNotes);
    } else {
        automation.setVisible(true);
        write.setVisible(true);
        layoutFooter();
    }
}

/// What a hand has begun here was meant for the song that was in view before.
void ControlsArea::letGoOfSong()
{
    for (auto* number : {&tempo, &shuffle, &velocity, &offset})
        number->forgetInput();
    for (auto* button : {&slower, &faster})
        button->endPress();
}

/// Velocity is the one of another note now, so what the wheel does there is a step of its own.
void ControlsArea::showOtherNote()
{
    velocity.endRunOfWheel();
    offset.endRunOfWheel();
    refresh();
}

void ControlsArea::refreshDragAction()
{
    if (workspace.dragAction() == DragAction::move)
        dragAction.change(Icon::dragMoves, footer.empty() ? "Drag: Move" : "Move", "Dragging moves notes and patterns",
                          "Press to make dragging copy them");
    else
        dragAction.change(Icon::dragCopies, footer.empty() ? "Drag: Copy" : "Copy", "Dragging copies notes and patterns",
                          "Press to make dragging move them");
}

void ControlsArea::paint(juce::Graphics& g)
{
    auto panel = getLocalBounds();
    if (!footer.empty())
        panel.removeFromRight(playbackWidth + playbackGap);
    look::drawPanel(g, panel);
}

void ControlsArea::placeFooter(FooterButtons buttons, PatternButtons patterns, std::function<void()> refreshHotkeys)
{
    addChildComponent(mixer.graph);
    connectEdit(newAutomation, [this] { workspace.putAutomationNote(workspace.cursor()); });
    connect(edit, [this, refreshHotkeys = std::move(refreshHotkeys)] {
        edit.setOn(!edit.getToggleState());
        layoutFooter();
        refreshHotkeys();
    });
    edit.setOn(false);
    for (auto* button : {&buttons.toStart, &buttons.clear, &buttons.clone, &buttons.repeat, &wrap,
                         &buttons.select, &buttons.rotate, &buttons.halfSpeed, &buttons.reverse})
        addAndMakeVisible(button);

    buttons.repeat.setButtonText("Repeat");
    slower.setVisible(false);
    faster.setVisible(false);
    using enum Show;
    footer = {
        //                         Notes      Automation  Patterns
        {&buttons.toStart,         always,    always,     always},
        {&buttons.clear,           always,    always,     never},
        {&patterns.addNew,         never,     never,      always},
        {&patterns.clone,          never,     never,      clone},
        {&patterns.repeat,         never,     never,      clone},
        {&patterns.copy,           never,     never,      clipboard},
        {&patterns.pasteClones,    never,     never,      clipboard},
        {&patterns.pasteRepeats,   never,     never,      clipboard},
        {&edit,                    always,    always,     always},
        {&patterns.remove,         never,     never,      always},
        {&buttons.clone,           clone,     clone,      never},
        {&buttons.repeat,          clone,     clone,      never},
        {&cut,                     clipboard, clipboard,  never},
        {&copy,                    clipboard, clipboard,  never},
        {&paste,                   clipboard, clipboard,  never},
        {&wrap,                    clipboard, never,      never},
        {&newAutomation,           never,     always,     never},
        {&mixer.graph,             never,     always,     never},
        {&selectAll,               always,    always,     never},
        {&buttons.select,          always,    always,     always},
        {&buttons.rotate,          always,    always,     always},
        {&dragAction,              always,    always,     always},
        {&glide,                   always,    always,     always},
        {&velocity,                always,    never,      never},
        {&offset,                  always,    never,      never},
        {&tempo,                   always,    always,     always},
        {&shuffle,                 always,    always,     always},
        {&buttons.halfSpeed,       always,    always,     always},
        {&buttons.reverse,         always,    always,     always},
    };
    int order = 1;
    for (const auto& command : footer) {
        command.part->setExplicitFocusOrder(order++);
        if (auto* button = dynamic_cast<ToolButton*>(command.part)) {
            button->setMargins({});
            button->keyNow = [button, key = button->keyNow] { return button->isEnabled() ? key() : juce::String{}; };
        }
    }
    refresh();
}

void ControlsArea::layoutFooter()
{
    if (footer.empty())
        return;
    const auto mode = edit.getToggleState() ? Show::clipboard : Show::clone;
    std::vector<juce::Component*> commands;
    for (const auto& command : footer) {
        const auto show = patternTarget ? command.patterns
                          : workspace.side() == PatternSide::notes ? command.notes : command.automation;
        const bool visible = show == Show::always || show == mode;
        command.part->setVisible(visible);
        if (visible)
            commands.push_back(command.part);
    }
    auto area = getLocalBounds().withHeight(look::size::touchTarget + 4);
    row.setPlaybackArea(area.removeFromRight(playbackWidth));
    area.removeFromRight(playbackGap);
    row.place(area.withTrimmedTop(4), std::move(commands));
}

void ControlsArea::resized()
{
    if (automation.getParentComponent() != this)
        return layoutFooter();
    constexpr int button = 60, tool = 56;
    constexpr int inBlock = 72; // For the word Automation. Slower and Faster are as wide as the two above them.
    constexpr int number = NumberControl::numberWidth + 115; // So all three sliders are equally long.
    auto area = getLocalBounds().reduced(look::size::gap, 6);
    mixer.setBounds(area.removeFromRight(93)); // As tall as both rows.
    const auto top = area.removeFromTop(look::size::touchTarget);
    const auto bottom = area.removeFromBottom(look::size::touchTarget);

    constexpr int numbers = 281, block = 468, lastNumbers = 624; // Where these begin in both rows.
    constexpr int selection = 72; // The drag switch ends above the right edge of Options.
    placeRow(top, {{look::size::gap, {{&setInstrument, button}}}, {selection, {{&selectAll, tool}}}});
    placeRow(top, {{selection + 2 * (tool + 4), {{&dragAction, 77}}},
                   {numbers, {{&velocity, number}}},
                   {block, {{&glide, inBlock}, {&automation, inBlock}}}});
    placeRow(bottom, {{look::size::gap, {{&cut, tool}, {&copy, tool}, {&paste, tool}}},
                      {dragAction.getRight() - button, {{&options, button}}},
                      {numbers, {{&shuffle, number}}},
                      {block, {{&slower, inBlock}, {&faster, inBlock}}},
                      {lastNumbers, {{&tempo, number}}}});
    write.setBounds(velocity.getBounds());
}

} // namespace iconsequence
