#include "SongStrip.h"

#include "core/edit/SongCommands.h"

#include <cmath>

namespace iconsequence::songs {

namespace {
// How far the mouse may slip during a click, and a finger during a tap.
constexpr int mouseSlip = 4;
constexpr int fingerSlip = 8;
constexpr int holdToLiftMilliseconds = 300;

// Near an end of the strip a dragged box scrolls it, faster the further out it is held.
constexpr int scrollingEdge = 24;
constexpr int fastestScroll = 40; // Units for each repeat
constexpr int dragRepeatMilliseconds = 16;

// STUB: the strip shows only the top pattern of each column, until the grid of four rows takes its place.
int topNumber(const Column& column)
{
    for (const auto& pattern : column.patterns)
        if (pattern)
            return shownNumber(*pattern);
    return 0;
}

} // namespace

// Holds the boxes that are in view, at their places in the whole row, and the one that is being dragged.
class SongStrip::Boxes final : public juce::Component, public juce::TooltipClient {
public:
    explicit Boxes(SongStrip& owner) : strip(owner)
    {
        lifted.setAlwaysOnTop(true);
        addChildComponent(lifted);
    }

    void makeEnoughFor(int visibleWidth)
    {
        const int partlyVisible = 2;
        while (inView.size() < visibleWidth / PositionBox::width + partlyVisible) {
            auto* box = inView.add(new PositionBox());
            box->onAccessiblePress = [this](int place) { strip.onTap(place); };
            addChildComponent(box);
        }
    }

    // Places that stay in view keep their box, so scrolling does not redraw them.
    PositionBox& boxFor(int place) { return *inView[place % inView.size()]; }
    int boxCount() const { return inView.size(); }

    juce::String getTooltip() override
    {
        const int x = getMouseXYRelative().x;
        return getLocalBounds().contains(x, 0) ? strip.tooltipFor(x / PositionBox::width) : juce::String();
    }
    void mouseDown(const juce::MouseEvent& event) override { strip.press(event); }
    void mouseDrag(const juce::MouseEvent& event) override { strip.drag(event); }
    void mouseUp(const juce::MouseEvent& event) override { strip.release(event); }

    PositionBox lifted;

private:
    SongStrip& strip;
    juce::OwnedArray<PositionBox> inView;
};

class SongStrip::Window final : public juce::Viewport {
public:
    explicit Window(SongStrip& owner) : strip(owner) {}

    void visibleAreaChanged(const juce::Rectangle<int>&) override { strip.scrolled(); }

private:
    SongStrip& strip;
};

SongStrip::SongStrip() : boxes(std::make_unique<Boxes>(*this)), window(std::make_unique<Window>(*this))
{
    setTitle("Song");
    const bool scrollsByWheelAndFinger = true;
    window->setScrollBarsShown(false, false, false, scrollsByWheelAndFinger);
    window->setWantsKeyboardFocus(false);
    window->setViewedComponent(boxes.get(), false);
    addAndMakeVisible(*window);
    for (auto* button : {&back, &forward}) {
        button->setRepeatSpeed(400, 200);
        addAndMakeVisible(button);
    }
    back.onClick = [this] { turnPage(-1); };
    forward.onClick = [this] { turnPage(1); };
}

SongStrip::~SongStrip() = default;

void SongStrip::resized()
{
    constexpr int smallGap = look::size::gap / 2;
    auto area = getLocalBounds();
    forward.setBounds(area.removeFromRight(look::size::touchTarget));
    area.removeFromRight(smallGap);
    back.setBounds(area.removeFromRight(look::size::touchTarget));
    area.removeFromRight(smallGap);
    boxes->makeEnoughFor(area.getWidth());
    window->setBounds(area);
    update();
}

void SongStrip::show(const StripState& next)
{
    const auto before = std::exchange(state, next);
    if (state.order != before.order || !areSamePlaces(state.order, before.order))
        letGo(); // The box in hand may be another position now.

    {
        const juce::ScopedValueSetter<bool> notThePerson{scrollsByItself, true};
        boxes->setSize(count() * PositionBox::width, PositionBox::height);
    }
    if (state.playing && !before.playing)
        followsPlaying = true;

    const auto placeOf = [](const StripState& strip) {
        return strip.playing ? std::optional(strip.playing->place) : std::nullopt;
    };
    const auto playingPlace = placeOf(state);
    const bool personWentElsewhere =
        state.shownPlace && state.shownPlace != before.shownPlace && state.shownPlace != playingPlace;
    if (personWentElsewhere)
        bringIntoView(*state.shownPlace, false);
    else if (playingPlace && playingPlace != placeOf(before) && followsPlaying)
        bringIntoView(*playingPlace, true);
    update();
}

bool SongStrip::isInView(int place) const
{
    const juce::Range box{place * PositionBox::width, (place + 1) * PositionBox::width};
    return juce::Range{window->getViewPositionX(), window->getViewPositionX() + window->getWidth()}.contains(box);
}

void SongStrip::bringIntoView(int place, bool withWhatComesNext)
{
    if (held || isInView(place))
        return;
    const int withOneBefore = (place - 1) * PositionBox::width;
    const int withOneAfter = (place + 2) * PositionBox::width - window->getWidth();
    const bool isToTheLeft = place * PositionBox::width < window->getViewPositionX();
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
    const int page = window->getWidth() - PositionBox::width; // One box stays, to keep your bearings.
    window->setViewPosition(window->getViewPositionX() + direction * page, 0);
}

void SongStrip::press(const juce::MouseEvent& event)
{
    const bool otherFingerIsDown = held && held->source != event.source && held->source.isDragging();
    if (otherFingerIsDown || !event.mods.isLeftButtonDown())
        return;
    letGo(); // In case the last release never arrived.

    const int place = event.x / PositionBox::width;
    if (event.x < 0 || place >= count())
        return;
    held = Press{.source = event.source,
                 .from = place,
                 .to = place,
                 .grabbedAt = event.position.x - static_cast<float>(place * PositionBox::width)};
    beginDragAutoRepeat(dragRepeatMilliseconds); // A box held still at the edge goes on scrolling.
}

void SongStrip::drag(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source || (!held->isLifted && !isReadyToLift(event)))
        return;
    held->isLifted = true;
    held->hasMoved = held->hasMoved || event.getDistanceFromDragStart() > mouseSlip;
    boxes->setViewportIgnoreDragFlag(true); // From here on a finger moves the box and not the strip.
    moveLiftedBox(event);
}

bool SongStrip::isReadyToLift(const juce::MouseEvent& event)
{
    const int distance = event.getDistanceFromDragStart();
    if (!isFinger(event))
        return distance > mouseSlip;
    if (distance > fingerSlip) { // A swipe. The window scrolls by itself.
        letGo();
        return false;
    }
    return event.getLengthOfMousePress() >= holdToLiftMilliseconds;
}

void SongStrip::moveLiftedBox(const juce::MouseEvent& event)
{
    const auto pointer = event.getEventRelativeTo(window.get()).position;
    window->autoScroll(juce::roundToInt(pointer.x), 0, scrollingEdge, fastestScroll);

    constexpr auto width = static_cast<float>(PositionBox::width);
    const auto left = static_cast<float>(window->getViewPositionX());
    const auto furthest = left + static_cast<float>(window->getWidth()) - width;
    const auto x = juce::jlimit(left, juce::jmax(left, furthest), left + pointer.x - held->grabbedAt);
    held->to = juce::jlimit(0, count() - 1, juce::roundToInt(x / width));

    auto face = faceAt(held->to);
    face.isGap = false;
    face.isLifted = true;
    boxes->lifted.show(face);
    boxes->lifted.setTopLeftPosition(juce::roundToInt(x), 0);
    boxes->lifted.setVisible(true);
    update();
}

void SongStrip::release(const juce::MouseEvent& event)
{
    if (!held || held->source != event.source)
        return;
    const auto done = *held;
    letGo();
    if (!done.hasMoved)
        onTap(done.from);
    else if (done.to != done.from)
        onMove(done.from, done.to);
}

void SongStrip::letGo()
{
    if (!held)
        return;
    held.reset();
    boxes->setViewportIgnoreDragFlag(false);
    boxes->lifted.setVisible(false);
    update();
}

void SongStrip::update()
{
    const int first = window->getViewPositionX() / PositionBox::width;
    for (int place = first; place < first + boxes->boxCount(); ++place) {
        auto& box = boxes->boxFor(place);
        const bool exists = place < count();
        if (exists) {
            box.show(faceAt(place));
            box.setTopLeftPosition(place * PositionBox::width, 0);
        }
        box.setVisible(exists);
    }
    const auto nothingThere = [](bool canScroll) {
        return canScroll ? std::nullopt : std::optional<juce::String>("There are no more positions this way.");
    };
    back.allowUnless(nothingThere(window->getViewPositionX() > 0));
    forward.allowUnless(nothingThere(window->getViewPositionX() + window->getWidth() < boxes->getWidth()));
}

BoxFace SongStrip::faceAt(int place) const
{
    // While a box is dragged, the others make room, as they will after the drop.
    const bool isDragging = held && held->isLifted;
    const int position = isDragging ? placeAfterMove(place, held->to, held->from) : place;
    const auto pattern = state.order[static_cast<size_t>(position)];

    BoxFace face{.place = place, .number = topNumber(pattern)};
    face.isShown = state.shownPlace == position;
    face.sharesShownPattern =
        !face.isShown && state.shownPlace && state.order[static_cast<size_t>(*state.shownPlace)] == pattern;
    if (state.playing && state.playing->place == position)
        face.playedSoFar = state.playing->soFar;
    face.isGap = isDragging && place == held->to;

    const auto mark = [&](const std::optional<PlaceRange>& range, BoxFace::Span span) {
        if (!range || !iconsequence::contains(*range, place))
            return;
        face.span = span;
        face.spanStarts = place == range->first;
        face.spanEnds = place == range->last;
    };
    mark(state.group, BoxFace::Span::group);
    mark(state.looped, BoxFace::Span::loop);
    return face;
}

juce::String SongStrip::tooltipFor(int place) const
{
    const auto pattern = state.order.at(static_cast<size_t>(place));
    auto text = "Position " + juce::String(place + 1) + " plays pattern " + patternName(topNumber(pattern)) +
                ". Tap to show it. Drag to move it.";
    if (const auto uses = std::ranges::count(state.order, pattern); uses > 1)
        text += " This pattern plays at " + juce::String(uses) + " positions. An edit changes them all.";
    return text;
}

} // namespace iconsequence::songs
