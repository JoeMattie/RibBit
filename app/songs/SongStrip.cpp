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

// The wheel, a finger and a drag can leave the song anywhere. Once it has been still for a moment, it glides on.
constexpr int stillMilliseconds = 150;
constexpr int glideMilliseconds = 16;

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

// Whether another column is on screen now, or the same one with other patterns, as after Undo or NEW in an empty slot.
bool showsSomethingElse(const StripState& now, const StripState& before)
{
    if (now.shownPlace != before.shownPlace)
        return true;
    const auto shown = [](const StripState& strip) {
        const auto place = static_cast<size_t>(strip.shownPlace);
        return place < strip.order.size() ? &strip.order[place] : nullptr;
    };
    const auto* current = shown(now);
    const auto* previous = shown(before);
    if (!current || !previous)
        return current != previous;
    return current->identity != previous->identity || *current != *previous;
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
        for (auto* box : std::initializer_list<juce::Component*>{&liftedColumn, &liftedSlot, &dropMark}) {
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
    void mouseDown(const juce::MouseEvent& event) override { strip.press(event); }
    void mouseDrag(const juce::MouseEvent& event) override { strip.drag(event); }
    void mouseUp(const juce::MouseEvent& event) override { strip.release(event); }

    ColumnBox liftedColumn;
    SlotBox liftedSlot;
    DropMark dropMark; // Above what is dragged, which would cover it.

private:
    SongStrip& strip;
    juce::OwnedArray<ColumnBox> inView;
};

class SongStrip::Window final : public juce::Viewport, public juce::Timer {
public:
    explicit Window(SongStrip& owner) : strip(owner) {}

    void visibleAreaChanged(const juce::Rectangle<int>&) override { strip.scrolled(); }
    void timerCallback() override { strip.glideToRest(); }
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& details) override
    {
        if (!event.mods.isMiddleButtonDown()) // A press on the wheel can turn it by a notch.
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
        const int first = row * tracksInPattern + 1;
        const juce::Rectangle place{0, topLeftOf({0, row}).y, rowNamesWidth, SlotBox::height};
        g.drawText(juce::String(first) + "-" + juce::String(first + tracksInPattern - 1), place,
                   juce::Justification::centred, false);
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
    columns->setSize(width, ColumnBox::height);
    scrollTo(scrolling().restAfter(position(), 0)); // The end may be elsewhere now.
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
    const bool personWentElsewhere = !state.keepsPlayingSectionInView && showsSomethingElse(state, before)
                                    && state.shownPlace != playingPlace;
    if (!state.staysAtSlot && !state.keepsPlayingSectionInView && state.copyStep == CopyStep::none)
        followedBeforeCopy.reset();
    if (state.copyStep == CopyStep::takeBack) { // It goes on as before the copy, and Stop does not scroll either.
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
        scrollingWay = held ? 0 : distance;
        followsPlaying = state.playing && isInView(state.playing->place);
        followedBeforeCopy.reset();
        columnForStop.reset();
        window->startTimer(stillMilliseconds);
    }
    update();
}

void SongStrip::glideToRest()
{
    if (held || window->isCurrentlyScrollingOnDrag())
        return;
    const int distance = scrolling().restAfter(position(), scrollingWay) - position();
    if (distance == 0)
        return window->stopTimer();
    const int atLeastOne = distance > 0 ? 1 : -1;
    const auto forStop = columnForStop;
    scrollTo(position() + distance / 3 + atLeastOne);
    columnForStop = forStop; // The glide only ends a scroll by hand, and that can have come before the copy.
    window->startTimer(glideMilliseconds);
}

void SongStrip::turnPage(int direction)
{
    scrollTo(scrolling().restAfterPage(position(), direction));
}

bool SongStrip::canTurnPage(int direction) const
{
    return scrolling().restAfterPage(position(), direction) != position();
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
    if (button == PressButton::middle)
        return part.row && canBeDragged(part) ? std::optional(PressKind::middleClick) : std::nullopt;
    const auto now = PressTime::of(event);
    if (part.row && event.mods.isPopupMenu()) // On a Mac also a click with Ctrl, which copies when it becomes a drag.
        return PressKind::rightClick;
    if (part.place >= count() || button != PressButton::left)
        return std::nullopt;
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
    letGo(); // In case the last release never arrived.
    const bool isPlainLeft = buttonOf(event) == PressButton::left && !event.mods.isAnyModifierKeyDown();
    if (isPlainLeft && hasMovedSincePress && event.getNumberOfClicks() > 1)
        return; // The other half of a double click, but something else lies under the pointer by now.
    hasMovedSincePress = false;

    const auto earlierClick = std::exchange(lastClick, std::nullopt);
    const auto part = partAt(event.position);
    const auto kind = kindOfPress(event, part, earlierClick);
    if (!kind)
        return;
    held = Press{.source = event.source,
                 .button = buttonOf(event),
                 .kind = *kind,
                 .from = part,
                 .to = part,
                 .selected = selectedSlot(),
                 .grabbedAt = event.position - topLeftOf(part).toFloat(),
                 .pressed = PressTime::of(event),
                 .skipsRightClick = *kind == PressKind::rightClick && isMeantForWhatIsGone(event, part)};
    beginDragAutoRepeat(dragRepeatMilliseconds); // What is held still at the edge goes on scrolling.
    listenForKeys(getCurrentlyFocusedComponent());
}

void SongStrip::drag(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source)
        return;
    held->hasLeft = held->hasLeft || !isOn(held->from, event.position);
    const int distance = event.getDistanceFromDragStart();
    if (!held->isLifted && !isReadyToLift(event)) {
        // A press that counts as a right click stays down and carries nothing, but from an empty slot it is no click
        // any more.
        if (held && held->kind == PressKind::rightClick && distance > (isFinger(event) ? fingerSlip : mouseSlip))
            held->hasMoved = true;
        return;
    }
    held->hasMoved = held->hasMoved || distance > mouseSlip;
    if (held->button == PressButton::right)
        return; // It carries nothing yet. All that has changed is that it is no click any more.
    if (!held->isLifted)
        lift(event.mods);
    columns->setViewportIgnoreDragFlag(true); // From here on a finger moves this and not the strip.
    moveWhatIsLifted(event);
}

bool SongStrip::isReadyToLift(const juce::MouseEvent& event)
{
    const int distance = event.getDistanceFromDragStart();
    if (isFinger(event) && distance > fingerSlip) { // A swipe. The window scrolls by itself.
        letGo();
        return false;
    }
    if (!canBeDragged(held->from))
        return false;
    return isFinger(event) ? event.getLengthOfMousePress() >= holdToLiftMilliseconds : distance > mouseSlip;
}

void SongStrip::lift(const juce::ModifierKeys& keys)
{
    held->isLifted = true;
    if (!held->from.row)
        return;
    held->action =
        held->kind == PressKind::secondPress ? DragAction::copy : dragActionWith(held->button, keys, state.dragAction);
    columns->updateMouseCursor();
}

// Coming back to where it was picked up changes nothing.
DropSign SongStrip::signForDrop() const
{
    if (held->changesNothing())
        return DropSign::none;
    if (held->action == DragAction::copy) // Between two columns, the plus is on the line.
        return held->hasRoom && !held->isBetween ? DropSign::copy : DropSign::none;
    return patternIn(slotOf(held->to)) ? DropSign::swap : DropSign::none;
}

juce::MouseCursor SongStrip::cursorNow() const
{
    if (!held || !held->isLifted || !held->from.row)
        return juce::MouseCursor::NormalCursor;
    return held->action == DragAction::copy ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor;
}

void SongStrip::moveWhatIsLifted(const juce::MouseEvent& event)
{
    // Before the song scrolls, because what lies under the pointer of the event moves along with it.
    const auto pointer = event.getEventRelativeTo(window.get()).position;
    window->autoScroll(juce::roundToInt(pointer.x), 0, scrollingEdge, fastestScroll);

    const auto left = static_cast<float>(window->getViewPositionX());
    const auto furthest = left + static_cast<float>(window->getWidth() - ColumnBox::width);
    const auto corner = pointer.translated(left, 0) - held->grabbedAt;
    const auto x = juce::jlimit(left, juce::jmax(left, furthest), corner.x);

    aimAtPointer(pointer);

    if (!held->from.row) {
        auto face = columnFace(held->to.place);
        for (auto& slot : face.slots)
            slot.isGap = false;
        face.isLifted = true;
        columns->liftedColumn.show(face);
        columns->liftedColumn.setTopLeftPosition(juce::roundToInt(x), 0);
        columns->liftedColumn.setVisible(true);
    } else {
        constexpr auto firstRow = static_cast<float>(NumberBox::height);
        constexpr auto lastRow = static_cast<float>(ColumnBox::height - SlotBox::height);
        const auto y = juce::jlimit(firstRow, lastRow, corner.y);
        auto face = slotFace(slotOf(held->to), slotOf(held->from));
        face.isGap = false;
        face.isLifted = true;
        face.sign = signForDrop();
        columns->liftedSlot.show(face);
        columns->liftedSlot.setTopLeftPosition(juce::Point{x, y}.roundToInt());
        columns->liftedSlot.setVisible(true);
        showWhereCopyLands();
    }
    update();
}

// The real pointer decides the way, and the place where it lands is limited to the strip.
void SongStrip::aimAtPointer(juce::Point<float> pointer)
{
    const auto left = static_cast<float>(window->getViewPositionX());
    if (!held->from.row) {
        const auto furthest = left + static_cast<float>(window->getWidth() - ColumnBox::width);
        const auto x = juce::jlimit(left, juce::jmax(left, furthest), pointer.x + left - held->grabbedAt.x);
        held->to = {juce::jlimit(0, count() - 1, nearest(x, ColumnBox::width)), std::nullopt};
        return;
    }
    constexpr auto firstRow = static_cast<float>(NumberBox::height);
    const auto inView = window->getViewArea().toFloat().withTop(firstRow);
    const auto real = juce::Point<float>{pointer.x + left, pointer.y};
    aimAt(real, {juce::jlimit(inView.getX(), inView.getRight() - 1, real.x),
                 juce::jlimit(inView.getY(), inView.getBottom() - 1, real.y)});
}

// The pointer decides, and not the pattern under it, which can be half a slot away.
void SongStrip::aimAt(juce::Point<float> pointer, juce::Point<float> landing)
{
    const auto way = pointer - (topLeftOf(held->from).toFloat() + held->grabbedAt);
    auto to = partAt(landing);
    auto border = borderAt(landing.x);
    if (std::abs(way.x) < reachOfStart) {
        to.place = held->from.place;
        border.reset();
        if (std::abs(way.y) < reachOfStart)
            to = held->from;
    }
    if (held->action == DragAction::move || border > count())
        border.reset();
    to.place = border.value_or(std::min(to.place, count()));

    if (std::exchange(held->to, to) == to && held->isBetween == border.has_value())
        return;
    held->isBetween = border.has_value();
    held->hasRoom = held->action == DragAction::move || held->changesNothing() ||
                    canCopyPattern(slotOf(held->from), copyTarget());
}

CopyTarget SongStrip::copyTarget() const
{
    return {slotOf(held->to), held->isBetween};
}

void SongStrip::showWhereCopyLands()
{
    auto& mark = columns->dropMark;
    const bool lands = held->action == DragAction::copy && held->hasRoom && !held->changesNothing();
    if (lands)
        mark.show(copyTarget());
    mark.setVisible(lands);
}

void SongStrip::release(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source)
        return;
    held->hasLeft = held->hasLeft || !isOn(held->from, event.position); // The release can be all that tells of it.
    if (held->isLifted)
        aimAtPointer(event.getEventRelativeTo(window.get()).position);
    const auto done = *held;
    letGo();
    finish(done, event);
}

void SongStrip::finish(const Press& done, const juce::MouseEvent& release)
{
    if (done.hasMoved) {
        if (!done.changesNothing())
            drop(done);
    } else if (done.kind == PressKind::tap || done.kind == PressKind::secondPress) {
        lastClick = Click{done.from, done.pressed};
        tap(done.from);
    } else if (done.kind == PressKind::rightClick && !done.hasLeft && !done.skipsRightClick) {
        rightClick(done, release);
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

void SongStrip::rightClick(const Press& done, const juce::MouseEvent& release)
{
    // All places behind the last column are the same one, because the song has no gaps.
    const OrderSlot slot{std::min(done.from.place, count()), *done.from.row};
    const auto pointer = placeOnStrip(release); // Before the columns move.
    const int positionBefore = position();
    const auto what = onRightClick(slot, done.selected);
    const bool isCopy = what == RightClicked::copied;
    if (isCopy) {
        columnForStop = identityAt(state.order, slot.place);
        showCopy(slot.place);
    }
    // A copy that has not moved the song still lies there, so the next right click can take it out.
    if (isCopy ? position() != positionBefore : what != RightClicked::nothing)
        lastRightClick = LastRightClick{what, slot.place, pointer, PressTime::of(release)};
}

void SongStrip::drop(const Press& done)
{
    if (!done.from.row)
        return onMoveColumn(done.from.place, done.to.place);
    if (done.action == DragAction::copy) // Also when there is no room. The message then says why.
        onCopyPattern(slotOf(done.from), {slotOf(done.to), done.isBetween});
    else
        onMovePattern(slotOf(done.from), slotOf(done.to));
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
    onScroll();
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

// While something is dragged, the rest already stands as it will after the drop.
ColumnFace SongStrip::columnFace(int place) const
{
    const bool isDragging = held && held->isLifted;
    const bool isColumnDragged = isDragging && !held->from.row;
    const int position =
        isColumnDragged && place < count() ? placeAfterMove(place, held->to.place, held->from.place) : place;

    ColumnFace face{.number = numberFace(place, position), .slots = {}};
    for (int row = 0; row < rowCount; ++row) {
        const OrderSlot here{place, row};
        auto& slot = face.slots[static_cast<size_t>(row)];
        if (!isDragging || isColumnDragged) {
            slot = slotFace(here, {position, row});
            slot.isGap = isColumnDragged && place == held->to.place;
        } else {
            const bool copies = held->action == DragAction::copy;
            const auto from = slotOf(held->from), to = slotOf(held->to);
            slot = slotFace(here, copies ? here : here == from ? to : (here == to ? from : here));
            const bool landsInSlot = !copies || (held->hasRoom && !held->changesNothing() && !held->isBetween);
            slot.isGap = here == to && landsInSlot;
            slot.isLit = slot.isGap && copies;
        }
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
    mark(state.group, NumberFace::Span::group);
    mark(state.looped, NumberFace::Span::loop);
    return face;
}

SlotFace SongStrip::slotFace(OrderSlot shownAt, OrderSlot slot) const
{
    SlotFace face{.slot = shownAt, .isInSong = shownAt.place < count()};
    face.isSelected = isSelected(slot);
    if (const auto pattern = patternIn(slot)) {
        face.number = shownNumber(*pattern);
        if (const auto gradient = gradientOf(*pattern); gradient.isValid())
            face.fill = patterns::fillWith(gradient, SlotBox::chip());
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
        return column + ". Tap to select all its patterns. Drag to move the column.";

    const auto slot = column + ", " + tracksOfRow(*part.row);
    const auto pattern = patternIn({part.place, *part.row});
    if (!pattern)
        return slot + ". No pattern plays here. Tap to select this place for NEW. "
                      "Right-click to put a copy of the selected pattern here.";

    const auto* dragging =
        state.dragAction == DragAction::copy ? "copy it." : "move it, with the middle button or Ctrl to copy it.";
    auto text = slot + ", pattern " + patternName(shownNumber(*pattern)) + ". Tap to select it. Drag to " + dragging +
                " Right-click to take it out.";
    std::ptrdiff_t uses = 0;
    for (const auto& other : state.order)
        uses += std::ranges::count(other.patterns, pattern);
    if (uses > 1)
        text += " This pattern plays in " + juce::String(static_cast<int>(uses)) + " places. An edit changes them all.";
    return text;
}

} // namespace iconsequence::songs
