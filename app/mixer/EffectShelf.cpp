#include "EffectShelf.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace iconsequence::mixer {

namespace {
constexpr int spaceBetweenPlaces = 8;
constexpr int narrowestEmpty = 56, widestEmpty = 150;
constexpr int barHeight = 12, spaceAboveBar = 3;

void keepPressesOnControls(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (dynamic_cast<juce::Button*>(child) != nullptr || dynamic_cast<juce::Slider*>(child) != nullptr)
            child->setViewportIgnoreDragFlag(true);
        else
            keepPressesOnControls(*child);
    }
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
    for (auto* box : card.boxes())
        box->leavesWheel = [this](const auto& event, const auto& wheel) {
            constexpr bool isOverSlider = true;
            return slidesWith(event, wheel, isOverSlider);
        };
}

void EffectShelf::show(const EffectPlaces& effects)
{
    auto now = kinds;
    std::ranges::transform(effects, now.begin(), kindOf);
    const auto before = std::exchange(kinds, now);
    if (before == now)
        return;
    const auto change = std::ranges::mismatch(before, now);
    const auto place = static_cast<size_t>(change.in1 - before.begin());
    const bool isOnlyOne = std::equal(change.in1 + 1, before.end(), change.in2 + 1);
    arrange();
    if (isOnlyOne && !places.empty())
        bringIntoView(place);
}

void EffectShelf::arrange()
{
    if (getWidth() == 0)
        return;
    std::vector<std::optional<int>> widths;
    for (const auto* kind : kinds)
        widths.push_back(kind != nullptr ? std::optional{widthOf(*kind)} : std::nullopt);
    if (std::exchange(places, placesOnShelf(widths, getWidth())) != places)
        letGoOfSliders();
    const int end = places.back().getEnd();
    row.setSize(end, end > getWidth() ? getHeight() - barHeight - spaceAboveBar : getHeight());
    for (size_t place = 0; place < cards.size(); ++place)
        cards[place]->setBounds(places[place].getStart(), 0, places[place].getLength(), row.getHeight());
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
    if (getWidth() == 0)
        positionToCome = newPosition;
    else
        setViewPosition(newPosition, 0);
}

void EffectShelf::bringIntoView(size_t place)
{
    const auto wanted = places[place];
    const auto shown = juce::Range<int>::withStartAndLength(position(), getWidth());
    if (wanted.getStart() < shown.getStart() || wanted.getLength() > getWidth())
        slideTo(wanted.getStart());
    else if (wanted.getEnd() > shown.getEnd())
        slideTo(wanted.getEnd() - getWidth());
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
        bringIntoView(static_cast<size_t>(card - cards.begin()));
}

// The wheel

void EffectShelf::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    constexpr bool isOverSlider = false;
    if (slidesWith(event, wheel, isOverSlider))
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
