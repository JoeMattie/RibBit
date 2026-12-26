#include "SongStrip.h"
#include "../patterns/PatternGradient.h"

#include <cmath>

namespace iconsequence::songs {

namespace {
// How far the mouse may slip during a click, and a finger during a tap.
constexpr int mouseSlip = 4;
constexpr int fingerSlip = 8;
constexpr int holdToLiftMilliseconds = 300;

// Near an end of the strip, what is dragged scrolls it, faster the further out it is held.
constexpr int scrollingEdge = 24;
constexpr int fastestScroll = 40; // Units for each repeat
constexpr int dragRepeatMilliseconds = 16;

constexpr int rowNamesWidth = 23;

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
        for (auto* box : std::initializer_list<juce::Component*>{&liftedColumn, &liftedSlot}) {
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
    }

    juce::String getTooltip() override { return strip.tooltipAt(getMouseXYRelative()); }
    void mouseDown(const juce::MouseEvent& event) override { strip.press(event); }
    void mouseDrag(const juce::MouseEvent& event) override { strip.drag(event); }
    void mouseUp(const juce::MouseEvent& event) override { strip.release(event); }

    ColumnBox liftedColumn;
    SlotBox liftedSlot;

private:
    SongStrip& strip;
    juce::OwnedArray<ColumnBox> inView;
};

class SongStrip::Window final : public juce::Viewport {
public:
    explicit Window(SongStrip& owner) : strip(owner) {}

    void visibleAreaChanged(const juce::Rectangle<int>&) override { strip.scrolled(); }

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
}

SongStrip::~SongStrip() = default;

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
    columns->makeEnoughFor(area.getWidth());
    window->setBounds(area);
    setWidthForSong();
    update();
}

// Behind the last column there is always room for one more, where a pattern can be dropped.
void SongStrip::setWidthForSong()
{
    const juce::ScopedValueSetter<bool> notThePerson{scrollsByItself, true};
    columns->setSize(std::max((count() + 1) * ColumnBox::width, window->getWidth()), ColumnBox::height);
}

void SongStrip::show(const StripState& next)
{
    const auto before = std::exchange(state, next);
    if (state.order != before.order || !areSamePlaces(state.order, before.order))
        letGo(); // What is in hand may be something else now.
    setWidthForSong();
    if (state.playing && !before.playing)
        followsPlaying = true;

    const auto placeOf = [](const StripState& strip) {
        return strip.playing ? std::optional(strip.playing->place) : std::nullopt;
    };
    const auto playingPlace = placeOf(state);
    const bool personWentElsewhere = state.shownPlace != before.shownPlace && state.shownPlace != playingPlace;
    if (personWentElsewhere)
        bringIntoView(state.shownPlace, false);
    else if (playingPlace && playingPlace != placeOf(before) && followsPlaying && !state.staysAtEmptySlot)
        bringIntoView(*playingPlace, true);
    update();
}

bool SongStrip::isInView(int place) const
{
    const juce::Range box{place * ColumnBox::width, (place + 1) * ColumnBox::width};
    return juce::Range{window->getViewPositionX(), window->getViewPositionX() + window->getWidth()}.contains(box);
}

void SongStrip::bringIntoView(int place, bool withWhatComesNext)
{
    if (held || isInView(place))
        return;
    const int withOneBefore = (place - 1) * ColumnBox::width;
    const int withOneAfter = (place + 2) * ColumnBox::width - window->getWidth();
    const bool isToTheLeft = place * ColumnBox::width < window->getViewPositionX();
    const juce::ScopedValueSetter<bool> notThePerson{scrollsByItself, true};
    window->setViewPosition(isToTheLeft || withWhatComesNext ? withOneBefore : withOneAfter, 0);
}

void SongStrip::scrolled()
{
    if (!scrollsByItself)
        followsPlaying = state.playing && isInView(state.playing->place);
    update();
}

void SongStrip::turnPage(int direction)
{
    const int page = window->getWidth() - ColumnBox::width; // One column stays, to keep your bearings.
    window->setViewPosition(window->getViewPositionX() + direction * page, 0);
}

bool SongStrip::canTurnPage(int direction) const
{
    return !isInView(direction < 0 ? 0 : count() - 1) && count() > 0;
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

juce::Point<int> SongStrip::topLeftOf(const Part& part)
{
    const int y = part.row ? NumberBox::height + *part.row * SlotBox::height : 0;
    return {part.place * ColumnBox::width, y};
}

bool SongStrip::canBeDragged(const Part& part) const
{
    return !part.row || patternIn({part.place, *part.row});
}

void SongStrip::press(const juce::MouseEvent& event)
{
    const bool otherFingerIsDown = held && held->source != event.source && held->source.isDragging();
    if (otherFingerIsDown || !event.mods.isLeftButtonDown())
        return;
    letGo(); // In case the last release never arrived.

    const auto part = partAt(event.position);
    if (part.place < 0 || part.place >= count())
        return;
    held = Press{
        .source = event.source, .from = part, .to = part, .grabbedAt = event.position - topLeftOf(part).toFloat()};
    beginDragAutoRepeat(dragRepeatMilliseconds); // What is held still at the edge goes on scrolling.
}

void SongStrip::drag(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source || (!held->isLifted && !isReadyToLift(event)))
        return;
    held->isLifted = true;
    held->hasMoved = held->hasMoved || event.getDistanceFromDragStart() > mouseSlip;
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

void SongStrip::moveWhatIsLifted(const juce::MouseEvent& event)
{
    const auto pointer = event.getEventRelativeTo(window.get()).position;
    window->autoScroll(juce::roundToInt(pointer.x), 0, scrollingEdge, fastestScroll);

    const auto left = static_cast<float>(window->getViewPositionX());
    const auto furthest = left + static_cast<float>(window->getWidth() - ColumnBox::width);
    const auto corner = pointer.translated(left, 0) - held->grabbedAt;
    const auto x = juce::jlimit(left, juce::jmax(left, furthest), corner.x);
    const int place = nearest(x, ColumnBox::width);

    if (!held->from.row) {
        held->to = {juce::jlimit(0, count() - 1, place), std::nullopt};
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
        held->to = {juce::jlimit(0, count(), place), nearest(y - firstRow, SlotBox::height)};
        const OrderSlot to{held->to.place, *held->to.row};
        auto face = slotFace(to, {held->from.place, *held->from.row});
        face.isGap = false;
        face.isLifted = true;
        columns->liftedSlot.show(face);
        columns->liftedSlot.setTopLeftPosition(juce::Point{x, y}.roundToInt());
        columns->liftedSlot.setVisible(true);
    }
    update();
}

void SongStrip::release(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source)
        return;
    const auto done = *held;
    letGo();
    if (!done.hasMoved)
        tap(done.from);
    else if (done.to != done.from)
        move(done.from, done.to);
}

void SongStrip::tap(const Part& part)
{
    if (part.row)
        onTapSlot({part.place, *part.row});
    else
        onTapNumber(part.place);
}

void SongStrip::move(const Part& from, const Part& to)
{
    if (from.row)
        onMovePattern({from.place, *from.row}, {to.place, *to.row});
    else
        onMoveColumn(from.place, to.place);
}

void SongStrip::letGo()
{
    if (!held)
        return;
    held.reset();
    columns->setViewportIgnoreDragFlag(false);
    columns->putDown();
    update();
}

void SongStrip::update()
{
    const int first = window->getViewPositionX() / ColumnBox::width;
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
            const OrderSlot from{held->from.place, *held->from.row}, to{held->to.place, *held->to.row};
            slot = slotFace(here, here == from ? to : (here == to ? from : here));
            slot.isGap = here == to;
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
        for (int row = 0; row < rowCount && !face.isSelected; ++row) {
            const OrderSlot other{state.shownPlace, row};
            face.sharesSelectedPattern |= isSelected(other) && patternIn(other) == pattern;
        }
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
        return slot + ". No pattern plays here. Tap to select this place for NEW.";

    auto text = slot + ", pattern " + patternName(shownNumber(*pattern)) + ". Tap to select it. Drag to move it.";
    std::ptrdiff_t uses = 0;
    for (const auto& other : state.order)
        uses += std::ranges::count(other.patterns, pattern);
    if (uses > 1)
        text += " This pattern plays in " + juce::String(static_cast<int>(uses)) + " places. An edit changes them all.";
    return text;
}

} // namespace iconsequence::songs
