#include "SongStrip.h"
#include "../patterns/PatternGradient.h"

#include <cmath>

namespace iconsequence::songs {

namespace {
// How far the mouse may slip during a click, and a finger during a tap.
constexpr int mouseSlip = 4;
constexpr int fingerSlip = 8;
constexpr int holdToLiftMilliseconds = 300;

// How far the second half of a double click may be from the first one. The same as in JUCE.
constexpr float reachOfDoubleClick = 8.0f;
// When a column has gone, the later ones move up. So long, a right click there may still be meant for what stood there.
constexpr int timeToSeeWhatMovedUp = 500;

// Near an end of the strip, what is dragged scrolls it, faster the further out it is held.
constexpr int scrollingEdge = 24;
constexpr int fastestScroll = 40; // Units for each repeat
constexpr int dragRepeatMilliseconds = 16;

bool hasBox(const std::optional<PatternBlock>& block)
{
    return block && (block->places.first != block->places.last || block->firstRow != block->lastRow);
}

constexpr int rowNamesWidth = 23;

// A copy that is dropped this close to where two columns meet gets one of its own between them. This is a fifth of a
// slot on either side.
constexpr float shareBetween = 0.2f;
constexpr float reachOfBorder = shareBetween * static_cast<float>(ColumnBox::width);

// So close to where it was picked up, a pattern stays in its slot, and one that goes up or down stays in its column.
// Otherwise a small movement near the rim of a slot would already change the song.
constexpr float reachOfStart = 9.0f;

// The place of the column that would come in here. Empty in the middle of a slot.
std::optional<int> borderAt(float x)
{
    constexpr auto width = static_cast<float>(ColumnBox::width);
    const auto place = std::round(x / width);
    return std::abs(x - place * width) < reachOfBorder ? std::optional(static_cast<int>(place)) : std::nullopt;
}

bool leavesPattern(const std::vector<Column>& order, const PatternBlock& erased)
{
    if (erased.places.first > 0 || erased.places.last < static_cast<int>(order.size()) - 1)
        return true;
    for (const auto& column : order)
        for (int row = 0; row < rowCount; ++row)
            if ((row < erased.firstRow || row > erased.lastRow) && column.at(row))
                return true;
    return false;
}

// Whether another column is on screen now, or the same one with other patterns, as after Undo or NEW in an empty slot.
// One that only has another number now has not been chosen.
bool showsSomethingElse(const StripState& now, const StripState& before)
{
    const auto shown = [](const StripState& strip) {
        const auto place = static_cast<size_t>(strip.shownPlace);
        return place < strip.order.size() ? &strip.order[place] : nullptr;
    };
    const auto* current = shown(now);
    const auto* previous = shown(before);
    if (!current || !previous)
        return current != previous;
    return current->identity != previous->identity || (now.isArranged && *current != *previous);
}

// The middle of a slot counts, so that a pattern lands where most of it is.
int nearest(float distance, int size)
{
    return juce::roundToInt(distance / static_cast<float>(size));
}
} // namespace

// Holds the columns that are in view, at their places in the whole song, and what is being dragged.
class SongStrip::Columns final : public juce::Component, public juce::TooltipClient {
public:
    explicit Columns(SongStrip& owner) : strip(owner)
    {
        for (auto* box : std::initializer_list<juce::Component*>{&confirmed, &blockFrame, &liftedColumn,
                                                                &liftedSlot, &dropMark}) {
            box->setAlwaysOnTop(true);
            addChildComponent(box);
        }
    }

    void makeEnoughFor(int visibleWidth)
    {
        const int partlyVisible = 2;
        while (inView.size() < visibleWidth / ColumnBox::width + partlyVisible) {
            auto* box = inView.add(new ColumnBox());
            box->number.onAccessiblePress = [this](int place) { strip.onTapNumber(place); };
            for (auto& slot : box->slots)
                slot.onAccessiblePress = [this](OrderSlot pressed) { strip.onTapSlot(pressed); };
            addAndMakeVisible(box);
        }
    }

    // Places that stay in view keep their box, so scrolling does not redraw them.
    ColumnBox& boxFor(int place) { return *inView[place % inView.size()]; }
    int boxCount() const { return inView.size(); }

    void putDown()
    {
        liftedColumn.setVisible(false);
        liftedSlot.setVisible(false);
        dropMark.setVisible(false);
    }

    juce::String getTooltip() override { return strip.tooltipAt(getMouseXYRelative()); }
    juce::MouseCursor getMouseCursor() override { return strip.cursorNow(); }
    void mouseMove(const juce::MouseEvent& event) override { strip.leaveWheelPattern(event.position); }
    void mouseExit(const juce::MouseEvent&) override { strip.leaveWheelPattern(std::nullopt); }
    void mouseDown(const juce::MouseEvent& event) override { strip.press(event); }
    void mouseDrag(const juce::MouseEvent& event) override { strip.drag(event); }
    void mouseUp(const juce::MouseEvent& event) override { strip.release(event); }

    BlockFrame confirmed, blockFrame;
    ColumnBox liftedColumn;
    SlotBox liftedSlot;
    DropMark dropMark; // Above what is dragged, which would cover it.

private:
    SongStrip& strip;
    juce::OwnedArray<ColumnBox> inView;
};

class SongStrip::Window final : public juce::Viewport {
public:
    explicit Window(SongStrip& owner) : strip(owner) {}

    void visibleAreaChanged(const juce::Rectangle<int>&) override { strip.scrolled(); }
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& details) override
    {
        if (event.mods.isMiddleButtonDown()) // A press on the wheel can turn it by a notch.
            return;
        if (!strip.turnWheelOnNumbers(event, details))
            Viewport::mouseWheelMove(event, details);
    }

private:
    SongStrip& strip;
};

SongStrip::SongStrip() : columns(std::make_unique<Columns>(*this)), window(std::make_unique<Window>(*this))
{
    setTitle("Song");
    const bool scrollsByWheelAndFinger = true;
    window->setScrollBarsShown(false, false, false, scrollsByWheelAndFinger);
    window->setWantsKeyboardFocus(false);
    window->setViewedComponent(columns.get(), false);
    addAndMakeVisible(*window);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

SongStrip::~SongStrip()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    stopListening();
}

void SongStrip::paint(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::tiny());
    for (int row = 0; row < rowCount; ++row) {
        const juce::Rectangle place{0, topLeftOf({0, row}).y, rowNamesWidth, SlotBox::height};
        g.drawText(rowLetter(row), place, juce::Justification::centred, false);
    }
}

void SongStrip::resized()
{
    const auto area = getLocalBounds().withTrimmedLeft(rowNamesWidth);
    const bool firstLayout = window->getWidth() == 0;
    columns->makeEnoughFor(area.getWidth());
    window->setBounds(area);
    setWidthForSong();
    if (firstLayout)
        bringIntoView(state.shownPlace, false);
    update();
}

// Behind the last column there is always room for one more, where a pattern can be dropped.
void SongStrip::setWidthForSong()
{
    const int width = std::max(scrolling().places * ColumnBox::width, window->getWidth());
    if (width == columns->getWidth())
        return;
    const juce::ScopedValueSetter<bool> notThePerson{scrollsByItself, true};
    columns->setSize(width, ColumnBox::height); // The window moves it only when it lies past the new end.
}

void SongStrip::show(const StripState& next)
{
    const auto before = std::exchange(state, next);
    if (state.order != before.order || !areSamePlaces(state.order, before.order)) {
        letGo(); // What is in hand may be something else now.
        lastClick.reset();
        lastRightClick.reset(); // It can be Undo, which brings it back under the pointer.
    }
    setWidthForSong();
    if (state.playing && !before.playing)
        followsPlaying = true;

    const auto placeOf = [](const StripState& strip) {
        return strip.playing ? std::optional(strip.playing->place) : std::nullopt;
    };
    const auto playingPlace = placeOf(state);
    const bool personWentElsewhere =
        !state.keepsPlayingSectionInView && showsSomethingElse(state, before) && state.shownPlace != playingPlace;
    if (!state.staysAtSlot && !state.keepsPlayingSectionInView && state.copyStep == CopyStep::none)
        followedBeforeCopy.reset();
    if (state.openSelection) {
        if (state.openSelection != before.openSelection)
            bringIntoView(state.openSelection->to.place, false);
    } else if (state.copyStep == CopyStep::takeBack) { // It goes on as before the copy, and Stop does not scroll either.
        followsPlaying = followedBeforeCopy.value_or(followsPlaying);
        columnForStop.reset();
    } else if (personWentElsewhere) {
        if (state.copyStep == CopyStep::place && !followedBeforeCopy)
            followedBeforeCopy = followsPlaying;
        followsPlaying = true;
        bringIntoView(state.shownPlace, false);
    } else if (playingPlace && playingPlace != placeOf(before) && followsPlaying && !state.staysAtSlot) {
        bringIntoView(*playingPlace, true);
    } else if (before.playing && !state.playing && before.keepsPlayingSectionInView &&
               columnForStop == identityAt(state.order, state.shownPlace)) {
        bringIntoView(state.shownPlace, false);
    }
    update();
}

Scrolling SongStrip::scrolling() const
{
    return {.places = count() + 1, .window = window->getWidth()};
}

int SongStrip::position() const
{
    return window->getViewPositionX();
}

void SongStrip::scrollTo(int newPosition)
{
    window->setViewPosition(newPosition, 0);
}

bool SongStrip::isInView(int place) const
{
    return scrolling().isWhole(place, position());
}

std::vector<PatternId> SongStrip::patternsInView() const
{
    std::vector<PatternId> patterns;
    const int width = window->getWidth();
    if (width <= 0)
        return patterns;
    const int left = position(), right = left + width;
    for (int place = left / ColumnBox::width; place < count(); ++place) {
        const int start = place * ColumnBox::width;
        if (start >= right)
            break;
        if (start + ColumnBox::width <= left)
            continue;
        const auto& column = state.order[static_cast<std::size_t>(place)];
        for (int row = 0; row < rowCount; ++row) {
            const auto pattern = column.at(row);
            if (pattern && std::ranges::find(patterns, *pattern) == patterns.end())
                patterns.push_back(*pattern);
        }
    }
    return patterns;
}

void SongStrip::showCopy(int place)
{
    if (!state.keepsPlayingSectionInView)
        bringIntoView(place, false);
}

void SongStrip::bringIntoView(int place, bool withWhatComesNext)
{
    if (held || window->getWidth() == 0)
        return;
    const juce::ScopedValueSetter<bool> notThePerson{scrollsByItself, true};
    scrollTo(scrolling().restToShow(place, position(), withWhatComesNext));
}

void SongStrip::scrolled()
{
    const int distance = position() - std::exchange(lastPosition, position());
    hasMovedSincePress = hasMovedSincePress || distance != 0;
    if (!scrollsByItself && distance != 0) {
        followsPlaying = state.playing && isInView(state.playing->place);
        followedBeforeCopy.reset();
        columnForStop.reset();
    }
    update();
}

void SongStrip::turnPage(int direction)
{
    scrollTo(scrolling().restAfterPage(position(), direction));
}

bool SongStrip::canTurnPage(int direction) const
{
    return scrolling().restAfterPage(position(), direction) != position();
}

void SongStrip::endWheelTurn()
{
    wheelRest.stopTimer();
    if (wheelRun && wheelRun->target && wheelRun->target->row)
        onEndPatternTurn();
    wheelRun.reset();
}

void SongStrip::wheelOutside(const juce::MouseEvent& event)
{
    if (event.originalComponent == window.get() || window->isParentOf(event.originalComponent))
        return;
    endWheelTurn();
    wheelRun.emplace().last = event.eventTime;
}

void SongStrip::leaveWheelPattern(std::optional<juce::Point<float>> point)
{
    if (!wheelRun || !wheelRun->target || !wheelRun->target->row || (point && isOn(*wheelRun->target, *point)))
        return;
    wheelRest.stopTimer();
    wheelRun->target.reset();
    onEndPatternTurn();
}

bool SongStrip::turnWheelOnNumbers(const juce::MouseEvent& inWindow, const juce::MouseWheelDetails& wheel)
{
    if (inWindow.mods.isAnyMouseButtonDown())
        return false; // It scrolls under what is being dragged.
    const auto part = partAt(inWindow.getEventRelativeTo(columns.get()).position);
    const auto pattern = part.row && !state.block && !state.group && selectedSlot() == slotOf(part)
                             ? patternIn(slotOf(part))
                             : std::nullopt;
    const auto rest = juce::RelativeTime::milliseconds(millisecondsUntilTurnEnds);
    if (!wheelRun || inWindow.eventTime - wheelRun->last > rest) {
        endWheelTurn();
        wheelRun.emplace();
        if (!part.row || pattern)
            wheelRun->target = part;
    } else if (wheelRun->target && wheelRun->target->row && (!pattern || part != *wheelRun->target)) {
        leaveWheelPattern(std::nullopt);
    }
    wheelRun->last = inWindow.eventTime;
    if (!wheelRun->target)
        return false;
    const auto& keys = inWindow.mods;
    if (wheel.isInertial || keys.isCtrlDown() || keys.isAltDown() || keys.isCommandDown())
        return true;
    if (wheelRun->target->row) {
        wheelRest.startTimer(millisecondsUntilTurnEnds);
        const int steps = wheelRun->notches.add(movementUp(wheel, keys), wheel.isSmooth);
        const int number = shownNumber(*pattern);
        const int next = std::clamp(number + steps, 0, mostPatterns - 1);
        if (number != next)
            onWheelPattern(slotOf(part), patternWithNumber(next));
        return true;
    }
    const auto reported = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
    const int notches = wheelRun->notches.add(reported, wheel.isSmooth);
    if (onTurnWheel(-notches) && notches != 0)
        bringIntoView(state.shownPlace, false); // It can be the column that plays, and cut off.
    return true;
}

SongStrip::Part SongStrip::partAt(juce::Point<float> point) const
{
    const int place = static_cast<int>(std::floor(point.x / static_cast<float>(ColumnBox::width)));
    const float underNumber = point.y - static_cast<float>(NumberBox::height);
    if (underNumber < 0)
        return {place, std::nullopt};
    const int row = static_cast<int>(underNumber / static_cast<float>(SlotBox::height));
    return {place, std::min(row, rowCount - 1)};
}

OrderSlot SongStrip::slotOf(const Part& part)
{
    return {part.place, *part.row};
}

// Not outside the strip, where a button that was pressed in it can be let go.
bool SongStrip::isOn(const Part& part, juce::Point<float> point) const
{
    return window->getViewArea().toFloat().contains(point) && partAt(point) == part;
}

juce::Point<int> SongStrip::topLeftOf(const Part& part)
{
    const int y = part.row ? NumberBox::height + *part.row * SlotBox::height : 0;
    return {part.place * ColumnBox::width, y};
}

bool SongStrip::canBeDragged(const Part& part) const
{
    return !part.row || patternIn({part.place, *part.row});
}

// None where a press does nothing.
std::optional<SongStrip::PressKind> SongStrip::kindOfPress(const juce::MouseEvent& event, const Part& part,
                                                           const std::optional<Click>& earlier) const
{
    if (part.place < 0)
        return std::nullopt;
    const auto button = buttonOf(event);
    if (part.row && event.source.isMouse() &&
        (button == PressButton::middle || (button == PressButton::left && event.mods.isCtrlDown())))
        return PressKind::editClick;
    if (button == PressButton::middle)
        return part.place < count() && canBeDragged(part) ? std::optional(PressKind::middleClick) : std::nullopt;
    const auto now = PressTime::of(event);
    if (part.row && event.mods.isPopupMenu())
        return PressKind::editClick;
    if (part.place >= count() && !part.row)
        return std::nullopt;
    if (button == PressButton::right)
        return PressKind::editClick;
    const bool isPlain = !event.mods.isAnyModifierKeyDown();
    const bool isSecond = isPlain && earlier && earlier->part == part && now.isSecondAfter(earlier->pressed);
    return isSecond ? PressKind::secondPress : PressKind::tap;
}

// Whether this right click is the second half of a double click that has taken something out or moved the song, or came
// too fast for the person to see that other columns lie here now.
bool SongStrip::isMeantForWhatIsGone(const juce::MouseEvent& event, const Part& part) const
{
    const auto now = PressTime::of(event);
    if (!lastRightClick || !now.isSoonAfter(lastRightClick->time))
        return false;
    if (placeOnStrip(event).getDistanceFrom(lastRightClick->pointer) < reachOfDoubleClick)
        return true;
    const bool isOnMovedUpColumn =
        lastRightClick->what == RightClicked::tookColumn && part.place >= lastRightClick->place && part.place < count();
    return isOnMovedUpColumn && (now.time - lastRightClick->time.time).inMilliseconds() <= timeToSeeWhatMovedUp;
}

juce::Point<float> SongStrip::placeOnStrip(const juce::MouseEvent& event) const
{
    return getLocalPoint(event.eventComponent, event.position);
}

void SongStrip::press(const juce::MouseEvent& event)
{
    const bool otherFingerIsDown = held && held->source != event.source && held->source.isDragging();
    if (otherFingerIsDown || !event.mods.isAnyMouseButtonDown())
        return;
    endWheelTurn();
    letGo(); // In case the last release never arrived.
    const bool isPlainLeft = buttonOf(event) == PressButton::left && !event.mods.isAnyModifierKeyDown();
    if (isPlainLeft && hasMovedSincePress && event.getNumberOfClicks() > 1)
        return; // The other half of a double click, but something else lies under the pointer by now.
    const bool hasScrolled = std::exchange(hasMovedSincePress, false);

    const auto earlierClick = std::exchange(lastClick, std::nullopt);
    const auto part = partAt(event.position);
    const auto keys = SelectionKeys::atPress(event, part.row && !state.openSelection && isRotateOn && isRotateOn());
    auto kind = part.row && keys.add && part.place >= 0 ? PressKind::tap : kindOfPress(event, part, earlierClick);
    if (!kind)
        return;
    if (kind == PressKind::secondPress && hasScrolled && !canBeDragged(part))
        kind = PressKind::tap; // The pointer has followed an empty slot, which is no double click.
    const bool inSelection = part.row && (state.block ? currentCells().contains(part.place, *part.row)
                                                      : selectedSlot() == slotOf(part));
    const bool inSelectMode = state.openSelection.has_value() && isPlainLeft && event.source.isMouse() &&
                              !isFinger(event) && part.row.has_value();
    held = Press{.source = event.source,
                 .button = buttonOf(event),
                 .kind = *kind,
                 .from = part,
                 .to = part,
                 .selected = selectedSlot(),
                 .rowAction = *kind == PressKind::secondPress ? earlierClick->rowAction : rowActionFor(part),
                 .grabbedAt = event.position - topLeftOf(part).toFloat(),
                 .dragStart = event.position,
                 .dragNow = event.position,
                 .pressed = PressTime::of(event),
                 .selectionKeys = state.openSelection ? SelectionKeys{} : keys,
                 .dragsSelection = !inSelectMode && isPlainLeft && event.source.isMouse() && !isFinger(event) &&
                                   *kind == PressKind::tap && inSelection,
                 .startedInSelectMode = inSelectMode,
                 .skipsRightClick = *kind == PressKind::editClick && isMeantForWhatIsGone(event, part),
                 .keys = CopyKeys{event.mods}};
    if (held->copiesSlot()) {
        if (hasBox(state.block)) {
            const auto& box = *state.block;
            held->stroke = boxStroke({box.places.first, box.firstRow, box.places.last - box.places.first + 1,
                                      box.lastRow - box.firstRow + 1},
                                     {part.place, *part.row}, {count(), rowCount});
        } else if (part.place < count() && !canBeDragged(part)) {
            held->stroke = EraseStroke{};
        }
    }
    beginDragAutoRepeat(dragRepeatMilliseconds); // What is held still at the edge goes on scrolling.
    listenForKeys(getCurrentlyFocusedComponent());
}

SongStrip::RowAction SongStrip::rowActionFor(const Part& part) const
{
    if (!part.row || !canBeDragged(part))
        return {};
    const auto slot = slotOf(part);
    if (!state.block && !state.group && selectedSlot() == slot)
        return {RowAction::repeat, blockBetween(slot, slot)};
    if (state.block && state.block->contains(slot)) {
        if (*state.block == blockBetween(slot, slot))
            return {};
        return {RowAction::erase, *state.block};
    }
    if (isSelected(slot) || (state.group && iconsequence::contains(*state.group, part.place)))
        return {};
    return {RowAction::erase, blockBetween(slot, slot)};
}

PatternBlock SongStrip::Press::sweptBlock(int columnCount) const
{
    auto block = rowAction.footprint;
    const int offset = to.place - from.place;
    block.places.first = std::max(0, block.places.first + std::min(0, offset));
    const int last = rowAction.kind == RowAction::erase ? columnCount - 1 : columnCount;
    block.places.last = std::min(last, block.places.last + std::max(0, offset));
    return block;
}

bool SongStrip::editsRow(const juce::MouseEvent& event)
{
    if (held->kind == PressKind::editRow)
        return true;
    if (held->kind != PressKind::secondPress || !held->source.isMouse() || isFinger(event) || held->isLifted ||
        held->rowAction.kind == RowAction::none || held->startsBoxDrag() || held->drawsBlock ||
        !canBeDragged(held->from))
        return false;
    const auto way = firstDirectionOf(event.position - event.mouseDownPosition);
    if (!way || *way == FirstDirection::upOrDown || partAt(event.position).row != held->from.row)
        return false;
    held->kind = PressKind::editRow;
    columns->updateMouseCursor();
    return true;
}

bool SongStrip::rotateDrag(const juce::MouseEvent& event)
{
    if (!held->selectionKeys.modifiedRotate() || held->drawsBlock || !state.block ||
        !state.block->contains(slotOf(held->from)))
        return false;
    const auto delta = event.position - held->dragStart;
    if (!held->firstWay)
        held->firstWay = firstDirectionOf(delta);
    if (!held->firstWay || held->firstWay == FirstDirection::upOrDown)
        return false;

    const auto box = cellBox(*state.block);
    const int steps = rotationSteps(delta.x, ColumnBox::width, box.getWidth());
    held->orderPreview = rotatedOrder(state.order, box, steps);
    return true;
}

void SongStrip::drag(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source)
        return;
    held->hasLeft = held->hasLeft || !isOn(held->from, event.position);
    if (rotateDrag(event))
        return update();
    useKeys(event.mods);
    if (held->button == PressButton::right)
        return dragByRightButton(event);
    if (editsRow(event)) {
        aimAtPointer(scrollAtEdge(event));
        return update();
    }
    if (drawsBlock(event))
        return drawBlock(event);
    const int distance = event.getDistanceFromDragStart();
    if (!held->isLifted && !isReadyToLift(event)) {
        // A right click, or the second click on an empty slot, stays down and carries nothing, but it is no click any
        // more.
        if (held && held->kind != PressKind::tap && distance > (isFinger(event) ? fingerSlip : mouseSlip))
            held->hasMoved = true;
        return;
    }
    held->hasMoved = held->hasMoved || distance > mouseSlip;
    if (!held->isLifted)
        lift();
    columns->setViewportIgnoreDragFlag(true); // From here on a finger moves this and not the strip.
    moveWhatIsLifted(event);
}

static juce::Point<float> strokePoint(juce::Point<float> point, int count)
{
    const float x = point.x / ColumnBox::width;
    const float y = (point.y - NumberBox::height) / SlotBox::height;
    return {std::clamp(x, 0.0f, std::nextafter(static_cast<float>(count), 0.0f)),
            std::clamp(y, 0.0f, std::nextafter(static_cast<float>(rowCount), 0.0f))};
}

// The pen and column numbers use the first direction.
void SongStrip::chooseByFirstWay(const juce::MouseEvent& event)
{
    if (held->copiesSlot()) {
        if (!held->hasMoved)
            return;
        if (held->stroke) {
            if (auto* repeats = std::get_if<BoxRepeats>(&*held->stroke)) {
                const auto end = repeats->end;
                repeats->extend(std::min(partAt(event.position).place, mostOrderEntries - 1));
                if (repeats->end != end)
                    held->orderPreview = previewRepeats(*repeats);
                return;
            }
            auto& erase = std::get<EraseStroke>(*held->stroke);
            const int limit = std::max(count(), held->from.place + 1);
            if (erase.cells.empty())
                erase.extend(strokePoint(topLeftOf(held->from).toFloat() + held->grabbedAt, limit));
            erase.extend(strokePoint(event.position, limit));
        } else if (!held->isLifted) {
            lift();
        }
        return;
    }
    const bool canBeClick = held->from.row && !held->hasMoved; // On a number, no click could change the song.
    if (held->firstWay || canBeClick)
        return;
    held->firstWay = firstDirectionOf(event.position - event.mouseDownPosition);
    if (!canBeDragged(held->from))
        return;
    if (held->firstWay == FirstDirection::right)
        lift();
    else if (held->firstWay == FirstDirection::upOrDown && held->from.row)
        held->number.emplace(shownNumber(*patternIn(slotOf(held->from))), event.mouseDownPosition.y);
}

void SongStrip::dragByRightButton(const juce::MouseEvent& event)
{
    held->hasMoved = held->hasMoved || event.getDistanceFromDragStart() > mouseSlip;
    chooseByFirstWay(event);
    if (held->stroke && held->hasMoved) {
        scrollAtEdge(event);
        update();
    } else if (drawsBlock(event)) {
        drawBlock(event);
    } else if (held->drawsGroup()) {
        aimAtPointer(scrollAtEdge(event));
        update();
    } else if (held->isLifted) {
        moveWhatIsLifted(event);
    } else if (held->number) {
        held->number->moveTo(event.position.y, event.mods.isShiftDown());
        update();
    }
}

// A Shift drag waits for another slot, just like a drag from an empty slot. A finger scrolls instead.
bool SongStrip::drawsBlock(const juce::MouseEvent& event)
{
    if (held->drawsBlock || held->copiesSlot() || held->button == PressButton::middle || !held->from.row ||
        isFinger(event))
        return held->drawsBlock;
    if (held->startsBoxDrag() || (!held->dragsSelection && !canBeDragged(held->from)))
        held->drawsBlock = partAt(event.position) != held->from;
    else
        held->drawsBlock = held->button == PressButton::right && held->firstWay == FirstDirection::left;
    return held->drawsBlock;
}

void SongStrip::drawBlock(const juce::MouseEvent& event)
{
    held->hasMoved = true;
    aimAtPointer(scrollAtEdge(event));
    update();
}

// Behind the last column there is nothing to hold.
std::optional<PatternBlock> SongStrip::blockDrawnBy(const Press& press) const
{
    const int columnSpan = std::max({count(), press.from.place + 1, press.to.place + 1});
    const auto places = middlesBetween(
        press.dragStart.x, press.dragNow.x, columnSpan,
        [](int place) { return (static_cast<float>(place) + 0.5f) * static_cast<float>(ColumnBox::width); },
        press.to.place);
    constexpr auto firstRow = static_cast<float>(NumberBox::height);
    const auto rows = middlesBetween(
        press.dragStart.y - firstRow, press.dragNow.y - firstRow, rowCount,
        [](int row) { return (static_cast<float>(row) + 0.5f) * static_cast<float>(SlotBox::height); },
        *press.to.row);
    if (places.first >= count())
        return std::nullopt;
    return PatternBlock{.places = {places.first, std::min(places.first + places.count - 1, count() - 1)},
                        .firstRow = rows.first,
                        .lastRow = rows.first + rows.count - 1};
}

bool SongStrip::isReadyToLift(const juce::MouseEvent& event)
{
    const int distance = event.getDistanceFromDragStart();
    if (isFinger(event) && distance > fingerSlip) { // A swipe. The window scrolls by itself.
        letGo();
        return false;
    }
    if (held->dragsSelection && !canBeDragged(held->from))
        return !held->startsBoxDrag() && partAt(event.position) != held->from;
    if (!canBeDragged(held->from) || (!isFinger(event) && held->startsBoxDrag()))
        return false;
    return isFinger(event) ? event.getLengthOfMousePress() >= holdToLiftMilliseconds : distance > mouseSlip;
}

void SongStrip::CopyKeys::update(const juce::ModifierKeys& keys)
{
    const int hadCloneKeys = std::exchange(cloneKeys, countCloneKeysDown(keys));
    const bool hadRepeat = std::exchange(asksForRepeat, keys.isShiftDown());
    if (cloneKeys > hadCloneKeys)
        latest = CopyOfPattern::withNewNumber;
    else if (asksForRepeat && !hadRepeat)
        latest = CopyOfPattern::withSameNumber;
}

std::optional<CopyOfPattern> SongStrip::CopyKeys::asked() const
{
    if (cloneKeys > 0 && asksForRepeat)
        return latest;
    if (cloneKeys > 0)
        return CopyOfPattern::withNewNumber;
    return asksForRepeat ? std::optional(CopyOfPattern::withSameNumber) : std::nullopt;
}

void SongStrip::lift()
{
    held->isLifted = true;
    const bool isPattern = held->from.row.has_value();
    if (isPattern && !held->copiesSlot() && state.block) {
        const auto box = selectedBlock(currentCells());
        if (box.contains(slotOf(held->from)) && (held->dragsSelection || patternsIn(state.order, box).size() > 1))
            held->box = box;
    }
    const bool clones = held->button == PressButton::middle ||
                        (isPattern && (held->kind == PressKind::secondPress || state.dragAction == DragAction::copy));
    if (held->button == PressButton::right)
        held->copiesWithoutKeys = CopyOfPattern::withSameNumber;
    else if (clones)
        held->copiesWithoutKeys = CopyOfPattern::withNewNumber;
    held->copies = copiesNow();
    columns->updateMouseCursor();
}

// Keys only count for a pattern under the left button. A drag right after a click on it always clones.
std::optional<CopyOfPattern> SongStrip::copiesNow() const
{
    const bool usesKeys =
        held->from.row && held->button == PressButton::left && held->kind != PressKind::secondPress;
    const auto asked = usesKeys ? held->keys.asked() : std::nullopt;
    return asked ? asked : held->copiesWithoutKeys;
}

void SongStrip::modifierKeysChanged(const juce::ModifierKeys& keys)
{
    if (held)
        useKeys(keys);
}

void SongStrip::useKeys(const juce::ModifierKeys& keys)
{
    held->keys.update(keys);
    if (!held->isLifted)
        return;
    const auto copies = copiesNow();
    if (std::exchange(held->copies, copies) == copies)
        return;
    aimAtPointer(held->pointer);
    // After aiming, because a box moves back into the grid as a whole, and what it was aimed at before can lie outside.
    held->hasRoom = hasRoomNow();
    showWhatIsLifted();
    columns->updateMouseCursor();
}

// Coming back to where it was picked up changes nothing.
DropSign SongStrip::signForDrop() const
{
    if (held->changesNothing())
        return DropSign::none;
    if (held->copies) // Between two columns, the plus is on the line.
        return held->hasRoom && !held->isBetween ? DropSign::copy : DropSign::none;
    return !held->isBetween && !held->box && patternIn(slotOf(held->to)) ? DropSign::swap : DropSign::none;
}

juce::MouseCursor SongStrip::cursorNow() const
{
    if (held && held->kind == PressKind::editRow)
        return held->rowAction.kind == RowAction::erase ? juce::MouseCursor::LeftRightResizeCursor
                                                        : juce::MouseCursor::CopyingCursor;
    if (!held || !held->isLifted)
        return juce::MouseCursor::NormalCursor;
    if (held->copies)
        return juce::MouseCursor::CopyingCursor;
    return held->from.row ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor;
}

// Returns the pointer in the window. It is taken before the song scrolls, because what lies under the pointer of the
// event moves along with it.
juce::Point<float> SongStrip::scrollAtEdge(const juce::MouseEvent& event)
{
    const auto pointer = event.getEventRelativeTo(window.get()).position;
    window->autoScroll(juce::roundToInt(pointer.x), 0, scrollingEdge, fastestScroll);
    return pointer;
}

void SongStrip::moveWhatIsLifted(const juce::MouseEvent& event)
{
    held->pointer = scrollAtEdge(event);
    aimAtPointer(held->pointer);
    showWhatIsLifted();
}

void SongStrip::showWhatIsLifted()
{
    const auto left = static_cast<float>(window->getViewPositionX());
    const auto furthest = left + static_cast<float>(window->getWidth() - ColumnBox::width);
    const auto corner = held->pointer.translated(left, 0) - held->grabbedAt;
    const auto x = juce::jlimit(left, juce::jmax(left, furthest), corner.x);

    if (!held->from.row) {
        columns->liftedColumn.show(liftedColumn());
        columns->liftedColumn.setTopLeftPosition(juce::roundToInt(x), 0);
        columns->liftedColumn.setVisible(true);
    } else {
        constexpr auto firstRow = static_cast<float>(NumberBox::height);
        constexpr auto lastRow = static_cast<float>(ColumnBox::height - SlotBox::height);
        const auto y = juce::jlimit(firstRow, lastRow, corner.y);
        auto face = slotFace(slotOf(held->to), slotOf(held->from));
        face.isGap = false;
        face.isLifted = true;
        face.copies = held->copies;
        face.sign = signForDrop();
        columns->liftedSlot.show(face);
        columns->liftedSlot.setTopLeftPosition(juce::Point{x, y}.roundToInt());
        columns->liftedSlot.setVisible(true);
    }
    showWhereItLands();
    update();
}

// A copy hangs on the pointer without what belongs to the column that stays, such as the frame.
ColumnFace SongStrip::liftedColumn() const
{
    const bool isCopy = held->copies.has_value();
    auto face = columnFace(isCopy ? held->from.place : held->to.place);
    if (isCopy) {
        const int inGroup = held->from.place - columnsToCopy(held->from.place).first;
        face.number = {.place = held->isBetween ? held->to.place + inGroup : held->from.place};
    }
    for (auto& slot : face.slots) {
        slot.isGap = false;
        slot.isSelected = slot.isSelected && !isCopy;
    }
    face.isLifted = true;
    face.copies = held->copies;
    return face;
}

// The number of one column in the selected group stands for all of them.
PlaceRange SongStrip::columnsToCopy(int place) const
{
    return state.group && iconsequence::contains(*state.group, place) ? *state.group : PlaceRange{place, place};
}

// The real pointer decides the way, and the place where it lands is limited to the strip.
void SongStrip::aimAtPointer(juce::Point<float> pointer)
{
    const auto left = static_cast<float>(window->getViewPositionX());
    if (held->drawsGroup()) {
        const auto x = juce::jlimit(0.0f, static_cast<float>(window->getWidth() - 1), pointer.x) + left;
        held->to.place = std::min(partAt({x, 0}).place, count() - 1);
        return;
    }
    if (!held->from.row && held->copies)
        return aimBetweenColumns(pointer.translated(left, 0));
    if (!held->from.row) {
        const auto furthest = left + static_cast<float>(window->getWidth() - ColumnBox::width);
        const auto x = juce::jlimit(left, juce::jmax(left, furthest), pointer.x + left - held->grabbedAt.x);
        held->to = {juce::jlimit(0, count() - 1, nearest(x, ColumnBox::width)), std::nullopt};
        return;
    }
    constexpr auto firstRow = static_cast<float>(NumberBox::height);
    const auto inView = window->getViewArea().toFloat().withTop(firstRow);
    const auto real = juce::Point<float>{pointer.x + left, pointer.y};
    const juce::Point landing{juce::jlimit(inView.getX(), inView.getRight() - 1, real.x),
                              juce::jlimit(inView.getY(), inView.getBottom() - 1, real.y)};
    if (held->kind == PressKind::editRow) {
        const int last = held->rowAction.kind == RowAction::erase ? count() - 1 : count();
        held->to.place = std::clamp(partAt(landing).place, 0, last);
        held->hasRoom = held->rowAction.kind != RowAction::erase || leavesPattern(state.order, held->sweptBlock(count()));
    } else if (held->drawsBlock) {
        held->to = partAt(landing);
        held->dragNow = inView.getConstrainedPoint(real);
    } else
        aimAt(real, landing);
}

// Whole columns never land on another one. They come in where the nearest two meet, or at an end of the song.
void SongStrip::aimBetweenColumns(juce::Point<float> pointer)
{
    const auto start = topLeftOf(held->from).toFloat() + held->grabbedAt;
    const bool isBetween = pointer.getDistanceFrom(start) >= reachOfStart;
    const auto inView = window->getViewArea().toFloat();
    const auto landing = juce::jlimit(inView.getX(), inView.getRight(), pointer.x);
    const auto to = isBetween ? Part{std::min(nearest(landing, ColumnBox::width), count()), std::nullopt} : held->from;
    if (std::exchange(held->to, to) == to && held->isBetween == isBetween)
        return;
    held->isBetween = isBetween;
    held->hasRoom = hasRoomNow();
}

// The whole box stops at the edges of the grid, with its empty slots. It can go behind the last column.
void SongStrip::keepBoxInSong(Part& to, bool isBetween) const
{
    const auto from = slotOf(held->from);
    const auto& box = *held->box;
    to.row = juce::jlimit(from.row - box.firstRow, from.row + rowCount - 1 - box.lastRow, *to.row);
    if (!isBetween)
        to.place = juce::jlimit(from.place - box.places.first, from.place - box.places.first + count(), to.place);
}

// Such as a pattern alone in its column that is moved right beside it, in the same row.
bool SongStrip::givesTheSameSong(const Part& to, bool isBetween) const
{
    if (!held->box && !isBetween)
        return false; // It is back where it began, or changes places with another one.
    const auto from = slotOf(held->from);
    const auto block = held->box ? *held->box : blockBetween(from, from);
    const auto after = moveBlock(state.order, block, cornerTarget(block, from, slotOf(to), isBetween)).order;
    return after == state.order && areSamePlaces(after, state.order); // The music goes along with a column.
}

// Where the corner of the box goes when the slot that was pressed goes there.
DropTarget SongStrip::cornerTarget(const PatternBlock& box, OrderSlot from, OrderSlot to, bool isBetween)
{
    const int row = to.row - from.row + box.firstRow;
    return {{isBetween ? to.place : to.place - from.place + box.places.first, row}, isBetween};
}

DropTarget SongStrip::boxTarget(const Press& press)
{
    return cornerTarget(*press.box, slotOf(press.from), slotOf(press.to), press.isBetween);
}

bool SongStrip::movesEmptySlot(const Press& drag) const
{
    return drag.dragsSelection && !drag.box && !canBeDragged(drag.from);
}

bool SongStrip::hasRoomNow() const
{
    if (held->changesNothing())
        return true;
    if (movesEmptySlot(*held))
        return !held->copies && canBeDragged(held->to);
    if (held->box)
        return canDropBlock(*held->box, boxTarget(*held), held->copies);
    if (!held->copies && !held->isBetween)
        return true;
    return held->from.row ? canDropPattern(slotOf(held->from), dropTarget(), held->copies)
                          : canCopyColumns(columnsToCopy(held->from.place), held->to.place, *held->copies);
}

// The pointer decides, and not the pattern under it, which can be half a slot away.
void SongStrip::aimAt(juce::Point<float> pointer, juce::Point<float> landing)
{
    const auto way = pointer - (topLeftOf(held->from).toFloat() + held->grabbedAt);
    auto to = partAt(landing);
    auto border = held->copiesSlot() || movesEmptySlot(*held) ? std::nullopt : borderAt(landing.x);
    if (!held->copiesSlot() && std::abs(way.x) < reachOfStart) {
        to.place = held->from.place;
        border.reset();
        if (std::abs(way.y) < reachOfStart)
            to = held->from;
    }
    if (border > count())
        border.reset();
    to.place = border.value_or(std::min(to.place, count()));
    if (held->box)
        keepBoxInSong(to, border.has_value());
    if (!held->copies && givesTheSameSong(to, border.has_value())) {
        to = held->from;
        border.reset();
    }

    if (std::exchange(held->to, to) == to && held->isBetween == border.has_value())
        return;
    held->isBetween = border.has_value();
    held->hasRoom = hasRoomNow();
}

DropTarget SongStrip::dropTarget() const
{
    return {slotOf(held->to), held->isBetween};
}

// A column that only moves needs no mark, because the others make room for it.
void SongStrip::showWhereItLands()
{
    auto& mark = columns->dropMark;
    const bool isBoxInSlots = held->box && !held->isBetween; // That has a frame of its own.
    const bool lands =
        held->hasRoom && !held->changesNothing() && !isBoxInSlots && (held->from.row || held->copies);
    if (lands && held->from.row)
        mark.show(dropTarget(), held->copies);
    else if (lands)
        mark.showColumns(held->to.place, *held->copies);
    mark.setVisible(lands);
}

void SongStrip::release(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source)
        return;
    if (rotateDrag(event)) {
        auto order = std::move(held->orderPreview);
        letGo();
        if (!order.empty())
            onRotate(order);
        return;
    }
    // The release can be all that tells of a way.
    held->hasLeft = held->hasLeft || !isOn(held->from, event.position);
    if (held->kind == PressKind::editClick)
        held->hasMoved = held->hasMoved || event.getDistanceFromDragStart() > mouseSlip;
    if (held->button == PressButton::right)
        chooseByFirstWay(event);
    useKeys(event.mods);
    if (editsRow(event) || drawsBlock(event) || held->isLifted || held->drawsGroup())
        aimAtPointer(event.getEventRelativeTo(window.get()).position);
    if (held->number)
        held->number->moveTo(event.position.y, event.mods.isShiftDown());
    const auto done = *held;
    letGo();
    finish(done, event);
}

CellSelection SongStrip::currentCells() const
{
    if (state.cells)
        return *state.cells;
    if (state.block)
        return CellSelection{cellBox(*state.block)};
    return CellSelection{{state.shownPlace, state.selectedRow.value_or(0), 1, 1}};
}

void SongStrip::finish(const Press& done, const juce::MouseEvent& release)
{
    if (done.stroke && done.hasMoved) {
        if (const auto* repeats = std::get_if<BoxRepeats>(&*done.stroke)) {
            if (repeats->end > repeats->source.getRight())
                onRepeatBox(*repeats);
        } else {
            onEraseStroke(std::get<EraseStroke>(*done.stroke));
        }
    } else if (done.kind == PressKind::editRow) {
        if (!done.hasRoom || done.to.place == done.from.place)
            return;
        if (done.rowAction.kind == RowAction::erase)
            onEraseRow(done.sweptBlock(count()));
        else
            onPaintRepeats(slotOf(done.from), done.to.place);
    } else if (done.drawsBlock) {
        if (const auto block = blockDrawnBy(done)) {
            auto cells = currentCells();
            const bool add = done.selectionKeys.extend && done.selectionKeys.add;
            cells.select(cellBox(*block), {std::min(done.from.place, count() - 1), *done.from.row}, add);
            onSelectCells(cells, !add);
        } else if (!done.selectionKeys.add) {
            onEndBlock();
        }
    } else if (done.drawsGroup()) {
        onSelectGroup(done.sweptPlaces());
    } else if (done.number) {
        if (done.number->isOther())
            drop(done);
    } else if (done.hasMoved) {
        if (!done.changesNothing())
            drop(done);
    } else if (done.from.row && (done.selectionKeys.extend || done.selectionKeys.add)) {
        if (done.from.place < count()) {
            auto cells = currentCells();
            cells.click({done.from.place, *done.from.row}, done.selectionKeys.extend, done.selectionKeys.add,
                        done.selectionKeys.rotateMode);
            onSelectCells(cells, false);
        }
    } else if (done.kind == PressKind::secondPress && !canBeDragged(done.from)) {
        if (!done.hasLeft)
            onDoubleClickEmpty({std::min(done.from.place, count()), *done.from.row});
    } else if (done.kind == PressKind::tap || done.kind == PressKind::secondPress) {
        const auto nextAction = done.kind == PressKind::secondPress ? rowActionFor(done.from) : done.rowAction;
        lastClick = Click{done.from, done.pressed, nextAction};
        tap(done.from);
    } else if (done.kind == PressKind::editClick && !done.from.row) {
        onEndBlock();
    } else if (done.kind == PressKind::editClick && !done.hasLeft) {
        const bool pasteAfterRemoval = done.copiesSlot() && lastRightClick &&
                                       lastRightClick->what != RightClicked::copied && !patternIn(slotOf(done.from));
        if (!done.skipsRightClick || pasteAfterRemoval)
            editClick(done, release);
    }
}

void SongStrip::tap(const Part& part)
{
    if (part.row)
        onTapSlot(slotOf(part));
    else
        onTapNumber(part.place);
    if (part.place == state.shownPlace) // It can have been on screen before, and cut off.
        bringIntoView(part.place, false);
}

void SongStrip::editClick(const Press& done, const juce::MouseEvent& release)
{
    // All places behind the last column are the same one, because the song has no gaps.
    const OrderSlot slot{std::min(done.from.place, count()), *done.from.row};
    const auto pointer = placeOnStrip(release); // Before the columns move.
    const int positionBefore = position();
    std::optional<CopyOfPattern> kind;
    if (done.source.isMouse())
        kind = done.copiesSlot() ? CopyOfPattern::withSameNumber : CopyOfPattern::withNewNumber;
    const auto what = onEditClick(slot, done.selected, kind);
    if (what == RightClicked::copiedBack)
        return;
    const bool isCopy = what == RightClicked::copied;
    if (isCopy) {
        columnForStop = identityAt(state.order, slot.place);
        showCopy(slot.place);
    }
    // Suppress a second click only if the copy moved another slot under the pointer.
    if (isCopy ? position() != positionBefore : what != RightClicked::nothing)
        lastRightClick = LastRightClick{what, slot.place, pointer, PressTime::of(release)};
}

void SongStrip::drop(const Press& done)
{
    const auto landing = identityAt(state.order, (done.from.row ? done.to : done.from).place);
    const bool isChanged = sendDrop(done);
    // Copies that come in between two columns are not a drop on the column that stood there. When one of them is
    // chosen, it comes into view anyway, because it is new.
    const bool isChosen = !done.isBetween && landing && landing == identityAt(state.order, state.shownPlace);
    if (!isChanged || !isChosen || state.keepsPlayingSectionInView)
        return;
    const bool plays = state.playing && state.playing->place == state.shownPlace;
    followsPlaying = followsPlaying || !plays; // As after a click, which does not make it follow what plays already.
    bringIntoView(state.shownPlace, false);
}

bool SongStrip::sendDrop(const Press& done)
{
    if (done.number)
        return onChangeNumber(slotOf(done.from), patternWithNumber(done.number->number()));
    if (done.box)
        return onDropBlock(*done.box, boxTarget(done), done.copies);
    // Copies are asked for also when there is no room. The message then says why.
    if (!done.from.row)
        return done.copies ? onCopyColumns(columnsToCopy(done.from.place), done.to.place, *done.copies)
                           : onMoveColumn(done.from.place, done.to.place);
    if (movesEmptySlot(done))
        return done.hasRoom && onDropPattern(slotOf(done.to), {slotOf(done.from), false}, std::nullopt);
    return onDropPattern(slotOf(done.from), {slotOf(done.to), done.isBetween}, done.copies);
}

// A key goes to the part with the focus first, and an open panel would take Escape there and close. What nothing takes
// comes to the whole window, also when no part has the focus. In both, the listener that came last is asked first.
void SongStrip::listenForKeys(juce::Component* focused)
{
    stopListening();
    keySources = {focused, getTopLevelComponent()};
    for (auto& source : keySources)
        if (source != nullptr)
            source->addKeyListener(this);
}

void SongStrip::stopListening()
{
    for (auto& source : keySources)
        if (source != nullptr)
            source->removeKeyListener(this);
    keySources = {};
}

// Tab, or another finger, can move the focus into a panel while something is being dragged.
void SongStrip::globalFocusChanged(juce::Component* focused)
{
    if (held)
        listenForKeys(focused);
}

bool SongStrip::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    // Only the key code counts, because Ctrl may still be held from the drag.
    if (!held || !key.isKeyCode(juce::KeyPress::escapeKey))
        return false;
    letGo();
    return true;
}

void SongStrip::letGo()
{
    if (!held)
        return;
    held.reset();
    stopListening();
    columns->setViewportIgnoreDragFlag(false);
    columns->putDown();
    columns->updateMouseCursor();
    update();
}

void SongStrip::update()
{
    const int first = position() / ColumnBox::width;
    for (int place = first; place < first + columns->boxCount(); ++place) {
        auto& box = columns->boxFor(place);
        box.show(columnFace(place));
        box.setTopLeftPosition(place * ColumnBox::width, 0);
    }
    showBox();
    onScroll();
}

void SongStrip::showBox()
{
    const auto show = [&](const std::optional<PatternBlock>& block, BlockFrame::Look look) {
        if (block)
            columns->blockFrame.show(*block, look, selectorColour, block->cells);
        columns->blockFrame.setVisible(block.has_value());
    };
    const bool adding = held && held->drawsBlock && held->selectionKeys.extend && held->selectionKeys.add;
    columns->confirmed.setVisible(adding);
    if (adding) {
        const auto cells = currentCells();
        columns->confirmed.show(patternBlock(cells.bounds()), BlockFrame::Look::done, selectorColour, cells);
    }
    if (held && held->drawsBlock)
        return show(blockDrawnBy(*held), BlockFrame::Look::drawn);
    if (state.openSelection)
        return show(blockBetween(state.openSelection->from, state.openSelection->to), BlockFrame::Look::drawn);
    if (held && held->stroke && held->hasMoved) {
        const bool erasing = std::holds_alternative<EraseStroke>(*held->stroke);
        const auto frame = strokeFrame(*held->stroke, static_cast<int>(held->orderPreview.size()));
        if (!frame.isEmpty())
            return show(PatternBlock{{frame.getX(), frame.getRight() - 1}, frame.getY(), frame.getBottom() - 1},
                        erasing ? BlockFrame::Look::erased : BlockFrame::Look::repeated);
    }
    if (held && held->kind == PressKind::editRow && held->rowAction.kind == RowAction::repeat &&
        held->from.place != held->to.place) {
        auto block = held->sweptBlock(count());
        if (held->from.place < held->to.place)
            ++block.places.first;
        else
            --block.places.last;
        return show(block, BlockFrame::Look::repeated);
    }
    if (!held || !held->isLifted || !held->box) {
        if (!state.cells || !state.cells->hasGaps())
            return show(state.block, BlockFrame::Look::done);
        columns->blockFrame.show(patternBlock(state.cells->bounds()), BlockFrame::Look::done, selectorColour, state.cells);
        columns->blockFrame.setVisible(true);
        return;
    }
    const bool landsInSlots = held->hasRoom && !held->isBetween;
    const auto look = !held->copies                                      ? BlockFrame::Look::moved
                      : *held->copies == CopyOfPattern::withNewNumber ? BlockFrame::Look::cloned
                                                                      : BlockFrame::Look::repeated;
    show(landsInSlots ? std::optional(held->box->movedTo(boxTarget(*held).slot)) : std::nullopt, look);
}

std::optional<PatternId> SongStrip::patternIn(OrderSlot slot) const
{
    return slot.place < count() ? state.order[static_cast<size_t>(slot.place)].at(slot.row) : std::nullopt;
}

std::optional<OrderSlot> SongStrip::selectedSlot() const
{
    return state.selectedRow ? std::optional(OrderSlot{state.shownPlace, *state.selectedRow}) : std::nullopt;
}

bool SongStrip::isSelected(OrderSlot slot) const
{
    if (slot.place != state.shownPlace)
        return false;
    return state.selectedRow ? *state.selectedRow == slot.row : patternIn(slot).has_value();
}

// Where the pattern stands now that a slot will show after the drop of the one that is being dragged.
OrderSlot SongStrip::whatComesTo(OrderSlot here) const
{
    const auto from = slotOf(held->from), to = slotOf(held->to);
    if (!held->hasRoom)
        return here;
    const OrderSlot nothing{count(), here.row}; // As behind the last column.
    if (held->box) {
        const OrderSlot source{here.place - to.place + from.place, here.row - to.row + from.row};
        const bool lands = !held->isBetween && held->box->contains(source) && patternIn(source);
        return lands ? source : !held->copies && held->box->contains(here) ? nothing : here;
    }
    if (held->copies)
        return here;
    if (held->isBetween)
        return here == from ? nothing : here;
    return here == from ? to : (here == to ? from : here);
}

// While something is dragged, the rest already stands as it will after the drop.
ColumnFace SongStrip::columnFace(int place) const
{
    const bool isDragging = held && held->isLifted;
    const bool isPatternDragged = isDragging && held->from.row;
    const bool isColumnMoved = isDragging && !held->from.row && !held->copies;
    const int position =
        isColumnMoved && place < count() ? placeAfterMove(place, held->to.place, held->from.place) : place;

    const auto* stroke = held && held->stroke ? &*held->stroke : nullptr;
    const auto* erase = std::get_if<EraseStroke>(stroke);
    ColumnFace face{.number = numberFace(place, position), .slots = {}};
    for (int row = 0; row < rowCount; ++row) {
        const OrderSlot here{place, row};
        auto& slot = face.slots[static_cast<size_t>(row)];
        if (erase && erase->cells.contains({place, row})) {
            slot = slotFace(here, {count(), row});
        } else if (held && held->kind == PressKind::editRow && held->hasRoom && held->from.place != held->to.place &&
            held->sweptBlock(count()).contains(here)) {
            const OrderSlot empty{count(), row};
            slot = slotFace(here, held->rowAction.kind == RowAction::erase ? empty : slotOf(held->from));
            slot.isSelected = isSelected(here);
        } else if (!isPatternDragged) {
            slot = slotFace(here, {position, row});
            slot.isGap = isColumnMoved && place == held->to.place;
        } else {
            slot = slotFace(here, whatComesTo(here));
            if (held->box) // The frame does not go along.
                slot.isSelected = isSelected(here);
            const bool landsInSlot = !held->isBetween && (!held->copies || (held->hasRoom && !held->changesNothing()));
            slot.isGap = here == slotOf(held->to) && landsInSlot;
            slot.copies = slot.isGap ? held->copies : std::nullopt;
        }
        if (state.cells)
            slot.isSelected = false;
        if (slot.isSelected)
            slot.selectorColour = selectorColour;
    }
    return face;
}

NumberFace SongStrip::numberFace(int place, int position) const
{
    NumberFace face{.place = place, .isInSong = place < count()};
    face.isShown = state.shownPlace == position;
    face.isSelected = face.isShown && !state.selectedRow;
    if (state.playing && state.playing->place == position)
        face.playedSoFar = state.playing->soFar;
    const auto mark = [&](const std::optional<PlaceRange>& range, NumberFace::Span span) {
        if (!range || !iconsequence::contains(*range, place))
            return;
        face.span = span;
        face.spanStarts = place == range->first;
        face.spanEnds = place == range->last;
    };
    if (held && held->drawsGroup()) {
        // As it will be when the button is let go. Loop repeats the group then.
        mark(held->sweptPlaces(), state.looped ? NumberFace::Span::loop : NumberFace::Span::group);
        return face;
    }
    mark(state.group, NumberFace::Span::group);
    mark(state.looped, NumberFace::Span::loop);
    return face;
}

SlotFace SongStrip::slotFace(OrderSlot shownAt, OrderSlot slot) const
{
    SlotFace face{.slot = shownAt, .isInSong = shownAt.place < count()};
    face.isSelected = isSelected(slot);
    const bool changesNumber = held && held->number && slot == slotOf(held->from);
    auto pattern = patternIn(slot);
    if (changesNumber)
        pattern = patternWithNumber(held->number->number());
    else if (held && slot.place < std::ssize(held->orderPreview))
        pattern = held->orderPreview.at(static_cast<std::size_t>(slot.place)).at(slot.row);
    if (pattern) {
        face.number = shownNumber(*pattern);
        if (const auto gradient = gradientOf(*pattern); gradient.isValid())
            face.fill = patterns::fillWith(gradient, SlotBox::chip());
        face.metal = metalOf(*pattern);
        face.glass = glassOf(*pattern);
    }
    return face;
}

juce::String SongStrip::tooltipAt(juce::Point<int> point) const
{
    const auto part = partAt(point.toFloat());
    if (part.place < 0 || part.place >= count())
        return {};
    const auto column = "Column " + juce::String(part.place + 1);
    if (!part.row)
        return column + ". Tap to select all its patterns. Drag to move the column, or with the middle button to clone "
                        "it. Drag with the right button to the right to repeat it, or to the left to select a group.";

    const auto slot = column + ", " + tracksOfRow(*part.row);
    const auto pattern = patternIn({part.place, *part.row});
    const bool isInBox = state.block && state.block->contains({part.place, *part.row});
    const juce::String rightDrag = hasBox(state.block)
        ? (isInBox ? "Right-drag to the right to repeat the box." : "Right-drag to erase with the size of the box.")
        : (pattern ? "Right-drag to repeat this pattern in another slot." : "Right-drag onto a pattern to remove it.");
    if (!pattern)
        return slot + ". No pattern plays here. Tap to select this place, or tap twice to put a new pattern here. "
                      "Right-click to repeat the selection here. Shift-drag to draw a box around "
                      "patterns. " + rightDrag;

    const juce::String dragged = isInBox ? "all patterns in the box" : "it", them = isInBox ? "them" : "it";
    const auto dragging = state.dragAction == DragAction::copy
                              ? "clone " + dragged
                              : "move " + dragged + ", with Ctrl or the middle button to clone " + them;
    auto text = slot + ", pattern " + patternName(shownNumber(*pattern)) + ". Tap to select it. Drag to " +
                dragging + ". Press Shift during the drag to repeat " + them + ". Shift-drag to draw a box." +
                " Right-click to remove this pattern from this slot. " +
                rightDrag;
    std::ptrdiff_t uses = 0;
    for (const auto& other : state.order)
        uses += std::ranges::count(other.patterns, pattern);
    if (uses > 1)
        text += " This pattern plays in " + juce::String(static_cast<int>(uses)) + " places. An edit changes them all.";
    return text;
}

} // namespace iconsequence::songs
