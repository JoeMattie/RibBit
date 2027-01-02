#include "SongsArea.h"

#include "core/playback/SongNames.h"

namespace iconsequence {

namespace {
constexpr int buttonsWidth = 305;
constexpr int gapBetweenPanels = 5;
constexpr int millisecondsUntilTheSoundsRest = 150;
constexpr double chipPortionMilliseconds = 8.5; // To work them out. With showing them it is about 10.
constexpr int chipPortionsPerSecond = 60;

juce::String namesOf(const PlaceRange& range, const juce::String& between)
{
    return juce::String(range.first + 1) + between + juce::String(range.last + 1);
}

Command paintRepeats(OrderSlot from, int lastPlace)
{
    return {"Repeat pattern", from.place, [=](Song& song) -> Status {
                const int direction = lastPlace > from.place ? 1 : -1;
                for (int place = from.place; place != lastPlace;) {
                    place += direction;
                    const auto copy = copyPatternTo(from, {place, from.row}, CopyOfPattern::withSameNumber);
                    if (const auto result = copy.change(song); !result)
                        return result;
                }
                return Done{};
            }};
}
} // namespace

SongsArea::SongsArea(AppContext& contextToUse) : context(contextToUse), workspace(contextToUse.workspace)
{
    setTitle("Songs");
    setFocusContainerType(FocusContainerType::focusContainer);

    // The places that the strip names mean something only as long as the song has not changed.
    const auto whenTappable = [this](auto action) {
        return [this, action](auto... places) {
            if (canTapStrip())
                action(places...);
            refresh();
        };
    };
    const auto whenUsable = [this](auto action) {
        return [this, action](auto... places) {
            bool isChanged = false;
            arrange([&] { isChanged = canUseStrip() && action(places...); });
            return isChanged;
        };
    };
    strip.onTapNumber = whenTappable([this](int place) { tap(place, std::nullopt); });
    strip.onTapSlot = whenTappable([this](OrderSlot slot) { tap(slot.place, slot.row); });
    strip.onDoubleClickEmpty = whenTappable([this](OrderSlot slot) { doubleClickEmpty(slot); });
    strip.onMoveColumn = whenUsable([this](int from, int to) { return arranger.moveColumn(from, to); });
    strip.onCopyColumns = whenUsable([this](PlaceRange from, int place, CopyOfPattern kind) {
        return arranger.copyColumns(from, place, kind);
    });
    strip.canCopyColumns = [this](PlaceRange from, int place, CopyOfPattern kind) {
        return canUseStrip() && arranger.canCopyColumns(from, place, kind);
    };
    strip.onTurnWheel = [this](int columns) {
        if (!canUseStrip())
            return false; // What waits in the grid of notes would end by accident.
        const int last = static_cast<int>(context.editor.song().order.size()) - 1;
        const int place = std::clamp(workspace.shownPlace() + columns, 0, last);
        if (place != workspace.shownPlace())
            workspace.turnTo(place);
        else
            workspace.keepTurning();
        return true;
    };
    strip.onWheelPattern = whenUsable([this](OrderSlot slot, PatternId pattern) {
        return workspace.change(setInOrder(slot, pattern), &strip);
    });
    strip.onEndPatternTurn = [this] { workspace.letGoOfSlider(&strip); };
    strip.onSelectGroup = whenTappable([this](PlaceRange places) { selectGroup(places); });
    strip.onDropPattern = whenUsable([this](OrderSlot from, songs::DropTarget to, std::optional<CopyOfPattern> copies) {
        return arranger.dropPattern(from, to, copies);
    });
    strip.onPaintRepeats = whenUsable([this](OrderSlot from, int lastPlace) {
        return workspace.change(paintRepeats(from, lastPlace));
    });
    strip.previewRepeats = [this](const BoxRepeats& repeats) { return arranger.previewRepeats(repeats); };
    strip.onRotate = whenUsable([this](const std::vector<Column>& order) { return arranger.rotate(order); });
    strip.onRepeatBox = whenUsable([this](const BoxRepeats& repeats) { return arranger.repeatBox(repeats); });
    strip.onEraseStroke = whenUsable([this](const EraseStroke& stroke) { return arranger.eraseStroke(stroke); });
    strip.onEraseRow = whenUsable([this](const songs::PatternBlock& row) { return arranger.eraseRow(row); });
    strip.onChangeNumber = whenUsable([this](OrderSlot slot, PatternId pattern) {
        return arranger.changeNumber(slot, pattern);
    });
    strip.onSelectCells = whenTappable([this](const CellSelection& cells, bool requirePattern) {
        selectCells(cells, requirePattern);
    });
    strip.onEndBlock = whenTappable([this] {
        if (workspace.openPatternSelection())
            workspace.cancelHalfDone();
        arranger.selectBlock(std::nullopt);
    });
    strip.onDropBlock = whenUsable(
        [this](const songs::PatternBlock& from, const songs::DropTarget& to, std::optional<CopyOfPattern> copies) {
            return arranger.dropBlock(from, to, copies);
        });
    strip.canDropBlock = [this](const songs::PatternBlock& from, const songs::DropTarget& to,
                                std::optional<CopyOfPattern> copies) {
        return canUseStrip() && arranger.canDropBlock(from, to, copies);
    };
    strip.canDropPattern = [this](OrderSlot from, const songs::DropTarget& to, std::optional<CopyOfPattern> copies) {
        return canUseStrip() && arranger.canDropPattern(from, to, copies);
    };
    strip.onEditClick = [this](OrderSlot slot, std::optional<OrderSlot> selected, std::optional<CopyOfPattern> kind) {
        auto done = songs::RightClicked::nothing;
        arrange([&] {
            if (!canUseStrip())
                return;
            if (kind)
                done = arranger.copyAt(slot, selected, *kind);
            else {
                arranger.selectBlock(std::nullopt);
                done = arranger.takeOutOrCopyInto(slot, selected);
            }
        });
        return done;
    };
    strip.onScroll = [this] { refreshScrolling(); };
    strip.gradientOf = [this](PatternId pattern) { return pictures.of(pattern); };
    strip.metalOf = [this](PatternId pattern) { return pictures.metalOf(pattern); };
    strip.glassOf = [this](PatternId pattern) { return pictures.glassOf(pattern); };
    addAndMakeVisible(strip);

    connect(addNew, Action::addNew);
    connect(clone, Action::clone);
    connect(repeat, Action::repeat);
    connect(remove, Action::remove);
    remove.onClick = [this] {
        if (!remove.isPressedAgain() || !arranger.hasTakenOutCopy()) // Else its source would go by accident.
            perform(Action::remove);
    };
    connectArrow(numberDown, Action::numberDown, heldForNumberDown);
    connectArrow(numberUp, Action::numberUp, heldForNumberUp);

    back.onClick = [this] { strip.turnPage(-1); };
    forward.onClick = [this] { strip.turnPage(1); };
    for (auto* button : {&back, &forward}) {
        button->setRepeatSpeed(400, 200);
        addAndMakeVisible(button);
    }

    connect(copy, Action::copyGroup);
    connect(pasteClones, Action::pasteClones);
    connect(pasteRepeats, Action::pasteRepeats);
    group.onClick = [this] { pressGroup(); };
    group.setToggleable(true);
    addAndMakeVisible(group);
    for (auto* button : {&group, &copy, &pasteClones, &pasteRepeats})
        look::setSmallWords(*button);

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    context.desk.changes.addChangeListener(this);
    refresh();
}

SongsArea::~SongsArea()
{
    soundsRest.stopTimer();
    chipsTimer.stopTimer();
    context.desk.changes.removeChangeListener(this);
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
    workspace.letGoOfSlider(&strip);
}

void SongsArea::connect(SongButton& button, Action action)
{
    button.onClick = [this, action] { perform(action); };
    button.onRefusedTap = [this](const juce::String& reason) { workspace.say(reason); };
    actionButtons.emplace_back(action, &button);
    addAndMakeVisible(button);
}

// Held down, an arrow goes through the numbers. One press changes only the slot that was selected when it began, and
// is one step to undo.
void SongsArea::connectArrow(SongButton& arrow, Action action, std::optional<Selected>& toChange)
{
    connect(arrow, action);
    arrow.setTriggeredOnMouseDown(true);
    arrow.setRepeatSpeed(400, 120);
    arrow.onPress = [this, &arrow, &toChange] {
        workspace.letGoOfSlider(&arrow); // Return can come while the mouse still holds the arrow.
        toChange = selectedNow();
    };
    arrow.onClick = [this, action, &arrow, &toChange] {
        if (toChange == selectedNow())
            perform(action, &arrow);
    };
    arrow.onRelease = [this, &arrow, &toChange] {
        workspace.letGoOfSlider(&arrow);
        toChange.reset();
    };
}

void SongsArea::perform(Action action, HeldSlider heldButton)
{
    const auto boxBefore = arranger.block();
    arrange([&] {
        if (!workspace.isDragging()) // While a finger holds the grid, a second one must not change what it holds.
            arranger.perform(action, heldButton);
    });
    if (const auto box = arranger.block(); box && box != boxBefore)
        strip.showCopy(box->places.last);
}

void SongsArea::pressGroup()
{
    arranger.selectBlock(std::nullopt);
    isChoosingGroup = !isChoosingGroup && !workspace.group();
    chosenFirst.reset();
    workspace.setGroup(std::nullopt);
    refresh();
}

void SongsArea::pressSelect()
{
    if (const auto* box = workspace.openPatternSelection()) {
        const auto block = songs::blockBetween(box->from, box->to);
        selectCells(CellSelection{songs::cellBox(block)}, true);
        refresh();
    } else if (canUseStrip()) {
        workspace.beginPatternSelection();
    }
}

void SongsArea::moveSelector(SlotDistance distance)
{
    if (workspace.openPatternSelection())
        return workspace.moveSecondCorner(distance);
    if (!canUseStrip())
        return;
    const int place = workspace.shownPlace() + distance.steps;
    if (place < 0 || place >= static_cast<int>(context.editor.song().order.size()))
        return;
    auto row = workspace.selectedRow();
    if (distance.tracks != 0)
        row = std::clamp(row.value_or(distance.tracks > 0 ? -1 : rowCount) + distance.tracks, 0, rowCount - 1);
    const juce::ScopedValueSetter<bool> duringTap{tappingSlot, true};
    arranger.selectBlock(std::nullopt);
    workspace.selectByTap(place, row);
    refresh();
}

void SongsArea::tap(int place, std::optional<int> row)
{
    arranger.selectBlock(std::nullopt);
    didTapChooseGroup = isChoosingGroup;
    if (place >= static_cast<int>(context.editor.song().order.size()))
        return; // Behind the last column. Or a screen reader names a column that has just gone.
    if (!isChoosingGroup) {
        if (workspace.openPatternSelection())
            workspace.cancelHalfDone();
        const juce::ScopedValueSetter<bool> duringTap{tappingSlot, row.has_value()};
        const auto& column = context.editor.song().order[static_cast<size_t>(place)];
        if (!row)
            workspace.goToPlace(place);
        else if (column.at(*row))
            workspace.goToSlot({place, *row});
        else
            workspace.selectByTap(place, row); // There is nothing to hear in it, so what plays goes on.
    } else if (const auto first = firstOfNewGroup()) {
        selectGroup({std::min(*first, place), std::max(*first, place)});
    } else {
        workspace.cancelHalfDone();
        chosenFirst = context.editor.song().order[static_cast<size_t>(place)].identity;
    }
}

// Both clicks only choose columns while GROUP asks for them, also when the first one was the answer.
void SongsArea::doubleClickEmpty(OrderSlot slot)
{
    if (isChoosingGroup || didTapChooseGroup)
        tap(slot.place, slot.row);
    else if (canUseStrip())
        arranger.addPatternIn(slot);
}

// It takes the place of a group. What is on screen stays, and so does what plays.
void SongsArea::selectCells(const CellSelection& cells, bool requirePattern)
{
    isChoosingGroup = false;
    chosenFirst.reset();
    workspace.setGroup(std::nullopt);
    if (requirePattern && songs::patternsIn(context.editor.song().order, songs::patternBlock(cells.bounds())).empty())
        arranger.selectBlock(std::nullopt);
    else
        arranger.selectCells(cells);
}

void SongsArea::selectGroup(PlaceRange places)
{
    arranger.selectBlock(std::nullopt);
    isChoosingGroup = false;
    chosenFirst.reset();
    workspace.setGroup(std::nullopt); // Or DELETE would go on with what was chosen beside an older group.
    workspace.setGroup(places);
}

// It can have been taken out of the song since.
std::optional<int> SongsArea::firstOfNewGroup() const
{
    return chosenFirst ? findPlace(context.editor.song().order, *chosenFirst) : std::nullopt;
}

// The strip hears about a change to the song a moment later. Until then, its places can mean other columns.
bool SongsArea::canTapStrip() const
{
    const auto& order = context.editor.song().order;
    return (!workspace.isGridHeld() || workspace.isHalfDone()) && strip.order() == order &&
           areSamePlaces(strip.order(), order);
}

// What changes the song waits for Clone and Select, but a tap does not: another column ends them.
bool SongsArea::canUseStrip() const
{
    return canTapStrip() && !workspace.isHalfDone();
}

SongsArea::Selected SongsArea::selectedNow() const
{
    return {workspace.shownColumn().identity, workspace.selectedRow()};
}

// What a hand has begun here was meant for the song that was in view before.
void SongsArea::letGoOfSong()
{
    for (auto* arrow : {&back, &forward, &numberDown, &numberUp})
        arrow->endPress();
}

// When it led back to what plays, the strip is there already, or the person has scrolled away from it.
void SongsArea::historyLedHere(bool hasArranged)
{
    hasHistoryArranged = hasHistoryArranged || hasArranged;
    const bool isTakenBack = workspace.copyStep() == CopyStep::takeBack;
    if (std::exchange(isStripWaiting, false) || isTakenBack)
        showInStrip(); // It has to hear of a copy that is taken back now, also when nothing else is selected.
    if (isTakenBack)
        return;
    if (workspace.playhead().place != workspace.shownPlace())
        strip.showAtStop(workspace.shownColumn().identity);
    else if (workspace.copyStep() == CopyStep::place)
        strip.showCopy(workspace.shownPlace());
}

void SongsArea::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &context.desk.changes) // The song that a copied group is from can have closed out of view.
        return refreshButtons();
    arranger.songChanged();
    refresh();
}

// The strip hears only of the end. On the way, the song has changed already and the green frame still has its old
// number, where another column can stand by then.
void SongsArea::arrange(const std::function<void()>& change)
{
    const juce::ScopedValueSetter<std::optional<Column>> untilTheEnd{columnBefore, workspace.shownColumn()};
    change();
    refreshButtons();
    showInStrip();
}

void SongsArea::refresh()
{
    refreshButtons();
    refreshStrip();
}

void SongsArea::refreshButtons()
{
    const bool couldRaise = numberUp.isEnabled();
    const bool couldLower = numberDown.isEnabled();
    explainButtons();
    refreshGroupButtons();
    const juce::String finishFirst = workspace.openPatternSelection() ? "Finish Select in the Pattern Grid first."
                                                                    : "Finish Clone or Select in the Note Grid first.";
    for (const auto& [action, button] : actionButtons)
        button->allowUnless(workspace.isHalfDone() ? finishFirst : arranger.whyNot(action));
    const auto cells = arranger.selectedCells();
    const bool couldRotate = std::exchange(rotationAvailable, cells && cells->activeBox().getWidth() > 1);
    if (onShelfButtonsChanged &&
        (couldRaise != numberUp.isEnabled() || couldLower != numberDown.isEnabled() || couldRotate != rotationAvailable))
        onShelfButtonsChanged();
}

void SongsArea::explainButtons()
{
    const auto slot = workspace.selectedSlot();
    if (!slot) {
        addNew.explain("Adds a column after this one, with an empty pattern in each row.");
        clone.explain("Adds a copy of this column after it. Edits to one leave the other alone.");
        repeat.explain("Plays the patterns of this column once more after it. An edit changes both.");
        remove.explain("Takes this column out of the song. The patterns keep their notes.");
        return;
    }
    const auto pattern = workspace.shownColumn().at(slot->row);
    addNew.explain(pattern ? "Adds an empty pattern after this one." : "Puts an empty pattern here.");
    clone.explain("Adds a copy of this pattern after it. Edits to one leave the other alone.");
    repeat.explain("Plays this pattern once more after it. An edit changes both.");
    remove.explain("Takes this pattern out of the song here. It keeps its notes.");
    if (!pattern)
        return;
    const auto playInstead = [&](SongButton& arrow, int number) {
        arrow.explain("Plays pattern " + songs::patternName(number) + " here instead.");
    };
    playInstead(numberDown, shownNumber(*pattern) - 1);
    playInstead(numberUp, shownNumber(*pattern) + 1);
}

void SongsArea::refreshGroupButtons()
{
    const auto selected = workspace.group();
    copy.setTitle(!selected && !arranger.block() && !arranger.whyNot(Action::copyGroup) ? "Copy pattern notes" : "Copy group");
    copy.explain(selected ? "Remembers the columns of the group."
                          : "Copies the pattern for Paste in the Note Grid. At the top left, gaps erase too.");
    const auto toDelete = workspace.groupToDelete();
    remove.setButtonText(toDelete ? "DELETE " + namesOf(*toDelete, "-") : "DELETE");
    look::setSmallWords(remove, toDelete.has_value() || remove.getParentComponent() != this);
    if (toDelete)
        remove.explain("Takes columns " + namesOf(*toDelete, " to ") +
                       " out of the song. The patterns keep their notes.");
    if (arranger.block()) {
        if (const auto selection = arranger.selectedCells(); selection && selection->hasGaps())
            copy.explain("Remembers the selected patterns and the spaces between them.");
        remove.setButtonText("DELETE BOX");
        look::setSmallWords(remove);
        remove.explain("Takes the patterns in the box out of the song. They keep their notes.");
        clone.explain("Adds copies of the patterns in the box to its right. Edits to one leave the other alone.");
        repeat.explain("Plays the patterns in the box once more to its right. An edit changes both.");
    }

    group.setToggleState(isChoosingGroup || selected, juce::dontSendNotification);
    if (firstOfNewGroup()) {
        group.setButtonText("Tap the last");
        group.explain("Now tap the last column of the group. Press again to cancel.");
    } else if (isChoosingGroup) {
        group.setButtonText("Tap the first");
        group.explain("Now tap the first column of the group. Press again to cancel.");
    } else if (selected) {
        group.setButtonText("GROUP " + namesOf(*selected, "-"));
        group.explain("Columns " + namesOf(*selected, " to ") + " are selected. Press to end the selection.");
    } else {
        group.setButtonText("GROUP");
        group.explain("Selects several columns. Press this, then tap the first and the last one.");
    }
}

void SongsArea::refreshScrolling()
{
    const auto unlessAtEnd = [this](SongButton& button, int direction) {
        const auto reason = strip.canTurnPage(direction)
                                ? std::nullopt
                                : std::optional<juce::String>("There are no more columns this way.");
        button.allowUnless(reason);
    };
    unlessAtEnd(back, -1);
    unlessAtEnd(forward, 1);
}

void SongsArea::refreshStrip()
{
    if (workspace.isInHistory())
        isStripWaiting = true; // Until historyLedHere()
    else if (!columnBefore || workspace.copyStep() != CopyStep::none)
        showInStrip();
}

void SongsArea::showInStrip()
{
    const bool moved = haveSoundsMoved();
    tellStrip();
    if (!moved && !pictures.hasWaiting())
        chipsTimer.stopTimer();
}

void SongsArea::tellStrip()
{
    strip.show(stripState());
    hasHistoryArranged = false;
}

// Whether this column is still on screen, but no longer with these patterns.
bool SongsArea::hasOtherPatterns(const Column& before) const
{
    const auto& now = workspace.shownColumn();
    return now.identity == before.identity && now != before;
}

// Then the chips wait until the controls rest.
bool SongsArea::haveSoundsMoved()
{
    if (!pictures.show(context.editor.snapshot()))
        return false;
    chipsTimer.stopTimer();
    lastSoundChange = juce::Time::getMillisecondCounter();
    soundsRest.startTimer(millisecondsUntilTheSoundsRest);
    return true;
}

void SongsArea::soundsRestTimer()
{
    // A JUCE timer can come up to 100 ms early, because it also counts what passed before it began.
    const auto rested = static_cast<int>(juce::Time::getMillisecondCounter() - lastSoundChange);
    if (rested < millisecondsUntilTheSoundsRest) {
        soundsRest.startTimer(millisecondsUntilTheSoundsRest - rested);
        return;
    }
    soundsRest.stopTimer();
    if (!haveSoundsMoved()) {
        pictures.soundsRest();
        if (pictures.hasWaiting())
            chipsTimer.startTimerHz(chipPortionsPerSecond);
    }
    tellStrip();
}

void SongsArea::chipsTimerCallback()
{
    if (!haveSoundsMoved()) {
        double last = millisecondsNow(), longest = 0;
        const double end = last + chipPortionMilliseconds;
        const auto nextWillNotFit = [&] {
            const double now = millisecondsNow();
            longest = std::max(longest, now - last);
            last = now;
            return now + longest > end;
        };
        if (!pictures.drawWaiting(strip.patternsInView(), nextWillNotFit))
            chipsTimer.stopTimer();
    }
    tellStrip();
}

songs::StripState SongsArea::stripState() const
{
    const auto& song = context.editor.song();
    songs::StripState state{.order = song.order,
                            .shownPlace = workspace.shownPlace(),
                            .selectedRow = workspace.selectedRow(),
                            .playing = std::nullopt,
                            .group = workspace.group(),
                            .looped = workspace.loopedPlaces(),
                            .block = arranger.block(),
                            .cells = arranger.selectedCells(),
                            .staysAtSlot = workspace.staysAtSlot(),
                            .keepsPlayingSectionInView = workspace.keepsPlayingSectionInView(),
                            .copyStep = workspace.copyStep(),
                            .isArranged = hasHistoryArranged || (columnBefore && hasOtherPatterns(*columnBefore)),
                            .dragAction = workspace.dragAction()};
    if (const auto* box = workspace.openPatternSelection())
        state.openSelection = *box;
    if (const auto first = firstOfNewGroup())
        state.group = PlaceRange{*first, *first};
    if (const auto place = playingPlace()) {
        const int step = workspace.playhead().step;
        const int steps = std::max(playedStepCount(song, song.order[static_cast<size_t>(*place)]), step + 1);
        state.playing = {.place = *place, .soFar = static_cast<float>(step + 1) / static_cast<float>(steps)};
    }
    return state;
}

// The place that is heard now. Empty when nothing plays, or when what plays is no longer in the song.
std::optional<int> SongsArea::playingPlace() const
{
    return workspace.isPlaying() ? workspace.playhead().place : std::nullopt;
}

void SongsArea::lookAndFeelChanged()
{
    pictures.coloursChanged();
    refreshStrip();
}

void SongsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, stripPanel);
    if (!buttonsPanel.isEmpty())
        look::drawPanel(g, buttonsPanel);
}

void SongsArea::resized()
{
    stripPanel = getLocalBounds();
    const bool editsInFooter = addNew.getParentComponent() != this;
    if (editsInFooter) {
        for (auto* button : {&back, &forward, &numberDown, &numberUp})
            button->setVisible(false);
        strip.setBounds(stripPanel.reduced(1));
        return;
    }

    buttonsPanel = stripPanel.removeFromRight(buttonsWidth);
    stripPanel.removeFromRight(gapBetweenPanels);
    strip.setBounds(stripPanel.reduced(1));
    constexpr int columns = 4, width = 72, height = 30, gap = 3;
    const juce::Point<int> topLeft = buttonsPanel.getTopLeft().translated(4, 5);
    const std::array all{&addNew, &clone,   &repeat,     &remove, //
                         &back,   &forward, &numberDown, &numberUp, &group, &copy, &pasteClones, &pasteRepeats};
    for (int index = 0; index < static_cast<int>(all.size()); ++index)
        all[static_cast<size_t>(index)]->setBounds(topLeft.x + index % columns * (width + gap),
                                                   topLeft.y + index / columns * (height + gap), width, height);
}

} // namespace iconsequence
