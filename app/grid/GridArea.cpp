#include "GridArea.h"
#include "../look/SilentTrackText.h"
#include "../synth/AutomationText.h"
#include "GridKeys.h"
#include "core/playback/SilentTracks.h"

namespace iconsequence {

namespace {
constexpr int millisecondsUntilTheWheelRests = 1000;

SlotPosition topLeft(const SlotRect& rect)
{
    return {rect.track, rect.step};
}

void showOpenBox(grid::GridPicture& picture, const SlotRect& box)
{
    picture.selection = box;
    picture.cursor = topLeft(box);
    picture.isBoxBeingDrawn = true;
}

SlotRect shifted(SlotRect rect, SlotDistance distance)
{
    rect.track += distance.tracks;
    rect.step += distance.steps;
    return rect;
}
} // namespace

GridArea::GridArea(AppContext& context)
    : GridArea(GridContext{context.editor, context.engine, context.heard, context.songChanges, context.workspace,
                           context.toggles})
{
}

GridArea::GridArea(GridContext context)
    : editor(context.editor),
      workspace(context.workspace),
      toggles(context.toggles),
      songChanges(context.songChanges),
      shown(pictureNow()),
      line(context)
{
    setTitle("Grid");
    updateDescription();
    setWantsKeyboardFocus(true);
    setPaintingIsUnclipped(true); // The frame around a slot at the edge reaches outside the grid.
    addAndMakeVisible(line);
    workspace.addListener(this);
    toggles.addListener(this);
    songChanges.addChangeListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

GridArea::~GridArea()
{
    cancelPress();
    endWheelRun();
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    if (keySource)
        keySource->removeKeyListener(this);
    songChanges.removeChangeListener(this);
    toggles.removeListener(this);
    workspace.removeListener(this);
}

void GridArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
    grid::paintGrid(g, places, shown, grid::Pixels::under(*this, g));
}

void GridArea::paintOverChildren(juce::Graphics& g)
{
    grid::paintFramesOverLine(g, places, shown, line.coveredArea());
}

void GridArea::resized()
{
    places = grid::GridLayout{getLocalBounds()};
    line.setBounds(getLocalBounds());
    repaint();
}

void GridArea::mouseDown(const juce::MouseEvent& event)
{
    const bool otherFingerIsDown =
        (press && press->finger != event.source && press->finger.isDragging()) ||
        (cornerFinger && *cornerFinger != event.source && cornerFinger->isDragging());
    if (otherFingerIsDown || !event.mods.isAnyMouseButtonDown())
        return;
    cancelPress(); // In case the last release never arrived.
    endCarrying();
    endWheelRun();
    isWheelIgnored = false;
    const auto lastClick = std::exchange(click, std::nullopt);
    const auto button = buttonOf(event);
    cornerFinger.reset();
    const bool endsPatternSelect = workspace.openPatternSelection() && button == PressButton::left;
    if (workspace.isHalfDone() && !endsPatternSelect) {
        if (event.mods.isPopupMenu()) // The right button, and on a Mac also Ctrl with the left one.
            workspace.cancelHalfDone();
        else if (workspace.isCloning() && button == PressButton::left)
            pressWithCopy(event);
        else if (workspace.isSelecting() && button != PressButton::middle)
            beginSecondCorner(event);
        return;
    }

    if (const auto track = places.trackLabelAt(event.position)) {
        if (button != PressButton::middle)
            workspace.select(SlotRect::wholeTrack(*track));
        return;
    }

    const auto slot = places.slotAt(event.position);
    if (!slot)
        return;

    // Only the sound starts now. All else waits until the release shows whether this is a tap or a drag.
    const auto keys = SelectionKeys::atPress(event, isRotateOn && isRotateOn());
    press = GridPress{.finger = event.source,
                      .patterns = workspace.shownPatterns(),
                      .selectionBefore = workspace.selection(),
                      .selectionBeforeFirstClick = lastClick ? std::optional(lastClick->selectionBefore) : std::nullopt,
                      .from = *slot,
                      .to = *slot,
                      .start = event.position,
                      .now = event.position,
                      .pressed = PressTime::of(event),
                      .button = button,
                      .kind = keys.add ? PressKind::tap : kindOfPress(lastClick, *slot, event),
                      .selectionKeys = keys,
                      .isPlain = !event.mods.isAnyModifierKeyDown()};
    workspace.setDragging(true); // Playback now waits before it brings up another pattern.
    if (endsPatternSelect)
        workspace.cancelHalfDone();
    if (press->kind == PressKind::secondPress && event.source.isMouse())
        if (const auto* note = std::get_if<Note>(&lastClick->contents))
            press->noteToClear = *note;
    if (press->isTap() && !press->selectionKeys.add && !press->noteToClear)
        workspace.hearSlot(*slot);
}

// It is a drag from the start, which holds the block by its top left slot. So it lands by the same rules as any copy.
void GridArea::pressWithCopy(const juce::MouseEvent& event)
{
    const auto slot = places.slotAt(event.position);
    if (!slot)
        return;
    press = GridPress{.finger = event.source,
                      .patterns = workspace.shownPatterns(),
                      .selectionBefore = workspace.selection(),
                      .from = topLeft(workspace.editSlots()),
                      .to = *slot,
                      .start = event.position,
                      .now = event.position,
                      .pressed = PressTime::of(event),
                      .button = PressButton::left,
                      .kind = PressKind::block,
                      .grabbed = workspace.editSlots(),
                      .actionWithoutKeys = DragAction::copy};
    workspace.setDragging(true);
    refresh();
}

void GridArea::mouseDrag(const juce::MouseEvent& event)
{
    if (cornerFinger == event.source)
        workspace.setSecondCorner(places.nearestSlot(event.position));
    if (isFollowing(event))
        dragTo(event.position, event.mods);
}

void GridArea::mouseUp(const juce::MouseEvent& event)
{
    pointAt(event.source.isTouch() ? std::nullopt : places.slotAt(event.position));
    if (cornerFinger == event.source) {
        workspace.setSecondCorner(places.nearestSlot(event.position));
        cornerFinger.reset();
        workspace.setDragging(false);
    }
    if (!isFollowing(event))
        return;
    dragTo(event.position, event.mods); // The last bit of the way can come with the release alone.
    if (!press)
        return;

    const auto done = *std::exchange(press, std::nullopt);
    switch (done.kind) {
    case PressKind::secondPress:
        if (!done.firstDirection && places.slotAt(event.position) == done.from &&
            std::holds_alternative<AutomationNote>(workspace.shownContents(done.from))) {
            workspace.tapSlot(done.from);
            if (openAutomationGraph)
                openAutomationGraph();
            break;
        }
        if (done.noteToClear && !done.firstDirection && places.slotAt(event.position) == done.from) {
            if (workspace.shownSlot(done.from) == Slot{*done.noteToClear})
                workspace.change(clearing(SlotRect::single(done.from)));
            break;
        }
        [[fallthrough]];
    case PressKind::tap:
        if (done.selectionKeys.extend || done.selectionKeys.add) {
            auto cells = workspace.selectedCells();
            cells.click({done.from.step, done.from.track}, done.selectionKeys.extend, done.selectionKeys.add,
                        done.selectionKeys.rotateMode);
            workspace.selectCells(cells);
            break;
        }
        workspace.tapSlot(done.from, done.isPlain);
        click = Click{.patterns = done.patterns,
                      .slot = done.from,
                      .pressed = done.pressed,
                      .selectionBefore = done.selectionBefore,
                      .contents = workspace.shownContents(done.from)};
        break;
    case PressKind::secondPressOnEmpty:
        if (workspace.side() == PatternSide::automation)
            workspace.putAutomationNote(done.from);
        else if (std::holds_alternative<Empty>(workspace.shownSlot(done.from)))
            putStop(done.from);
        break;
    case PressKind::cloneClick:
        if (done.finger.isMouse() && workspace.side() == PatternSide::notes && places.slotAt(event.position) == done.from)
            workspace.copyNotesAt(done.from);
        break;
    case PressKind::rightClickOnFilled:
        if (!done.firstDirection || places.slotAt(event.position) == done.from)
            rightClick(done);
        break;
    case PressKind::rightClick:
        if (places.slotAt(event.position) == done.from) // And not outside the grid.
            rightClick(done);
        break;
    case PressKind::rotate:
        if (const int steps = rotationSteps(done))
            workspace.rotate(steps);
        break;
    case PressKind::rightStroke:
        workspace.change(strokeCommand(done));
        break;
    case PressKind::eraseRow:
    case PressKind::paintNotes:
        if (done.to.step != done.from.step)
            workspace.change(editRow(done));
        break;
    case PressKind::copySlot:
        if (landingOfSlot(done) && workspace.change(copySlot(done)))
            workspace.select(SlotRect::single(done.to));
        break;
    case PressKind::selectionBox:
        drawSelection(done);
        break;
    case PressKind::swapSlot:
    case PressKind::block:
        drop(done);
        workspace.cancelHalfDone(); // A copy that was on the pointer is placed now.
        break;
    case PressKind::pitch:
        workspace.change(changeOfPitch(done)); // The selection stays where it is, as for the wheel.
        break;
    case PressKind::carriedStop:
        if (const auto slot = landingOfSlot(done))
            putStop(*slot);
        break;
    case PressKind::eraser:
        letGoOfEraser(done);
        break;
    }
    workspace.setDragging(false); // Comes last, because it may bring up another pattern.
    refresh();
}

void GridArea::mouseMove(const juce::MouseEvent& event)
{
    if (isFollowing(event))
        cancelPress(); // It moves with nothing pressed, so the release was lost.
    pointAt(places.slotAt(event.position));
    if (wheelRun && places.slotAt(event.position) != wheelRun->slot)
        ignoreWheelUntilRest();
}

void GridArea::mouseExit(const juce::MouseEvent&)
{
    pointAt(std::nullopt);
    if (wheelRun)
        ignoreWheelUntilRest();
}

// Each notch changes the song at once, so that whatever saves it or undoes it sees what is on the screen.
void GridArea::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& details)
{
    const auto slot = places.slotAt(event.position);
    if (!isWheelIgnored && slot && workspace.selection().contains(*slot) && isRotateOn && isRotateOn()) {
        if (workspace.isDragging() || event.mods.isAnyMouseButtonDown() || details.isInertial)
            return;
        wheelRests.startTimer(millisecondsUntilTurnEnds);
        if (const int steps = rotationWheel.turn(details, event.mods.isShiftDown()))
            workspace.rotate(steps);
        return;
    }
    if (isWheelIgnored || !slot || workspace.side() == PatternSide::automation ||
        workspace.selection() != SlotRect::single(*slot) || (wheelRun && wheelRun->slot != slot) ||
        std::holds_alternative<Empty>(workspace.shownSlot(*slot))) {
        ignoreWheelUntilRest();
        return Component::mouseWheelMove(event, details);
    }
    if (workspace.isDragging() || event.mods.isAnyMouseButtonDown() || details.isInertial)
        return;

    if (!isWheelRunOn(*slot)) {
        endWheelRun();
        wheelRun = WheelRun{*slot, workspace.shownPatterns(), editor.snapshot()};
    }
    wheelRests.startTimer(millisecondsUntilTheWheelRests);
    const auto byOctaves = event.mods.isShiftDown();
    const auto steps = wheelRun->wheel.turn(details, byOctaves);
    if (steps == 0)
        return;
    const auto& contents = workspace.shownSlot(*slot);
    const auto* note = std::get_if<Note>(&contents);
    if (!note || (!byOctaves && note->pitch.value() + steps < Pitch::lowest))
        return turnSlot(contents, steps);

    const auto notes = notesMovingWith(*slot);
    const auto turned = grid::movedBy(notes, steps, byOctaves);
    if (turned != notes)
        applyWheelChange(setPitches(workspace.shownPlace(), turned));
}

// Also comes while the pointer stands still.
void GridArea::modifierKeysChanged(const juce::ModifierKeys& held)
{
    if (!press)
        return;
    press->held = held;
    updateMouseCursor();
    refresh();
}

juce::MouseCursor GridArea::getMouseCursor()
{
    if (workspace.isCloning())
        return juce::MouseCursor::CopyingCursor;
    if (press && press->kind == PressKind::pitch)
        return juce::MouseCursor::UpDownResizeCursor;
    if (press && press->kind == PressKind::carriedStop)
        return juce::MouseCursor::DraggingHandCursor;
    if (press && (press->kind == PressKind::eraser || press->kind == PressKind::eraseRow))
        return juce::MouseCursor::LeftRightResizeCursor;
    if (press && (press->kind == PressKind::copySlot || press->kind == PressKind::paintNotes))
        return juce::MouseCursor::CopyingCursor;
    if (!press || (press->kind != PressKind::block && press->kind != PressKind::swapSlot))
        return juce::MouseCursor::NormalCursor;
    return press->action() == DragAction::copy ? juce::MouseCursor::CopyingCursor
                                               : juce::MouseCursor::DraggingHandCursor;
}

void GridArea::beginSecondCorner(const juce::MouseEvent& event)
{
    const auto slot = places.slotAt(event.position);
    if (!slot)
        return;
    cornerFinger = event.source;
    workspace.setDragging(true);
    workspace.setSecondCorner(*slot);
}

// Clone and Select show something there.
void GridArea::pointAt(std::optional<SlotPosition> slot)
{
    if (std::exchange(pointed, slot) != slot && workspace.isHalfDone())
        refresh();
}

bool GridArea::isFollowing(const juce::MouseEvent& event) const
{
    return press && press->finger == event.source;
}

GridArea::PressKind GridArea::kindOfPress(const std::optional<Click>& lastClick, SlotPosition slot,
                                          const juce::MouseEvent& event) const
{
    const auto& held = event.mods;
    const auto contents = workspace.shownContents(slot);
    const auto button = buttonOf(event);
    if (button == PressButton::middle || (button == PressButton::left && held.isCtrlDown() &&
                                          event.source.isMouse() && workspace.side() == PatternSide::notes))
        return PressKind::cloneClick;
    if (button == PressButton::right && !std::holds_alternative<Empty>(contents))
        return PressKind::rightClickOnFilled;
    if (held.isPopupMenu())
        return PressKind::rightClick; // On a Mac also a click with Ctrl, which copies when it becomes a drag.

    const auto isPlain = !held.isAnyModifierKeyDown();
    const auto isSecondPress = isPlain && lastClick && lastClick->patterns.areStillIn(workspace.shownPatterns()) &&
                               lastClick->slot == slot && PressTime::of(event).isSecondAfter(lastClick->pressed) &&
                               lastClick->contents == contents;
    if (!isSecondPress)
        return PressKind::tap;
    if (std::holds_alternative<Empty>(contents))
        return PressKind::secondPressOnEmpty;
    const bool isNote = std::holds_alternative<Note>(contents) || std::holds_alternative<AutomationNote>(contents);
    const bool canErase = event.source.isMouse() && workspace.side() == PatternSide::notes &&
                          lastClick->selectionBefore != SlotRect::single(slot);
    return isNote || canErase ? PressKind::secondPress : PressKind::tap;
}

void GridArea::dragTo(juce::Point<float> point, const juce::ModifierKeys& held)
{
    const auto slot = places.nearestSlot(point);
    const auto underPointer = places.slotAt(point);
    const auto hasLeftSlot = !underPointer || *underPointer != press->from;
    press->held = held;
    if (!press->firstDirection)
        press->firstDirection = firstDirectionOf(point - press->start);
    if (!press->isDrag() && !press->onlyShakes(point)) {
        const bool rightMouse = press->button == PressButton::right && press->finger.isMouse();
        const bool canRotate = press->selectionKeys.modifiedRotate() || (rightMouse && isRotateOn && isRotateOn());
        if (canRotate && press->firstDirection && press->firstDirection != FirstDirection::upOrDown &&
            press->selectionBefore.contains(press->from)) {
            press->kind = PressKind::rotate;
        } else if (rightMouse && workspace.side() == PatternSide::notes) {
            if (press->kind == PressKind::rightClickOnFilled &&
                std::holds_alternative<Empty>(workspace.shownSlot(press->from)))
                return cancelPress();
            if (press->firstDirection) {
                const auto& selection = press->selectionBefore;
                if (selection.steps > 1 || selection.tracks > 1) {
                    press->stroke = boxStroke({selection.step, selection.track, selection.steps, selection.tracks},
                                              {press->from.step, press->from.track}, {stepCount, trackCount});
                } else if (press->kind == PressKind::rightClickOnFilled) {
                    press->kind = PressKind::copySlot;
                }
                if (press->kind != PressKind::copySlot) {
                    press->kind = PressKind::rightStroke;
                    if (auto* erase = std::get_if<EraseStroke>(&press->stroke))
                        erase->extend(strokePoint(press->start));
                }
            }
        } else if (press->kind == PressKind::rightClickOnFilled)
            beginRightDrag(point, hasLeftSlot);
        else if (slot != press->from) {
            const bool sideways = press->firstDirection != FirstDirection::upOrDown && slot.track == press->from.track;
            const bool selectForRotate = press->selectionKeys.rotateMode;
            if (!selectForRotate && sideways && press->finger.isMouse() && !held.isShiftDown() &&
                workspace.side() == PatternSide::notes && beginRowEdit())
                workspace.letGoOfNotes();
            else
                beginDrag(selectForRotate);
        }
    }
    if (!press)
        return;

    press->to = slot;
    press->now = point;
    if (press->kind == PressKind::pitch)
        dragPitchTo(point, held.isShiftDown());
    if (press->kind == PressKind::rightStroke) {
        if (auto* repeats = std::get_if<BoxRepeats>(&press->stroke))
            repeats->extend(slot.step);
        else
            std::get<EraseStroke>(press->stroke).extend(strokePoint(point));
    }
    if (press->kind == PressKind::eraser)
        eraseUpTo(point.x);
    refresh();
}

juce::Point<float> GridArea::strokePoint(juce::Point<float> point) const
{
    const auto slot = places.nearestSlot(point);
    const auto bounds = places.slot(slot);
    const auto offset = point - bounds.getPosition();
    const auto within = [](int index, float fraction) {
        const auto start = static_cast<float>(index);
        return std::clamp(start + fraction, start, std::nextafter(start + 1, start));
    };
    return {within(slot.step, offset.x / bounds.getWidth()), within(slot.track, offset.y / bounds.getHeight())};
}

int GridArea::rotationSteps(const GridPress& drag) const
{
    const float width = places.slot(drag.from).getWidth();
    return iconsequence::rotationSteps(drag.now.x - drag.start.x, width, drag.selectionBefore.steps);
}

Command GridArea::strokeCommand(const GridPress& drag) const
{
    std::vector<NewSlot> changes;
    if (const auto* repeats = std::get_if<BoxRepeats>(&drag.stroke)) {
        const auto box = repeats->source;
        const bool eraseGaps = toggles.isOn(Toggle::pastedGapsErase);
        for (int step = box.getRight(); step < std::min(stepCount, repeats->end); ++step)
            for (int track = box.getY(); track < box.getBottom(); ++track) {
                const auto& slot = workspace.shownSlot({track, repeats->sourceColumn(step)});
                if (eraseGaps || !std::holds_alternative<Empty>(slot))
                    changes.push_back({{track, step}, slot});
            }
    } else {
        for (const auto& [step, track] : std::get<EraseStroke>(drag.stroke).cells)
            changes.push_back({{track, step}, Empty{}});
    }
    return setSlots(workspace.shownPlace(), std::move(changes));
}

bool GridArea::beginRowEdit()
{
    auto source = press->from;
    if (press->kind == PressKind::secondPressOnEmpty) {
        const auto& before = *press->selectionBeforeFirstClick;
        if (before.tracks != 1 || before.steps != 1)
            return false;
        source = topLeft(before);
    } else if (press->kind != PressKind::secondPress) {
        return false;
    }

    const auto& slot = workspace.shownSlot(source);
    if (const auto* note = std::get_if<Note>(&slot)) {
        press->paintNote = *note;
        press->startsOnFilledSlot = source == press->from;
        press->kind = PressKind::paintNotes;
    } else if (press->kind == PressKind::secondPress && !std::holds_alternative<Empty>(slot) &&
               press->selectionBeforeFirstClick != SlotRect::single(source)) {
        press->kind = PressKind::eraseRow;
    } else {
        return false;
    }
    return true;
}

Command GridArea::editRow(const GridPress& drag) const
{
    if (drag.kind == PressKind::eraseRow) {
        const auto& before = *drag.selectionBeforeFirstClick;
        const auto box = before.contains(drag.from) ? before : SlotRect::single(drag.from);
        const int offset = drag.to.step - drag.from.step;
        const int first = box.step + std::min(0, offset);
        const int last = box.step + box.steps - 1 + std::max(0, offset);
        return clearing(SlotRect::spanning({box.track, first}, {box.track + box.tracks - 1, last}));
    }
    const int direction = drag.to.step > drag.from.step ? 1 : -1;
    std::vector<NewSlot> copies;
    const int start = drag.from.step + (drag.startsOnFilledSlot ? direction : 0);
    for (int step = start; step != drag.to.step + direction; step += direction)
        copies.push_back({{drag.from.track, step}, *drag.paintNote});
    return setSlots(workspace.shownPlace(), std::move(copies));
}

Command GridArea::copySlot(const GridPress& drag) const
{
    return setSlot(workspace.shownPlace(), drag.to, workspace.shownSlots().at(drag.from));
}

Command GridArea::swapSlots(const GridPress& drag) const
{
    const auto slots = workspace.shownSlots();
    return setSlots(workspace.shownPlace(), {{drag.from, slots.at(drag.to)}, {drag.to, slots.at(drag.from)}});
}

void GridArea::beginDrag(bool selectForRotate)
{
    const auto contents = workspace.shownContents(press->from);
    const auto isFilled = !std::holds_alternative<Empty>(contents);
    const auto isMiddle = press->button == PressButton::middle;
    const bool secondNote = press->kind == PressKind::secondPress &&
                            (std::holds_alternative<Note>(contents) || std::holds_alternative<AutomationNote>(contents));
    press->actionWithoutKeys = secondNote ? DragAction::copy : workspace.dragAction();
    const bool plainDrag = press->kind == PressKind::tap && press->isPlain && press->finger.isMouse() &&
                           press->button == PressButton::left;
    const bool dragsSelection = plainDrag && workspace.selectedCells().contains(press->from.step, press->from.track);
    const bool drawsBox = (!isFilled && !dragsSelection) || press->held.isShiftDown() || press->drawsBoxToTheLeft();
    press->grabbed = slotsMovingWith(press->from);
    if (selectForRotate || drawsBox)
        press->kind = PressKind::selectionBox;
    else if (plainDrag && workspace.side() == PatternSide::notes && press->grabbed == SlotRect::single(press->from))
        press->kind = PressKind::swapSlot;
    else if (isMiddle && std::holds_alternative<Note>(contents))
        press->kind = PressKind::copySlot;
    else if (isMiddle && std::holds_alternative<Stop>(contents))
        press->kind = PressKind::carriedStop;
    else
        press->kind = PressKind::block;
    press->startsOnFilledSlot = isFilled;
    workspace.letGoOfNotes();
}

// The whole selection when this slot is in it, and otherwise only the slot.
SlotRect GridArea::slotsMovingWith(SlotPosition slot) const
{
    return workspace.selectedCells().contains(slot.step, slot.track) ? workspace.editSlots() : SlotRect::single(slot);
}

// The note in this slot comes first. It has to be there.
std::vector<NotePitch> GridArea::notesMovingWith(SlotPosition slot) const
{
    const auto slots = workspace.shownSlots();
    const auto area = slotsMovingWith(slot);
    std::vector<NotePitch> notes{{slot, std::get<Note>(slots.at(slot)).pitch}};
    for (int track = area.track; track < area.track + area.tracks; ++track)
        for (int step = area.step; step < area.step + area.steps; ++step)
            if (const auto* note = std::get_if<Note>(&slots.at({track, step}));
                note != nullptr && slot != SlotPosition{track, step} && area.contains({track, step}))
                notes.push_back({{track, step}, note->pitch});
    return notes;
}

// To the left it draws a box, and to the right it erases, but with Shift it draws a box there too. Up or down a note
// changes its pitch, together with all selected ones, a stop becomes a note, and a break or an automation note is copied.
// Boxes and copies from anything but a note wait until the pointer leaves the slot.
void GridArea::beginRightDrag(juce::Point<float> point, bool hasLeftSlot)
{
    const auto contents = workspace.shownContents(press->from);
    if (std::holds_alternative<Empty>(contents))
        return cancelPress(); // Undo or a key has taken it away since the press.
    const auto isToTheRight = press->firstDirection == FirstDirection::right;
    if (isToTheRight && !press->held.isShiftDown()) {
        if (press->finger.getType() != juce::MouseInputSource::InputSourceType::mouse)
            return cancelPress(); // The button on a pen counts as the right button, but never erases.
        press->kind = PressKind::eraser;
        return;
    }
    if (std::holds_alternative<Stop>(contents) && press->firstDirection == FirstDirection::upOrDown)
        return turnStopIntoNote(point);
    const auto isNote = std::holds_alternative<Note>(contents);
    if (isNote && press->firstDirection == FirstDirection::upOrDown) {
        press->kind = PressKind::pitch;
        press->pitchDrag.emplace(notesMovingWith(press->from), press->start.y);
    } else if (hasLeftSlot || (isNote && press->drawsBoxToTheLeft())) {
        beginDrag();
    }
}

// Each slot goes when the pointer passes its middle, and the first one together with the second. A fast drag leaves
// none out, and nothing comes back.
void GridArea::eraseUpTo(float x)
{
    const auto before = press->erasedTo;
    for (int step = before.value_or(press->from.step) + 1; step < stepCount; ++step) {
        if (x < places.slot({press->from.track, step}).getCentreX())
            break;
        press->erasedTo = step;
    }
    if (press->erasedTo != before)
        workspace.tryErasing(press->erasedSlots());
}

// Before it has erased anything, whatever is let go where it was pressed was clicked, except a note.
void GridArea::letGoOfEraser(const GridPress& done)
{
    if (done.erasedTo)
        workspace.change(clearing(done.erasedSlots()));
    else if (!std::holds_alternative<Note>(workspace.shownContents(done.from)) && places.slotAt(done.now) == done.from)
        workspace.change(clearing(SlotRect::single(done.from)));
}

// It waits for the first whole step, so that a right click with a hand that shakes still erases the stop. The other
// selected slots stay as they are.
void GridArea::turnStopIntoNote(juce::Point<float> point)
{
    if (std::abs(point.y - press->start.y) < grid::wayForOneStep)
        return;
    const auto note = workspace.noteInsteadOfStop(press->from);
    if (!note)
        return cancelPress();
    press->kind = PressKind::pitch;
    press->insteadOfStop = note;
    press->pitchDrag.emplace(std::vector{NotePitch{press->from, note->pitch}}, press->start.y);
    press->pitchDrag->moveTo(point.y, press->held.isShiftDown());
    workspace.tryPitches(press->pitchDrag->pitches(), press->insteadOfStop); // Also at the end of the range.
}

void GridArea::dragPitchTo(juce::Point<float> point, bool byOctaves)
{
    if (press->pitchDrag->moveTo(point.y, byOctaves))
        workspace.tryPitches(press->pitchDrag->pitches(), press->insteadOfStop);
}

// Each note goes to the pitch that the drag has reached for it, whatever the song holds by now, because another finger
// can change the notes meanwhile, such as with +12. So all that is shown, heard and saved is always the same. When the
// note or the stop under the pointer has gone, nothing changes.
Command GridArea::changeOfPitch(const GridPress& drag) const
{
    const auto place = workspace.shownPlace();
    const auto& contents = workspace.shownSlot(drag.from);
    const auto& pitches = drag.pitchDrag->pitches();
    if (drag.insteadOfStop && std::holds_alternative<Stop>(contents)) {
        auto note = *drag.insteadOfStop;
        note.pitch = pitches.front().pitch;
        return setSlot(place, drag.from, note);
    }
    const auto isThere = !drag.insteadOfStop && std::holds_alternative<Note>(contents);
    return setPitches(place, isThere ? pitches : std::vector<NotePitch>{});
}

// None outside the grid and on the slot where the drag began, and then the release changes nothing.
std::optional<SlotPosition> GridArea::landingOfSlot(const GridPress& drag) const
{
    const auto slot = places.slotAt(drag.now);
    return slot == drag.from ? std::nullopt : slot;
}

// The copy is selected then, so that the next right click copies it. Erasing leaves the selection where it is.
void GridArea::rightClick(const GridPress& done)
{
    const auto slot = done.from;
    if (!std::holds_alternative<Empty>(workspace.shownContents(slot)))
        workspace.change(clearing(SlotRect::single(slot)));
    else if (done.button == PressButton::right && done.finger.isMouse() && workspace.side() == PatternSide::notes)
        workspace.copyNotesAt(slot);
    else
        workspace.copySelectionTo(slot);
}

Command GridArea::clearing(const SlotRect& slots) const
{
    return commandsOn(workspace.side()).clear(workspace.shownPlace(), slots);
}

// A box that starts on a filled slot holds that whole slot, so the slot is always selected.
SlotRect GridArea::slotsInBox(const GridPress& drag) const
{
    if (!drag.startsOnFilledSlot)
        return places.slotsInBox(drag.start, drag.now);
    const auto slot = places.slot(drag.from);
    return places.slotsInBox({std::min(slot.getX(), drag.now.x), std::min(slot.getY(), drag.now.y)},
                             {std::max(slot.getRight(), drag.now.x), std::max(slot.getBottom(), drag.now.y)});
}

void GridArea::drawSelection(const GridPress& done)
{
    if (done.to == done.from)
        return;
    auto cells = workspace.selectedCells();
    const auto box = slotsInBox(done);
    cells.select({box.step, box.track, box.steps, box.tracks}, {done.from.step, done.from.track},
                 done.selectionKeys.extend && done.selectionKeys.add);
    workspace.selectCells(cells);
}

void GridArea::drop(const GridPress& done)
{
    const auto distance = done.distance();
    if (distance == SlotDistance{})
        return;
    if (done.kind == PressKind::swapSlot && done.action() == DragAction::move) {
        if (workspace.shownSlot(done.from) != workspace.shownSlot(done.to) && workspace.change(swapSlots(done)))
            workspace.select(SlotRect::single(done.to));
        return;
    }
    if (done.grabbed != workspace.editSlots())
        workspace.select(done.grabbed);
    workspace.dropSelection(distance, done.action());
}

void GridArea::turnSlot(const Slot& contents, int steps)
{
    constexpr int stop = Pitch::lowest - 1;
    constexpr int patternBreak = stop - 1;
    auto& run = *wheelRun;
    int position = std::holds_alternative<Stop>(contents) ? stop : patternBreak;
    if (const auto* note = std::get_if<Note>(&contents)) {
        run.originalNote = *note;
        position = note->pitch.value();
    }
    const auto next = std::clamp(position + steps, patternBreak, Pitch::highest);
    if (next == position)
        return;

    Slot replacement = PatternBreak{};
    if (next == stop)
        replacement = Stop{};
    else if (next >= Pitch::lowest) {
        auto note = run.originalNote.value_or(workspace.nextNote(Pitch{next}));
        note.pitch = Pitch{next};
        replacement = note;
    }
    applyWheelChange(setSlot(workspace.shownPlace(), run.slot, replacement));
}

void GridArea::applyWheelChange(const Command& command)
{
    workspace.change(command, this);
    // The edit can move the screen to another pattern, which ends the run before this notch is heard.
    if (wheelRun) {
        wheelRun->song = editor.snapshot();
        workspace.soundSlot(wheelRun->slot);
    }
    refresh();
}

bool GridArea::isWheelRunOn(SlotPosition slot) const
{
    return wheelRun && wheelRun->slot == slot && workspace.selection() == SlotRect::single(slot) &&
           wheelRun->patterns == workspace.shownPatterns() && wheelRun->song == editor.snapshot();
}

// Something else has changed the song, so the next notch begins another run. But when the song has gone on to another
// pattern, the rest of the turn must not change a note there.
void GridArea::leaveNoteToOthers()
{
    if (!wheelRun->patterns.areStillIn(workspace.shownPatterns()) ||
        workspace.selection() != SlotRect::single(wheelRun->slot))
        return ignoreWheelUntilRest();
    endWheelRun();
}

void GridArea::ignoreWheelUntilRest()
{
    endWheelRun();
    rotationWheel = {};
    isWheelIgnored = true;
    wheelRests.startTimer(millisecondsUntilTurnEnds);
}

void GridArea::endWheelRun()
{
    if (!std::exchange(wheelRun, std::nullopt))
        return;
    wheelRests.stopTimer();
    workspace.letGoOfNotes();
    workspace.letGoOfSlider(this);
}

// Like anything else that is dropped, the stop is then selected. Writing it first means the selection leaves the
// velocity slider where it was, because a stop has no loudness.
void GridArea::putStop(SlotPosition slot)
{
    workspace.change(setSlot(workspace.shownPlace(), slot, Stop{}));
    workspace.select(SlotRect::single(slot));
}

// Or it still can become one.
bool GridArea::GridPress::isTap() const
{
    return kind == PressKind::tap || kind == PressKind::secondPress || kind == PressKind::secondPressOnEmpty;
}

bool GridArea::GridPress::isDrag() const
{
    return !isTap() && kind != PressKind::cloneClick && kind != PressKind::rightClick &&
           kind != PressKind::rightClickOnFilled;
}

// As a hand does during a double click, a right click or a press on the wheel.
bool GridArea::GridPress::onlyShakes(juce::Point<float>) const
{
    const auto isQuickClick = kind == PressKind::secondPress || kind == PressKind::secondPressOnEmpty ||
                              kind == PressKind::cloneClick || kind == PressKind::rightClickOnFilled;
    return isQuickClick && !firstDirection;
}

bool GridArea::GridPress::drawsBoxToTheLeft() const
{
    return kind == PressKind::rightClickOnFilled && firstDirection == FirstDirection::left;
}

// How far the block has come. It stops at the edges of the grid.
SlotDistance GridArea::GridPress::distance() const
{
    return limitToGrid(grabbed, {.tracks = to.track - from.track, .steps = to.step - from.step});
}

// From where it began up to where it has come.
SlotRect GridArea::GridPress::erasedSlots() const
{
    return SlotRect::spanning(from, {from.track, erasedTo.value_or(from.step)});
}

void GridArea::cancelPress()
{
    if (!press)
        return;
    press.reset();
    workspace.setDragging(false);
    updateMouseCursor();
    refresh();
}

grid::GridPicture GridArea::pictureNow()
{
    tails.follow(editor.snapshot());
    grid::GridPicture picture{.slots = workspace.shownSlots(),
                              .cursor = workspace.cursor(),
                              .selection = workspace.selection(),
                              .selectorColour = selectorColour,
                              .playheadStep = std::nullopt,
                              .playheadStyle = toggles.playheadStyle(),
                              .liftedFrom = std::nullopt,
                              .isSilent = silentTracks(workspace.songAsHeard()),
                              .instrumentColours = look::instrumentColours(editor.song()),
                              .arps = look::instrumentArps(editor.song())};
    if (workspace.side() == PatternSide::automation) {
        picture.back = workspace.shownAutomation();
        picture.glideLines = glideLines.of(editor.snapshot(), tails.soundsOfSong(), workspace.shownPlace());
        picture.armed = workspace.armedSlot();
    }
    if (picture.playheadStyle != PlayheadStyle::line && workspace.isPlayheadShown())
        picture.playheadStep = workspace.playhead().step;

    if (press && press->isDrag()) {
        showWhatTheReleaseWillDo(picture);
    } else if (workspace.isCloning() && pointed) {
        const auto block = workspace.editSlots();
        const SlotDistance toPointer{.tracks = pointed->track - block.track, .steps = pointed->step - block.step};
        showBlockLanding(picture, block, limitToGrid(block, toPointer), DragAction::copy);
    } else if (const auto* corners = workspace.openSelection()) {
        const auto showsPointer = pointed && !corners->isSecondCornerSet;
        showOpenBox(picture, showsPointer ? SlotRect::spanning(corners->from, *pointed) : corners->box());
    } else {
        picture.redness = workspace.redness();
        picture.liftedFrom = workspace.carriedFrom();
        if (picture.liftedFrom && workspace.selectedCells().hasGaps())
            picture.cells = workspace.selectedCells();
    }
    const auto& cells = workspace.selectedCells();
    if (press && press->kind == PressKind::selectionBox && press->selectionKeys.extend && press->selectionKeys.add)
        picture.cells = cells;
    else if (cells.hasGaps() && !picture.isBoxBeingDrawn && !picture.liftedFrom &&
             picture.selection == workspace.selection())
        picture.cells = cells;
    picture.tails = tails.of(picture.slots, editor.snapshot());
    return picture;
}

// What the column will hold after the release. The core decides, on a copy that is thrown away.
void GridArea::showAfter(grid::GridPicture& picture, const Command& command)
{
    Song song = editor.song();
    if (!command.change(song))
        return;
    const Column& column = song.order.at(static_cast<size_t>(workspace.shownPlace()));
    picture.slots = slotsOf(song, column);
    if (picture.back) {
        picture.back = automationOf(song, column);
        picture.glideLines = glideLinesOfDrag.of(editor.snapshot(), song, tails.soundsOfSong(), workspace.shownPlace(),
                                                 {picture.slots, *picture.back});
    }
}

void GridArea::showWhatTheReleaseWillDo(grid::GridPicture& picture)
{
    if (press->kind == PressKind::rotate) {
        if (const int steps = rotationSteps(*press))
            showAfter(picture, commandsOn(workspace.side()).rotate(workspace.shownPlace(), press->selectionBefore, steps));
        return;
    }
    if (press->kind == PressKind::rightStroke) {
        const auto frame = strokeFrame(press->stroke, stepCount);
        if (!frame.isEmpty())
            picture.strokeFrame = SlotRect{.track = frame.getY(), .step = frame.getX(),
                                           .tracks = frame.getHeight(), .steps = frame.getWidth()};
        showAfter(picture, strokeCommand(*press));
        return;
    }
    if (press->kind == PressKind::paintNotes || press->kind == PressKind::eraseRow) {
        if (press->to.step != press->from.step) {
            if (press->kind == PressKind::paintNotes) {
                auto first = press->from;
                if (press->startsOnFilledSlot)
                    first.step += press->to.step > first.step ? 1 : -1;
                picture.strokeFrame = SlotRect::spanning(first, {first.track, press->to.step});
            }
            showAfter(picture, editRow(*press));
        }
        return;
    }
    const bool swaps = press->kind == PressKind::swapSlot && press->action() == DragAction::move;
    if (swaps || press->kind == PressKind::copySlot) {
        if (swaps ? workspace.shownSlot(press->from) != workspace.shownSlot(press->to)
                  : landingOfSlot(*press).has_value()) {
            showAfter(picture, swaps ? swapSlots(*press) : copySlot(*press));
            picture.selection = SlotRect::single(press->to);
            picture.cursor = press->to;
            picture.liftedFrom = SlotRect::single(press->from);
            picture.landsAsCopy = !swaps;
        }
        return;
    }
    if (press->kind == PressKind::pitch) {
        showAfter(picture, changeOfPitch(*press));
        return;
    }
    if (press->kind == PressKind::carriedStop) {
        if (const auto slot = landingOfSlot(*press)) {
            picture.slots.at(*slot) = Stop{};
            picture.selection = SlotRect::single(*slot);
            picture.cursor = *slot;
        }
        return;
    }
    if (press->kind == PressKind::eraser) {
        if (press->erasedTo)
            showAfter(picture, clearing(press->erasedSlots()));
        return;
    }
    if (press->kind == PressKind::selectionBox) {
        if (press->to != press->from)
            showOpenBox(picture, slotsInBox(*press));
        return;
    }
    // A copy that is on the pointer anyway shows also where the original is.
    if (const auto distance = press->distance(); distance != SlotDistance{} || workspace.isCloning())
        showBlockLanding(picture, press->grabbed, distance, press->action());
}

void GridArea::showBlockLanding(grid::GridPicture& picture, const SlotRect& block, SlotDistance distance,
                                DragAction action)
{
    picture.landsAsCopy = action == DragAction::copy;
    picture.liftedFrom = block;
    picture.selection = shifted(block, distance);
    if (block.holes.any()) {
        picture.cells = workspace.selectedCells().translated(distance.steps, distance.tracks);
        picture.selection = shifted(workspace.selection(), distance);
    }
    picture.cursor = topLeft(picture.selection);
    const auto& commands = commandsOn(workspace.side());
    showAfter(picture, (picture.landsAsCopy ? commands.copy : commands.move)(workspace.shownPlace(), block, distance));
}

// The picture holds the colours of the instruments.
void GridArea::lookAndFeelChanged()
{
    refresh();
}

void GridArea::refresh()
{
    auto next = pictureNow();
    for (const auto& area : grid::changedAreas(places, shown, next))
        repaintAlsoOutside(area);
    shown = std::move(next);
}

// Component::repaint() stops at the edges of the grid, and the frame around a slot there does not.
void GridArea::repaintAlsoOutside(juce::Rectangle<int> area)
{
    repaint(area);
    if (auto* parent = getParentComponent(); parent != nullptr && !getLocalBounds().contains(area))
        parent->repaint(parent->getLocalArea(this, area));
}

void GridArea::changeListenerCallback(juce::ChangeBroadcaster*)
{
    updateDescription();
    shownPlaceChanged(); // It may be another song.
}

// For screen readers, which cannot see the sign on a silent track.
void GridArea::updateDescription()
{
    setDescription(look::describeSilentTracks(workspace.songAsHeard()));
}

// Comes at each screen refresh while automation moves anything in the Mixer. Only MUTE and SOLO are of interest here.
void GridArea::heardControlsMoved()
{
    if (look::describeSilentTracks(workspace.songAsHeard()) == getDescription())
        return;
    updateDescription();
    refresh();
}

juce::String GridArea::tooltipAt(juce::Point<float> point) const
{
    if (const auto track = places.trackLabelAt(point))
        return look::whySilent(workspace.songAsHeard(), *track);
    const auto slot = places.slotAt(point);
    const auto contents = slot ? workspace.shownContents(*slot) : SideSlot{};
    const auto* note = std::get_if<AutomationNote>(&contents);
    if (!note)
        return {};
    juce::StringArray lines;
    for (const auto& change : textOf(note->changes, editor.song()))
        lines.add(inOneLine(change));
    return lines.isEmpty() ? juce::String{"Changes nothing yet"} : lines.joinIntoString("\n");
}

// Playback waits for the release, so this comes from something else, such as undo.
void GridArea::shownPlaceChanged()
{
    if (press && press->patterns != workspace.shownPatterns())
        cancelPress();
    if (wheelRun && !isWheelRunOn(wheelRun->slot))
        leaveNoteToOthers();
    refresh();
}

// The press changes nothing before its release, so this comes from something else, such as a button.
void GridArea::selectionChanged()
{
    if (wheelRun && workspace.selection() != SlotRect::single(wheelRun->slot))
        ignoreWheelUntilRest();
    if (press && press->selectionBefore != workspace.selection())
        cancelPress();
    refresh();
}

// The frame turns red together with the notes that go, and then green again in small steps.
void GridArea::erased()
{
    constexpr int millisecondsBetweenSteps = 40;
    refresh();
    fading.startTimer(millisecondsBetweenSteps);
}

void GridArea::modeChanged()
{
    if (shown.back.has_value() != (workspace.side() == PatternSide::automation)) {
        cancelPress(); // It began on the other side.
        endWheelRun();
        click.reset();
    }
    const bool hasCopy = workspace.isCloning();
    if (std::exchange(hadCopyOnPointer, hasCopy) != hasCopy) {
        if (!hasCopy)
            cancelPress(); // Or it would still place the copy that has just been put away.
        else
            restHeldArrows();
        updateMouseCursor();
    }
    if (!workspace.isSelecting() && cornerFinger.has_value()) {
        cornerFinger.reset();
        workspace.setDragging(false);
    }
    refresh();
}

void GridArea::parentHierarchyChanged()
{
    auto* top = getTopLevelComponent();
    if (keySource == top)
        return;
    cancelPress();
    if (keySource)
        keySource->removeKeyListener(this);
    keySource = top;
    keySource->addKeyListener(this);
}

// A press gives the grid the focus. Until the release, keys then come here before anything else in the window.
bool GridArea::keyPressed(const juce::KeyPress& key)
{
    return press && keyPressed(key, this);
}

bool GridArea::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    lookAtShift(key.getModifiers());
    if (key.isKeyCode(juce::KeyPress::escapeKey) && workspace.isCarrying()) {
        workspace.putCarriedBack();
        endCarrying();
        return true;
    }
    // Only the key code counts, because Shift or Ctrl may still be held from the drag.
    if (key.isKeyCode(juce::KeyPress::escapeKey) && workspace.isDragging()) {
        cancelPress();
        workspace.cancelHalfDone();
        return true;
    }
    // A drag shows what the release will do, but keys would act on what was there before. So all of them wait,
    // also those that write notes. Only Play may go through.
    if (press && press->isDrag())
        return !key.isKeyCode(juce::KeyPress::spaceKey);
    // The focus stays here until the release, or a text field could get the Escape that is meant for the press.
    if (press && key.isKeyCode(juce::KeyPress::tabKey))
        return true;
    const auto arrow = grid::directionOfArrow(key);
    const auto wayToCarry = grid::directionToCarry(key);
    if ((arrow || wayToCarry) && arrowsAtRest.contains(key.getKeyCode()))
        return true;
    if (wayToCarry && !workspace.isDragging()) {
        if (workspace.isCarrying() || !workspace.cursorFollows())
            carry(*wayToCarry);
        return true;
    }
    if (arrow && workspace.openPatternSelection()) {
        workspace.moveSecondCorner(*arrow);
        return true;
    }
    if (arrow && workspace.isCloning()) {
        arrowsAtRest.insert(key.getKeyCode()); // Its repeats would move the cursor away from the copy.
        workspace.placeCloneBeside(*arrow);
        return true;
    }
    if (workspace.isHalfDone() && !(workspace.isSelecting() && arrow))
        return grid::isShortcut(key);
    if (key == juce::KeyPress{juce::KeyPress::deleteKey} && deleteIfEditingPatterns && deleteIfEditingPatterns())
        return true;
    return grid::handleKey(key, workspace);
}

bool GridArea::keyStateChanged(bool isPress, juce::Component*)
{
    if (isPress)
        return false;
    if (shiftWatch.isTimerRunning())
        lookAtShift(modifiersNow());
    std::erase_if(arrowsAtRest, [this](int code) { return !isKeyDown(code); });
    return false;
}

void GridArea::carry(SlotDistance direction)
{
    constexpr int millisecondsBetweenLooks = 30;
    workspace.carrySelection(direction);
    shiftWatch.startTimer(millisecondsBetweenLooks);
}

// What was carried stays where it is. An arrow that is still down does nothing more until it is pressed again.
void GridArea::endCarrying()
{
    if (!shiftWatch.isTimerRunning())
        return;
    shiftWatch.stopTimer();
    workspace.dropCarried();
    restHeldArrows();
}

void GridArea::lookAtShift(juce::ModifierKeys held)
{
    if (!held.isShiftDown())
        endCarrying();
}

// JUCE does not say whether a key press is a repeat. An arrow that moves the cursor can still be down when Clone comes.
void GridArea::restHeldArrows()
{
    using Key = juce::KeyPress;
    for (const int code : {Key::upKey, Key::downKey, Key::leftKey, Key::rightKey})
        if (isKeyDown(code))
            arrowsAtRest.insert(code);
}

void GridArea::globalFocusChanged(juce::Component* focused)
{
    const auto windowHasFocus = focused && focused->getTopLevelComponent() == getTopLevelComponent();
    if (!windowHasFocus) {
        cancelPress(); // The release may go to another window.
        endCarrying();
    }
    if (const auto* peer = getPeer(); peer != nullptr && !peer->isFocused())
        arrowsAtRest.clear(); // So may this one.
}

} // namespace iconsequence
