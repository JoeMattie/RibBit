#include "EffectShelf.h"
#include "../controls/WheelNotches.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace iconsequence::mixer {

namespace {
constexpr int spaceBetweenPlaces = 8;
constexpr int narrowestEmpty = 56, widestEmpty = 150;
constexpr int barHeight = 12, spaceAboveBar = 3;
constexpr float glideMilliseconds = 200;

// A swipe up or down can begin a little sideways. On a trackpad, this is a movement of 8 points.
constexpr float enoughToTellDirection = 4.0f / 256.0f;

template <typename Function>
void forEachControl(juce::Component& parent, const Function& function)
{
    for (auto* child : parent.getChildren()) {
        if (dynamic_cast<juce::Button*>(child) != nullptr || dynamic_cast<juce::Slider*>(child) != nullptr)
            function(*child);
        else
            forEachControl(*child, function);
    }
}

bool changesControl(const juce::KeyPress& key, const juce::Component& control)
{
    using Key = juce::KeyPress;
    if (dynamic_cast<const juce::Button*>(&control) != nullptr)
        return key.isKeyCode(Key::returnKey);
    return key == Key::leftKey || key == Key::rightKey || key == Key::upKey || key == Key::downKey;
}

// Settings of a row can take turns in one place, such as the gap of a reverb in milliseconds and in steps.
bool isInPlaceOf(const juce::Component* gone, const juce::Component& other)
{
    return gone != nullptr && !gone->isVisible() && gone->getParentComponent() == other.getParentComponent() &&
           gone->getBounds() == other.getBounds();
}

juce::MouseEvent eventOn(juce::Component& component)
{
    using Source = juce::MouseInputSource;
    const auto now = juce::Time::getCurrentTime();
    return {juce::Desktop::getInstance().getMainMouseSource(), {}, {}, Source::defaultPressure,
            Source::defaultOrientation, Source::defaultRotation, Source::defaultTiltX, Source::defaultTiltY,
            &component, &component, now, {}, now, 1, false};
}

std::optional<size_t> onlyChange(const AllEffects& before, const AllEffects& now)
{
    const auto change = std::ranges::mismatch(before, now);
    if (change.in1 == before.end() || !std::equal(change.in1 + 1, before.end(), change.in2 + 1))
        return std::nullopt;
    return static_cast<size_t>(change.in1 - before.begin());
}

// A box has a longer name there, such as Master 4 instead of FX 4. A pedal has room for both.
int widthOnMaster(const EffectKind& kind)
{
    constexpr int more = 12;
    return kind.width == boxWidth ? boxWidth + more : kind.width;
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

EffectShelf::MasterSign::MasterSign()
{
    setInterceptsMouseClicks(false, false); // A drag here slides the shelf.
    setAccessible(false);                   // Each effect behind it has the word in its name.
}

void EffectShelf::MasterSign::paint(juce::Graphics& g)
{
    constexpr int beforeLine = 8, lineWidth = 2;
    auto area = getLocalBounds().withTrimmedLeft(beforeLine);
    g.setColour(look::colour::textQuiet);
    g.fillRect(area.removeFromLeft(lineWidth));
    const auto middle = area.toFloat().getCentre();
    g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, middle.x, middle.y));
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText("Master", area.withSizeKeepingCentre(area.getHeight(), area.getWidth()), juce::Justification::centred,
               false);
}

EffectShelf::EffectShelf()
{
    constexpr bool vertically = false, horizontally = true;
    setScrollBarsShown(vertically, horizontally);
    setScrollBarThickness(barHeight);
    setScrollOnDragMode(ScrollOnDragMode::all);
    setWantsKeyboardFocus(false); // The controls have it, and the shelf follows them.
    row.addChildComponent(masterSign);
    row.addMouseListener(this, true);
    setViewedComponent(&row, false);
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

EffectShelf::~EffectShelf()
{
    onSlide = [] {}; // An empty shelf is at 0, and that is nothing to remember.
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    for (auto* card : cards)
        forEachControl(*card, [this](juce::Component& control) { control.removeKeyListener(this); });
    row.removeMouseListener(this);
    setViewedComponent(nullptr, false);
}

void EffectShelf::add(EffectCard& card)
{
    cards.push_back(&card);
    row.addAndMakeVisible(card);
    forEachControl(card, [this](juce::Component& control) {
        control.setViewportIgnoreDragFlag(true); // A press there is not for the shelf.
        control.addKeyListener(this);
    });
    for (const auto& each : card.boxes())
        each.box.isWheelTaken = [this](const auto& event, const auto& wheel) {
            constexpr bool isOverSlider = true;
            return takeWheel(event, wheel, isOverSlider);
        };
}

std::optional<size_t> EffectShelf::show(const AllEffects& effects, ChangedBy by)
{
    const auto before = std::exchange(shown, effects);
    const auto place = onlyChange(before, shown);
    const bool hasNewKind = !std::ranges::equal(before, shown, {}, kindOf, kindOf);
    if (hasNewKind)
        arrange();
    if (!place || places.empty())
        return std::nullopt;
    if (hasNewKind)
        slideTo(positionToShow(*place));
    else if (by == ChangedBy::elsewhere)
        glideTo(*place);
    return place;
}

void EffectShelf::arrange()
{
    if (getWidth() == 0)
        return;
    for (size_t place = 0; place < cards.size(); ++place)
        cards[place]->setVisible(only ? place == only->place : isOnShelf(place)); // The keyboard reaches no others.
    if (only) {
        masterSign.setVisible(false);
        row.setSize(getWidth(), getHeight());
        cards[only->place]->setBounds(row.getLocalBounds().withWidth(only->width));
        return;
    }
    // The room for the bar stays free, so nothing moves up or down when it comes or goes.
    row.setSize(placeAll(), getHeight() - barHeight - spaceAboveBar);
    masterSign.setBounds(places[effectPlaceCount - 1].getEnd() + spaceBetweenPlaces, 0, MasterSign::width,
                         row.getHeight());
    for (size_t place = 0; place < cards.size(); ++place)
        cards[place]->setBounds(places[place].getStart(), 0, places[place].getLength(), row.getHeight());
}

/// Returns how long the row is. What Master needs is taken from the empty places of the rack first.
int EffectShelf::placeAll()
{
    std::vector<std::optional<int>> ofRack;
    int ofMaster = 0;
    for (size_t place = 0; place < shown.size(); ++place) {
        const auto* kind = kindOf(shown[place]);
        if (!isOnMaster(static_cast<int>(place)))
            ofRack.push_back(kind != nullptr ? std::optional{kind->width} : std::nullopt);
        else if (kind != nullptr)
            ofMaster += spaceBetweenPlaces + widthOnMaster(*kind);
    }
    masterSign.setVisible(ofMaster > 0);
    if (ofMaster > 0)
        ofMaster += spaceBetweenPlaces + MasterSign::width;
    auto now = placesOnShelf(ofRack, getWidth() - ofMaster);
    const int end = now.back().getEnd() + ofMaster;
    int x = now.back().getEnd() + (ofMaster > 0 ? spaceBetweenPlaces + MasterSign::width : 0);
    for (size_t place = effectPlaceCount; place < shown.size(); ++place) {
        const auto* kind = kindOf(shown[place]);
        now.push_back(kind != nullptr
                          ? juce::Range<int>::withStartAndLength(x + spaceBetweenPlaces, widthOnMaster(*kind))
                          : juce::Range<int>::emptyRange(x));
        x = now.back().getEnd();
    }
    if (std::exchange(places, std::move(now)) != places)
        letGoOfSliders();
    return end;
}

void EffectShelf::showOnly(size_t place, int width)
{
    takeFromHand();
    letGoOfSliders();
    only = Only{place, width, position()};
    arrange();
}

void EffectShelf::showAll()
{
    takeFromHand();
    const auto alone = std::exchange(only, std::nullopt);
    arrange();
    slideTo(alone->position);
    slideTo(positionToShow(alone->place)); // Undo may have put something before it.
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
    takeFromHand();
    if (getWidth() == 0)
        positionToCome = newPosition;
    else
        setViewPosition(newPosition, 0);
}

int EffectShelf::positionToShow(size_t place) const
{
    if (only || !isOnShelf(place))
        return position();
    const auto wanted = places[place];
    const auto inView = juce::Range<int>::withStartAndLength(position(), getWidth());
    if (wanted.getStart() < inView.getStart() || wanted.getLength() > getWidth())
        return wanted.getStart();
    return wanted.getEnd() > inView.getEnd() ? wanted.getEnd() - getWidth() : position();
}

std::optional<size_t> EffectShelf::placeWith(const juce::Component& part) const
{
    const auto card =
        std::ranges::find_if(cards, [&](const auto* each) { return each == &part || each->isParentOf(&part); });
    return card != cards.end() ? std::optional{static_cast<size_t>(card - cards.begin())} : std::nullopt;
}

void EffectShelf::touch(const juce::Component& part)
{
    if (const auto place = placeWith(part))
        onTouch(*place);
}

void EffectShelf::slideToEffectWith(const juce::Component& control)
{
    if (const auto place = placeWith(control); place && !places.empty())
        slideTo(positionToShow(*place));
}

void EffectShelf::glideTo(size_t place)
{
    if (places.empty())
        return;
    takeFromHand();
    gliding = {position(), positionToShow(place), juce::Time::getMillisecondCounter()};
    if (gliding.to != gliding.from)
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

// JUCE lets the shelf go on after a drag, and a trackpad reports the rest of a flick by itself. Both would pull the
// shelf away again from where it is put now.
void EffectShelf::stopSliding()
{
    glideStep.stopTimer();
    isFlickOver = true;
    stopFlickOfDrag();
}

// JUCE stops only for a press on the bar, so this looks like one.
void EffectShelf::stopFlickOfDrag()
{
    Viewport::mouseDown(eventOn(getHorizontalScrollBar()));
}

// The next movement of a hand that still drags the shelf or its bar would pull the shelf back to where the hand had it.
void EffectShelf::takeFromHand()
{
    stopSliding();
    row.setViewportIgnoreDragFlag(true); // Until the next press.
    auto& bar = getHorizontalScrollBar();
    bar.mouseUp(eventOn(bar));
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
    stopSliding();
    if (!isCurrentlyScrollingOnDrag()) // A second finger does not give the shelf back to the first.
        row.setViewportIgnoreDragFlag(false);
    Viewport::mouseDown(event);
    pressed = event.eventComponent->getMouseClickGrabsKeyboardFocus() ? event.eventComponent : nullptr;
    if (isForControl(*event.eventComponent))
        touch(*event.eventComponent);
}

// Also after a drag that has lost the shelf, JUCE goes on from where the hand had it.
void EffectShelf::mouseUp(const juce::MouseEvent& event)
{
    if (row.getViewportIgnoreDragFlag())
        stopFlickOfDrag();
    if (event.mouseWasClicked() && !isForControl(*event.eventComponent))
        touch(*event.eventComponent);
}

bool EffectShelf::isForControl(const juce::Component& pressedPart) const
{
    for (const auto* part = &pressedPart; part != nullptr && part != &row; part = part->getParentComponent())
        if (part->getViewportIgnoreDragFlag())
            return true;
    return false;
}

// This comes a moment after the change. A press does not slide the shelf, or its control would leave the pointer. Nor
// does a setting that got the keyboard from the one before it in its place, because nobody has moved it.
void EffectShelf::globalFocusChanged(juce::Component* focused)
{
    if (focused == nullptr)
        return; // It comes back to the same place when another program was in front.
    const bool hasMoved = followed != focused;
    const bool isByPress = pressed == focused;
    const bool isHandedOver = isInPlaceOf(followed, *focused);
    followed = focused;
    pressed = nullptr;
    if (!hasMoved || isByPress || isHandedOver)
        return;
    slideToEffectWith(*focused);
    touch(*focused);
}

// The control gets the key after this, so nothing changes out of view.
bool EffectShelf::keyPressed(const juce::KeyPress& key, juce::Component* control)
{
    if (!changesControl(key, *control))
        return false;
    const auto inShelf = getLocalArea(control, control->getLocalBounds()).getHorizontalRange();
    if (!juce::Range<int>{0, getWidth()}.contains(inShelf))
        slideToEffectWith(*control);
    touch(*control);
    return false;
}

// The wheel

void EffectShelf::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    constexpr bool isOverSlider = false;
    // Beside the sliders, or over the bar. It also hears of the wheel over each control, and that is not for it.
    if (event.eventComponent == this || event.eventComponent == &getHorizontalScrollBar())
        takeWheel(event, wheel, isOverSlider);
}

// Whether there is nothing left to do for the slider below the pointer.
bool EffectShelf::takeWheel(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel, bool isOverSlider)
{
    const float sideways = std::abs(wheel.deltaX), upAndDown = std::abs(wheel.deltaY);
    const bool hasMoved = sideways + upAndDown > 0; // Two fingers that come to rest on a trackpad report nothing.
    if (!hasMoved || event.mods.isAnyMouseButtonDown() || (wheel.isInertial && isFlickOver))
        return true;
    stopSliding();
    isFlickOver = false;
    const auto slides = slidesWith(event, wheel, isOverSlider);
    const bool isSideways = sideways > upAndDown;
    const bool hasBarMoved = isSideways && event.eventComponent == &getHorizontalScrollBar(); // JUCE has done it.
    if (slides.value_or(false) && !hasBarMoved) {
        auto along = wheel;
        along.deltaX = isSideways ? wheel.deltaX : wheel.deltaY;
        along.deltaY = 0;
        useMouseWheelMoveIfNeeded(event, along);
    }
    const bool isForSlider = !slides.value_or(true);
    if (isForSlider)
        touch(*event.eventComponent);
    return !isForSlider;
}

// A turn goes on with what it has begun. Otherwise the next slider that comes under the pointer would change. When
// nothing can slide, one that began beside the sliders has not begun anything.
std::optional<bool> EffectShelf::slidesWith(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel,
                                            bool isOverSlider)
{
    const auto pause = juce::RelativeTime::milliseconds(millisecondsUntilTurnEnds);
    const bool isNextSwipe = turn && turn->isInertial && !wheel.isInertial; // Fingers are down again after a flick.
    if (!turn || isNextSwipe || event.eventTime - turn->last > pause)
        turn.emplace();
    turn->last = event.eventTime;
    turn->isInertial = wheel.isInertial;
    if (turn->slides)
        return turn->slides;
    if (!isOverSlider) {
        if (canSlide())
            turn->slides = true;
        return turn->slides;
    }
    // With Shift, a Mac reports an ordinary wheel as a sideways one.
    const auto x = std::abs(WheelNotches::evened(wheel.deltaX, wheel.isSmooth));
    const auto y = std::abs(WheelNotches::evened(wheel.deltaY, wheel.isSmooth));
    const bool isTurned = event.mods.isShiftDown();
    turn->sideways += isTurned ? 0 : x;
    turn->upAndDown += isTurned ? x + y : y;
    if (turn->sideways + turn->upAndDown >= enoughToTellDirection)
        turn->slides = turn->sideways > turn->upAndDown;
    return turn->slides;
}

} // namespace iconsequence::mixer
