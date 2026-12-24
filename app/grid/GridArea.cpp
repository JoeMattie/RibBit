#include "GridArea.h"
#include "GridKeys.h"
#include "core/edit/NoteLengths.h"

namespace iconsequence {

namespace {
// What the pattern will be after the release. The core decides, on a copy that is thrown away.
Pattern afterChange(const Pattern& pattern, const Command& command)
{
    Song scratch;
    scratch.patterns.push_back(pattern);
    return command.change(scratch) ? scratch.patterns.front() : pattern;
}

// These keys and the right button copy, whatever the Move/Copy button says.
bool asksForCopy(const juce::ModifierKeys& held)
{
#if JUCE_MAC
    if (held.isAltDown())
        return true;
#endif
    return held.isCtrlDown() || held.isRightButtonDown();
}

SlotPosition topLeft(const SlotRect& rect)
{
    return {rect.track, rect.step};
}

SlotRect shifted(SlotRect rect, SlotDistance distance)
{
    rect.track += distance.tracks;
    rect.step += distance.steps;
    return rect;
}
} // namespace

GridArea::GridArea(AppContext& context)
    : workspace(context.workspace),
      toggles(context.toggles),
      songChanges(context.songChanges),
      shown(pictureNow()),
      line(context)
{
    setTitle("Grid");
    setWantsKeyboardFocus(true);
    addAndMakeVisible(line);
    workspace.addListener(this);
    toggles.addListener(this);
    songChanges.addChangeListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

GridArea::~GridArea()
{
    cancelPress();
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
    grid::paintGrid(g, places, shown);
}

void GridArea::resized()
{
    places = grid::GridLayout{getLocalBounds()};
    line.setBounds(getLocalBounds());
    repaint();
}

void GridArea::mouseDown(const juce::MouseEvent& event)
{
    const auto otherFingerIsDown = press && press->finger != event.source && press->finger.isDragging();
    if (otherFingerIsDown || !(event.mods.isLeftButtonDown() || event.mods.isRightButtonDown()))
        return;
    cancelPress(); // In case the last release never arrived.
    const auto lastClick = std::exchange(click, std::nullopt);

    if (const auto track = places.trackLabelAt(event.position))
        return workspace.select(SlotRect::wholeTrack(*track));

    const auto slot = places.slotAt(event.position);
    if (!slot)
        return;

    // Only the sound starts now. All else waits until the release shows whether this is a tap or a drag.
    press = GridPress{.finger = event.source,
                      .pattern = workspace.shownPatternId(),
                      .selectionBefore = workspace.selection(),
                      .from = *slot,
                      .to = *slot,
                      .start = event.position,
                      .now = event.position,
                      .pressed = event.eventTime,
                      .kind = kindOfPress(lastClick, *slot, event)};
    if (press->kind == PressKind::secondPress)
        press->note = std::get<Note>(workspace.shownPattern().at(*slot));
    workspace.setDragging(true); // Playback now waits before it brings up another pattern.
    if (press->kind != PressKind::rightClick)
        workspace.hearSlot(*slot);
}

void GridArea::mouseDrag(const juce::MouseEvent& event)
{
    if (isFollowing(event))
        dragTo(event.position, event.mods);
}

void GridArea::mouseUp(const juce::MouseEvent& event)
{
    if (!isFollowing(event))
        return;
    dragTo(event.position, event.mods); // The last bit of the way can come with the release alone.

    const auto done = *std::exchange(press, std::nullopt);
    switch (done.kind) {
    case PressKind::tap:
        workspace.tapSlot(done.from);
        break;
    case PressKind::rightClick:
        if (places.slotAt(event.position) == done.from) // And not outside the grid.
            eraseOrCopyInto(done.from);
        break;
    case PressKind::selectionBox:
        drawSelection(done);
        break;
    case PressKind::block:
        drop(done);
        break;
    case PressKind::secondPress:
    case PressKind::noteLength:
    case PressKind::pitch:
        changeNote(done);
        break;
    }
    if (done.kind == PressKind::tap || done.kind == PressKind::secondPress)
        click = Click{done.pattern, done.from, done.pressed, workspace.shownPattern().at(done.from)};
    workspace.setDragging(false); // Comes last, because it may bring up another pattern.
    refresh();
}

void GridArea::mouseMove(const juce::MouseEvent& event)
{
    if (isFollowing(event))
        cancelPress(); // It moves with nothing pressed, so the release was lost.
}

juce::MouseCursor GridArea::getMouseCursor()
{
    if (press && press->kind == PressKind::noteLength)
        return juce::MouseCursor::LeftRightResizeCursor;
    if (press && press->kind == PressKind::pitch)
        return juce::MouseCursor::UpDownResizeCursor;
    if (!press || press->kind != PressKind::block)
        return juce::MouseCursor::NormalCursor;
    return press->action == DragAction::copy ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor;
}

bool GridArea::isFollowing(const juce::MouseEvent& event) const
{
    return press && press->finger == event.source;
}

GridArea::PressKind GridArea::kindOfPress(const std::optional<Click>& lastClick, SlotPosition slot,
                                          const juce::MouseEvent& event) const
{
    const auto& held = event.mods;
    if (held.isPopupMenu())
        return PressKind::rightClick; // On a Mac also a click with Ctrl.

    const auto isPlain = held.isLeftButtonDown() && !held.isRightButtonDown() && !held.isAnyModifierKeyDown();
    const auto doubleClickTime = juce::RelativeTime::milliseconds(juce::MouseEvent::getDoubleClickTimeout());
    const auto isSecondPress = isPlain && lastClick && lastClick->pattern == workspace.shownPatternId() &&
                               lastClick->slot == slot && event.eventTime - lastClick->pressed <= doubleClickTime &&
                               lastClick->contents == workspace.shownPattern().at(slot) &&
                               std::holds_alternative<Note>(workspace.shownPattern().at(slot));
    return isSecondPress ? PressKind::secondPress : PressKind::tap;
}

// What cannot be grabbed begins a selection box. A hold mark comes along only with a selection around it, so that
// a drag never pulls one mark out of a tail by accident. Louie may still want a dragged tail to set the length.
bool GridArea::canBeGrabbed(SlotPosition position) const
{
    const auto& slot = workspace.shownPattern().at(position);
    const auto& selection = workspace.selection();
    if (std::holds_alternative<Hold>(slot))
        return selection.contains(position) && selection != SlotRect::single(position);
    return !std::holds_alternative<Empty>(slot);
}

void GridArea::dragTo(juce::Point<float> point, const juce::ModifierKeys& held)
{
    const auto slot = places.nearestSlot(point);
    if (press->kind == PressKind::secondPress)
        decideWhatToChange(point);
    else if ((press->kind == PressKind::tap || press->kind == PressKind::rightClick) && slot != press->from)
        beginDrag(held);

    press->to = slot;
    press->now = point;
    if (press->kind == PressKind::pitch)
        dragPitchTo(point, held.isShiftDown());
    refresh();
}

void GridArea::beginDrag(const juce::ModifierKeys& held)
{
    const auto& selection = workspace.selection();
    const auto grabs = canBeGrabbed(press->from) && !held.isShiftDown();
    press->kind = grabs ? PressKind::block : PressKind::selectionBox;
    press->startsOnFilledSlot = !std::holds_alternative<Empty>(workspace.shownPattern().at(press->from));
    press->grabbed = selection.contains(press->from) ? selection : SlotRect::single(press->from);
    press->action = asksForCopy(held) ? DragAction::copy : workspace.dragAction();
    workspace.letGoOfNotes();
}

// A hand that shakes a little during a double click decides nothing.
void GridArea::decideWhatToChange(juce::Point<float> point)
{
    constexpr float shaking = 4.0f;
    const auto way = point - press->start;
    if (std::max(std::abs(way.x), std::abs(way.y)) < shaking)
        return;
    if (std::abs(way.x) >= std::abs(way.y)) {
        press->kind = PressKind::noteLength;
        workspace.letGoOfNotes();
        return;
    }
    press->kind = PressKind::pitch;
    press->pitchDrag.emplace(press->note.pitch, press->start.y);
}

void GridArea::dragPitchTo(juce::Point<float> point, bool byOctaves)
{
    if (!press->pitchDrag->moveTo(point.y, byOctaves))
        return;
    press->note.pitch = press->pitchDrag->pitch();
    workspace.hearNote(press->from.track, press->note);
}

// The cursor and the selection stay where they are, so that copies of one note can be placed in a row.
void GridArea::eraseOrCopyInto(SlotPosition slot)
{
    const auto pattern = workspace.shownPatternId();
    if (!std::holds_alternative<Empty>(workspace.shownPattern().at(slot)))
        workspace.change(clearSlots(pattern, SlotRect::single(slot)));
    else if (workspace.noteAtCursor() && workspace.change(copyNoteWithTail(pattern, workspace.cursor(), slot)))
        workspace.soundSlotForABeat(slot);
}

// A box that starts on a filled slot holds that whole slot, so the slot is always selected.
GridArea::BoxCorners GridArea::boxCorners(const GridPress& drag) const
{
    if (!drag.startsOnFilledSlot)
        return {drag.start, drag.now};
    const auto slot = places.slot(drag.from);
    return {{std::min(slot.getX(), drag.now.x), std::min(slot.getY(), drag.now.y)},
            {std::max(slot.getRight(), drag.now.x), std::max(slot.getBottom(), drag.now.y)}};
}

void GridArea::drawSelection(const GridPress& done)
{
    if (done.to == done.from)
        return;
    const auto [start, now] = boxCorners(done);
    workspace.select(places.slotsInBox(start, now));
}

void GridArea::drop(const GridPress& done)
{
    const auto distance = done.distance();
    if (distance == SlotDistance{})
        return;
    workspace.select(done.grabbed);
    workspace.dropSelection(distance, done.action);
}

void GridArea::changeNote(const GridPress& done)
{
    workspace.select(SlotRect::single(done.from));
    workspace.change(done.changeOfNote());
}

// How far the block has come. It stops at the edges of the grid.
SlotDistance GridArea::GridPress::distance() const
{
    return limitToGrid(grabbed, {.tracks = to.track - from.track, .steps = to.step - from.step});
}

// The length reaches to the step under the pointer. Without a movement, one step is left.
Command GridArea::GridPress::changeOfNote() const
{
    if (kind == PressKind::pitch)
        return transposeSlots(pattern, SlotRect::single(from), pitchDrag->semitones(), {.includeDrums = true});
    return setNoteLength(pattern, from, kind == PressKind::noteLength ? std::max(1, to.step - from.step + 1) : 1);
}

void GridArea::cancelPress()
{
    if (!press)
        return;
    press.reset();
    workspace.setDragging(false);
    refresh();
}

grid::GridPicture GridArea::pictureNow() const
{
    grid::GridPicture picture{.pattern = workspace.shownPattern(),
                              .cursor = workspace.cursor(),
                              .selection = workspace.selection(),
                              .playheadStep = std::nullopt,
                              .playheadStyle = toggles.playheadStyle(),
                              .liftedFrom = std::nullopt};
    if (picture.playheadStyle != PlayheadStyle::line && workspace.isPlayheadShown())
        picture.playheadStep = workspace.playhead().step;

    if (press)
        showWhatTheReleaseWillDo(picture);
    return picture;
}

void GridArea::showWhatTheReleaseWillDo(grid::GridPicture& picture) const
{
    if (press->kind == PressKind::noteLength || press->kind == PressKind::pitch) {
        picture.pattern = afterChange(picture.pattern, press->changeOfNote());
        return;
    }
    if (press->to == press->from)
        return; // A press that has not moved shows nothing in advance, and a drag that came back changes nothing.
    if (press->kind == PressKind::selectionBox) {
        const auto [start, now] = boxCorners(*press);
        picture.selection = places.slotsInBox(start, now);
        picture.cursor = topLeft(picture.selection);
        picture.selectionBox = places.box(start, now);
        return;
    }
    const auto distance = press->distance();
    if (distance == SlotDistance{})
        return;
    picture.landsAsCopy = press->action == DragAction::copy;
    picture.liftedFrom = press->grabbed;
    picture.selection = shifted(press->grabbed, distance);
    picture.cursor = topLeft(picture.selection);
    const auto dropped = picture.landsAsCopy ? copySlots(press->pattern, press->grabbed, distance)
                                             : moveSlots(press->pattern, press->grabbed, distance);
    picture.pattern = afterChange(picture.pattern, dropped);
}

void GridArea::refresh()
{
    auto next = pictureNow();
    for (const auto& area : grid::changedAreas(places, shown, next))
        repaint(area);
    shown = std::move(next);
}

// Playback waits for the release, so this comes from something else, such as undo.
void GridArea::shownPatternChanged()
{
    if (press && press->pattern != workspace.shownPatternId())
        cancelPress();
    refresh();
}

// The press changes nothing before its release, so this comes from something else, such as a button.
void GridArea::selectionChanged()
{
    if (press && press->selectionBefore != workspace.selection())
        cancelPress();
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
    // Only the key code counts, because Shift or Ctrl may still be held from the drag.
    if (press && key.isKeyCode(juce::KeyPress::escapeKey)) {
        cancelPress();
        return true;
    }
    // A drag shows what the release will do, but keys would act on what was there before. So all of them wait,
    // also those that write notes. Only Play may go through. The second press changes the note even without a drag.
    if (press && press->kind != PressKind::tap && press->kind != PressKind::rightClick)
        return !key.isKeyCode(juce::KeyPress::spaceKey);
    return grid::handleKey(key, workspace);
}

void GridArea::globalFocusChanged(juce::Component* focused)
{
    const auto windowHasFocus = focused && focused->getTopLevelComponent() == getTopLevelComponent();
    if (!windowHasFocus)
        cancelPress(); // The release may go to another window.
}

} // namespace iconsequence
