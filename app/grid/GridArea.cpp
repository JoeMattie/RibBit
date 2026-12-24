#include "GridArea.h"
#include "GridKeys.h"

namespace iconsequence {

namespace {
// What the pattern will be after the drop. The core decides, on a copy that is thrown away.
Pattern afterMove(const Pattern& pattern, const SlotRect& block, SlotDistance distance)
{
    Song scratch;
    scratch.patterns.push_back(pattern);
    const auto moved = moveSlots(pattern.id, block, distance).change(scratch);
    return moved ? scratch.patterns.front() : pattern;
}
} // namespace

GridArea::GridArea(AppContext& context)
    : workspace(context.workspace), toggles(context.toggles), songChanges(context.songChanges), shown(pictureNow())
{
    setTitle("Grid");
    setWantsKeyboardFocus(true);
    workspace.addListener(this);
    toggles.addListener(this);
    songChanges.addChangeListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

GridArea::~GridArea()
{
    letGoOfEverything();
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
    repaint();
}

void GridArea::mouseDown(const juce::MouseEvent& event)
{
    const auto otherFingerIsDown = drag && drag->finger != event.source && drag->finger.isDragging();
    if (otherFingerIsDown || !event.mods.isLeftButtonDown())
        return;
    cancelDrag(); // In case the last release never arrived.

    if (const auto track = places.trackLabelAt(event.position))
        return workspace.select(SlotRect::wholeTrack(*track));

    const auto slot = places.slotAt(event.position);
    if (!slot)
        return;

    workspace.setDragging(true); // Playback now waits before it brings up another pattern.
    arrowHoldsNotes = false;     // From here on, this finger decides how long notes sound.
    const auto grabsSelection = workspace.isMoveMode() && workspace.selection().contains(*slot);
    if (!grabsSelection)
        workspace.tapSlot(*slot);
    drag = Drag{.finger = event.source,
                .from = *slot,
                .to = *slot,
                .movesSelection = workspace.isMoveMode(),
                .selection = workspace.selection()};
}

void GridArea::mouseDrag(const juce::MouseEvent& event)
{
    if (isFollowing(event))
        dragTo(places.nearestSlot(event.position));
}

void GridArea::mouseUp(const juce::MouseEvent& event)
{
    if (!isFollowing(event))
        return;
    dragTo(places.nearestSlot(event.position)); // The last bit of the way can come with the release alone.

    // The block lands first. Ending the drag may bring up another pattern.
    const auto distance = dragDistance();
    drag.reset();
    workspace.moveSelection(distance);
    workspace.setDragging(false);
    refresh();
}

void GridArea::mouseMove(const juce::MouseEvent& event)
{
    if (isFollowing(event))
        cancelDrag(); // It moves with nothing pressed, so the release was lost.
}

juce::MouseCursor GridArea::getMouseCursor()
{
    return workspace.isMoveMode() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor;
}

bool GridArea::isFollowing(const juce::MouseEvent& event) const
{
    return drag && drag->finger == event.source;
}

void GridArea::dragTo(SlotPosition slot)
{
    if (slot == drag->to)
        return;
    drag->to = slot;
    if (drag->movesSelection)
        return refresh();
    drag->selection = SlotRect::spanning(drag->from, slot);
    workspace.select(drag->selection);
}

// How far the block has moved. It stops at the edges of the grid.
SlotDistance GridArea::dragDistance() const
{
    if (!drag || !drag->movesSelection)
        return {};
    return limitToGrid(workspace.selection(),
                       {.tracks = drag->to.track - drag->from.track, .steps = drag->to.step - drag->from.step});
}

void GridArea::cancelDrag()
{
    if (!drag)
        return;
    drag.reset();
    workspace.setDragging(false);
    refresh();
}

// Nothing may keep sounding when the release cannot arrive any more.
void GridArea::letGoOfEverything()
{
    cancelDrag();
    if (std::exchange(arrowHoldsNotes, false))
        workspace.releaseStep();
}

grid::GridPicture GridArea::pictureNow() const
{
    grid::GridPicture picture{.pattern = workspace.shownPattern(),
                              .cursor = workspace.cursor(),
                              .selection = workspace.selection(),
                              .playheadStep = std::nullopt,
                              .playheadStyle = toggles.playheadStyle(),
                              .liftedFrom = std::nullopt};
    if (workspace.isPlayheadShown())
        picture.playheadStep = workspace.playhead().step;

    if (const auto distance = dragDistance(); distance != SlotDistance{}) {
        picture.pattern = afterMove(picture.pattern, picture.selection, distance);
        picture.liftedFrom = picture.selection;
        picture.selection.track += distance.tracks;
        picture.selection.step += distance.steps;
        picture.cursor.track += distance.tracks;
        picture.cursor.step += distance.steps;
    }
    return picture;
}

void GridArea::refresh()
{
    auto next = pictureNow();
    for (const auto& area : grid::changedAreas(places, shown, next))
        repaint(area);
    shown = std::move(next);
}

void GridArea::shownPatternChanged()
{
    cancelDrag(); // The block being dragged is in the other pattern.
    refresh();
}

void GridArea::selectionChanged()
{
    if (drag && drag->selection != workspace.selection())
        cancelDrag(); // The distance belongs to the slots that were selected before.
    refresh();
}

void GridArea::parentHierarchyChanged()
{
    auto* top = getTopLevelComponent();
    if (keySource == top)
        return;
    letGoOfEverything();
    if (keySource)
        keySource->removeKeyListener(this);
    keySource = top;
    keySource->addKeyListener(this);
}

bool GridArea::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::escapeKey && drag) {
        cancelDrag();
        return true;
    }
    const auto wasUsed = grid::handleKey(key, workspace);
    if (grid::isStepKey(key))
        arrowHoldsNotes = true;
    return wasUsed;
}

bool GridArea::keyStateChanged(bool, juce::Component*)
{
    if (arrowHoldsNotes && !grid::isStepKeyDown()) {
        arrowHoldsNotes = false;
        workspace.releaseStep();
    }
    return false; // Others may want to know too.
}

void GridArea::globalFocusChanged(juce::Component* focused)
{
    const auto windowHasFocus = focused && focused->getTopLevelComponent() == getTopLevelComponent();
    if (!windowHasFocus)
        letGoOfEverything();
}

} // namespace iconsequence
