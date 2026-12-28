#include "EffectShelf.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace iconsequence::mixer {

namespace {
constexpr int spaceBetweenPlaces = 8;
constexpr int narrowestEmpty = 56, widestEmpty = 150;
constexpr int barHeight = 12, spaceAboveBar = 3;
constexpr float glideMilliseconds = 200;

void keepPressesOnControls(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (dynamic_cast<juce::Button*>(child) != nullptr || dynamic_cast<juce::Slider*>(child) != nullptr)
            child->setViewportIgnoreDragFlag(true);
        else
            keepPressesOnControls(*child);
    }
}

std::optional<size_t> onlyChange(const EffectPlaces& before, const EffectPlaces& now)
{
    const auto change = std::ranges::mismatch(before, now);
    if (change.in1 == before.end() || !std::equal(change.in1 + 1, before.end(), change.in2 + 1))
        return std::nullopt;
    return static_cast<size_t>(change.in1 - before.begin());
}
} // namespace

PlacesOnShelf placesOnShelf(const std::vector<std::optional<int>>& widths, int room)
{
    const auto count = static_cast<int>(widths.size());
    auto empty = static_cast<int>(std::ranges::count_if(widths, [](const auto& width) { return !width; }));
    auto left = std::accumulate(widths.begin(), widths.end(), room - spaceBetweenPlaces * (count - 1),
                                [](int rest, const auto& width) { return rest - width.value_or(0); });
    PlacesOnShelf places;
    int x = 0;
    for (const auto& width : widths) {
        const int own = width ? *width : std::clamp(left / empty, narrowestEmpty, widestEmpty);
        if (!width) {
            left -= own;
            --empty;
        }
        places.push_back(juce::Range<int>::withStartAndLength(x, own));
        x += own + spaceBetweenPlaces;
    }
    return places;
}

EffectShelf::EffectShelf(WidthOf widthOfKind) : widthOf(std::move(widthOfKind))
{
    constexpr bool vertically = false, horizontally = true;
    setScrollBarsShown(vertically, horizontally);
    setScrollBarThickness(barHeight);
    setScrollOnDragMode(ScrollOnDragMode::all);
    setWantsKeyboardFocus(false); // The controls have it, and the shelf follows them.
    row.addMouseListener(this, true);
    setViewedComponent(&row, false);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

EffectShelf::~EffectShelf()
{
    onSlide = [] {}; // An empty shelf is at 0, and that is nothing to remember.
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    row.removeMouseListener(this);
    setViewedComponent(nullptr, false);
}

void EffectShelf::add(EffectCard& card)
{
    cards.push_back(&card);
    row.addAndMakeVisible(card);
    keepPressesOnControls(card);
    for (const auto& each : card.boxes())
        each.box.leavesWheel = [this](const auto& event, const auto& wheel) {
            constexpr bool isOverSlider = true;
            return slidesWith(event, wheel, isOverSlider);
        };
}

void EffectShelf::show(const EffectPlaces& effects, ChangedBy by)
{
    const auto before = std::exchange(shown, effects);
    const auto place = onlyChange(before, shown);
    const bool hasNewKind = !std::ranges::equal(before, shown, {}, kindOf, kindOf);
    if (hasNewKind)
        arrange();
    if (!place || places.empty())
        return;
    if (hasNewKind)
        slideTo(positionToShow(*place));
    else if (by == ChangedBy::elsewhere)
        glideTo(*place);
}

void EffectShelf::arrange()
{
    if (getWidth() == 0)
        return;
    for (size_t place = 0; place < cards.size(); ++place)
        cards[place]->setVisible(!only || place == only->place); // The keyboard cannot reach the others then.
    if (only) {
        row.setSize(getWidth(), getHeight());
        cards[only->place]->setBounds(row.getLocalBounds().withWidth(only->width));
        return;
    }
    std::vector<std::optional<int>> widths;
    for (const auto& effect : shown) {
        const auto* kind = kindOf(effect);
        widths.push_back(kind != nullptr ? std::optional{widthOf(*kind)} : std::nullopt);
    }
    if (std::exchange(places, placesOnShelf(widths, getWidth())) != places)
        letGoOfSliders();
    const int end = places.back().getEnd();
    row.setSize(end, end > getWidth() ? getHeight() - barHeight - spaceAboveBar : getHeight());
    for (size_t place = 0; place < cards.size(); ++place)
        cards[place]->setBounds(places[place].getStart(), 0, places[place].getLength(), row.getHeight());
}

void EffectShelf::showOnly(size_t place)
{
    endSlide();
    letGoOfSliders();
    only = Only{place, places[place].getLength(), position()};
    setScrollOnDragMode(ScrollOnDragMode::never);
    arrange();
}

void EffectShelf::showAll()
{
    endSlide();
    const auto alone = std::exchange(only, std::nullopt);
    arrange();
    slideTo(alone->position);
    slideTo(positionToShow(alone->place)); // Undo may have put something before it.
}

// JUCE ends the momentum of a drag only when its bar is pressed. So this says that it was.
void EffectShelf::endSlide()
{
    glideStep.stopTimer();
    auto& bar = getHorizontalScrollBar();
    const auto now = juce::Time::getCurrentTime();
    Viewport::mouseDown(
        {juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, &bar, &bar, now, {}, now, 1, false});
}

void EffectShelf::resized()
{
    Viewport::resized();
    arrange();
    if (positionToCome && getWidth() > 0)
        slideTo(*std::exchange(positionToCome, std::nullopt));
}

void EffectShelf::slideTo(int newPosition)
{
    glideStep.stopTimer();
    if (getWidth() == 0)
        positionToCome = newPosition;
    else
        setViewPosition(newPosition, 0);
}

int EffectShelf::positionToShow(size_t place) const
{
    if (only)
        return position();
    const auto wanted = places[place];
    const auto inView = juce::Range<int>::withStartAndLength(position(), getWidth());
    if (wanted.getStart() < inView.getStart() || wanted.getLength() > getWidth())
        return wanted.getStart();
    return wanted.getEnd() > inView.getEnd() ? wanted.getEnd() - getWidth() : position();
}

void EffectShelf::glideTo(size_t place)
{
    if (places.empty() || positionToShow(place) == position())
        return;
    gliding = {position(), positionToShow(place), juce::Time::getMillisecondCounter()};
    glideStep.startTimerHz(60);
}

// Quickly at first, and slower towards the end.
void EffectShelf::glide()
{
    const auto passed = static_cast<float>(juce::Time::getMillisecondCounter() - gliding.began);
    const auto left = 1.0f - std::min(passed / glideMilliseconds, 1.0f);
    setViewPosition(gliding.to - juce::roundToInt(static_cast<float>(gliding.to - gliding.from) * left * left), 0);
    if (passed >= glideMilliseconds)
        glideStep.stopTimer();
}

void EffectShelf::visibleAreaChanged(const juce::Rectangle<int>&)
{
    if (getWidth() == 0 || std::exchange(lastPosition, position()) == position())
        return;
    letGoOfSliders();
    onSlide();
}

// One that moves away below a hand would jump, because the hand is then somewhere else on it.
void EffectShelf::letGoOfSliders()
{
    for (auto* card : cards)
        card->forgetInput();
}

// The keyboard

void EffectShelf::mouseDown(const juce::MouseEvent& event)
{
    glideStep.stopTimer();
    if (!only) // Not before, or a hand that was down when the others came back would take them along.
        setScrollOnDragMode(ScrollOnDragMode::all);
    Viewport::mouseDown(event);
    pressed = event.eventComponent;
}

// This comes a moment after the change. A press does not slide the shelf, or its control would leave the pointer.
void EffectShelf::globalFocusChanged(juce::Component* focused)
{
    if (focused == nullptr)
        return; // It comes back to the same place when another program was in front.
    const bool hasMoved = followed != focused;
    const bool isByPress = pressed == focused;
    followed = focused;
    pressed = nullptr;
    const auto card = std::ranges::find_if(cards, [&](const EffectCard* each) { return each->isParentOf(focused); });
    if (hasMoved && !isByPress && card != cards.end() && !places.empty())
        slideTo(positionToShow(static_cast<size_t>(card - cards.begin())));
}

// The wheel

void EffectShelf::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    constexpr bool isOverSlider = false;
    if (!slidesWith(event, wheel, isOverSlider))
        return;
    glideStep.stopTimer();
    Viewport::mouseWheelMove(event, wheel);
}

// A turn goes on with what it has begun. Otherwise the next slider that comes under the pointer would change.
bool EffectShelf::slidesWith(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel, bool isOverSlider)
{
    if (event.mods.isAnyMouseButtonDown())
        return false;
    const auto pause = juce::RelativeTime::milliseconds(millisecondsUntilTurnEnds);
    // With Shift, a Mac reports an ordinary wheel as a sideways one.
    const bool isSideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) && !event.mods.isShiftDown();
    if (!turn || event.eventTime - turn->last > pause)
        turn = WheelTurn{.slides = !isOverSlider || isSideways, .last = {}};
    turn->last = event.eventTime;
    return turn->slides;
}

} // namespace iconsequence::mixer
