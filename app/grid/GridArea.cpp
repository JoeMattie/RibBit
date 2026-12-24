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
}

GridArea::~GridArea()
{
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
    if (drag || !event.mods.isLeftButtonDown())
        return;

    if (const auto track = places.trackLabelAt(event.position))
        return workspace.select(SlotRect::wholeTrack(*track));

    const auto slot = places.slotAt(event.position);
    if (!slot)
        return;

    const auto grabsSelection = workspace.isMoveMode() && workspace.selection().contains(*slot);
    if (!grabsSelection)
        workspace.tapSlot(*slot);
    drag = Drag{.finger = event.source, .from = *slot, .to = *slot, .movesSelection = workspace.isMoveMode()};
}

void GridArea::mouseDrag(const juce::MouseEvent& event)
{
    if (!drag || drag->finger != event.source)
        return;

    const auto slot = places.nearestSlot(event.position);
    if (slot == drag->to)
        return;

    drag->to = slot;
    if (drag->movesSelection)
        refresh();
    else
        workspace.select(SlotRect::spanning(drag->from, slot));
}

void GridArea::mouseUp(const juce::MouseEvent& event)
{
    if (!drag || drag->finger != event.source)
        return;

    const auto distance = dragDistance();
    endDrag();
    if (distance != SlotDistance{})
        workspace.moveSelection(distance);
    refresh();
}

juce::MouseCursor GridArea::getMouseCursor()
{
    return workspace.isMoveMode() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor;
}

// How far the block has moved. It stops at the edges of the grid.
SlotDistance GridArea::dragDistance() const
{
    if (!drag || !drag->movesSelection)
        return {};
    return limitToGrid(workspace.selection(),
                       {.tracks = drag->to.track - drag->from.track, .steps = drag->to.step - drag->from.step});
}

void GridArea::endDrag()
{
    drag.reset();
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
    endDrag(); // The block being dragged is in the other pattern.
    refresh();
}

void GridArea::parentHierarchyChanged()
{
    auto* top = getTopLevelComponent();
    if (keySource == top)
        return;
    if (keySource)
        keySource->removeKeyListener(this);
    keySource = top;
    keySource->addKeyListener(this);
}

bool GridArea::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::escapeKey && drag) {
        endDrag();
        refresh();
        return true;
    }
    return grid::handleKey(key, workspace);
}

} // namespace iconsequence
