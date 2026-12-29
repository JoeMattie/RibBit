#include "StereoControls.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

// All places are in page units from the top left corner of the pedal.
namespace {
constexpr float stereoLean = 0.848f; // The height of a circle beside its width, because the pedal leans back.
constexpr float dialAcross = 68.5f;            // The middle of the dial. It goes up and down with DialHeight.
constexpr std::array dialMiddles{38.11f, 41.82f, 46.06f, 50.19f, 51.36f};
const juce::Point<float> padMiddle{461.5f, 48.33f};
constexpr float dialReach = 39, padReach = 38; // For a hand, from the middle to the side.
constexpr float endOfGrip = 84;                // Below its top, the dial is as wide as there, down to here.
// The field of the dial ends where the letters on the glass begin, because its light would lie on them.
const juce::Rectangle<int> dialField{27, 5, 81, 80}, padField{423, 16, 77, 65}, valueField{282, 15, 140, 17};
const juce::Rectangle<int> dialPicture{18, 0, 107, 99}; // With its shadow on the body.
const juce::Rectangle<int> viewField{34, 85, 50, 14};
constexpr int besideKey = 5, aboveKey = 3; // Room for the frame.
constexpr int topOfWords = 78, heightOfWords = 11;

struct PlaceOfKey {
    int left, right;
    float leftOfLight;
    bool isInPercent = true;
    const char* shortWord = nullptr; // Where the name has no room.
};
constexpr std::array<PlaceOfKey, 9> placesOfKeys{{
    {104, 139, 104},
    {139, 173, 138, false}, // Speed, in steps or in hertz.
    {173, 208, 173},
    {208, 242, 208},
    {242, 277, 242},
    {277, 312, 277},
    {312, 346, 311},
    {346, 392, 346, false}, // Sidechain, a track.
    {392, 426, 391, false, "Bass"},
}};
constexpr size_t placeOfSidechain = 7, placeOfBass = 8;

// How far a hand has gone towards more. Up or right is more, as on the other sliders.
float wayToMore(juce::Point<float> moved)
{
    return moved.x - moved.y;
}
constexpr float degreesOfMark = 3; // For each page unit of that.

juce::Rectangle<int> fieldOfKey(size_t place)
{
    return juce::Rectangle<int>::leftTopRightBottom(placesOfKeys[place].left, 79, placesOfKeys[place].right, 97);
}

// The number that the dial and the pad change, and the keys with the one that is lit.
juce::Rectangle<int> allOnGlass()
{
    return valueField.getUnion(fieldOfKey(0)).getUnion(fieldOfKey(placesOfKeys.size() - 1));
}

juce::Rectangle<float> roundOnPedal(juce::Point<float> middle, float radius)
{
    return juce::Rectangle{2 * radius, 2 * radius * stereoLean}.withCentre(middle);
}
} // namespace

juce::Font fontOfKeys()
{
    return look::font::label().withHeight(heightOfWords);
}

// A key

StereoKey::StereoKey(const juce::String& nameToShow, const Range& range, std::function<juce::String(int)> textOf,
                     size_t placeToUse, const StereoArt& artToUse)
    : SliderBox(nameToShow, range, std::move(textOf)),
      name(nameToShow),
      place(placeToUse),
      art(artToUse),
      word(placesOfKeys[place].shortWord != nullptr ? juce::String{placesOfKeys[place].shortWord} : name)
{
    setMouseDragSensitivity(juce::roundToInt(wayForOne() * static_cast<float>(range.highest - range.lowest)));
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setBounds(fieldOfKey(place).expanded(besideKey, aboveKey));
}

// One percent is the same everywhere. All of a setting that is not in percent takes as long a way as 0 to 100%.
float StereoKey::wayForOne() const
{
    constexpr float forOnePercent = 2;
    if (placesOfKeys[place].isInPercent)
        return forOnePercent;
    return 100 * forOnePercent / static_cast<float>(getMaximum() - getMinimum());
}

juce::Range<float> StereoKey::wayLeft()
{
    return {static_cast<float>(getMinimum() - getValue()) * wayForOne(),
            static_cast<float>(getMaximum() - getValue()) * wayForOne()};
}

void StereoKey::showChosen(bool isNowChosen)
{
    if (std::exchange(isChosen, isNowChosen) != isNowChosen)
        repaint();
}

void StereoKey::hold(const juce::MouseEvent& event)
{
    MixerSlider::mouseDown(event.withNewPosition(juce::Point<float>{}));
}

void StereoKey::turn(const juce::MouseEvent& event, float waySinceHold)
{
    MixerSlider::mouseDrag(event.withNewPosition(juce::Point{waySinceHold, 0.0f}));
}

void StereoKey::letGo(const juce::MouseEvent& event)
{
    MixerSlider::mouseUp(event);
}

void StereoKey::bringBackUsual()
{
    beforeMove();
    if (amount() == juce::roundToInt(getDoubleClickReturnValue()))
        return onSetAgain();
    const ScopedDragNotification asOneStep{*this};
    setValue(getDoubleClickReturnValue(), juce::sendNotificationSync);
}

void StereoKey::turnWheel(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    MixerSlider::mouseWheelMove(event, wheel);
}

void StereoKey::step(int way)
{
    keyPressed(juce::KeyPress{way > 0 ? juce::KeyPress::upKey : juce::KeyPress::downKey});
}

void StereoKey::mouseDown(const juce::MouseEvent& event)
{
    rightClick.uses(event);
    onChoose();
}

void StereoKey::mouseDoubleClick(const juce::MouseEvent&)
{
    if (!rightClick.hasUsedPress())
        bringBackUsual();
}

// It is no slider for the eye, so the wheel slides the shelf, as over a button.
void StereoKey::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    juce::Component::mouseWheelMove(event, wheel);
}

void StereoKey::focusGained(FocusChangeType cause)
{
    toFront(false); // The edge that a note gives the next key would lie over the ring.
    if (cause == focusChangedByMouseClick)
        onKeyboardByPress(); // A press on this key chooses it after that.
    else
        onChoose();
}

void StereoKey::valueChanged()
{
    SliderBox::valueChanged();
    onChoose();
}

juce::Rectangle<int> StereoKey::field() const
{
    return getLocalBounds().reduced(besideKey, aboveKey);
}

bool StereoKey::hitTest(int x, int y)
{
    return field().contains(x, y);
}

juce::Font StereoKey::fontOfWord() const
{
    return isChosen ? fontOfKeys().boldened() : fontOfKeys();
}

// Close around the word and the light, because the words beside them leave little room.
juce::Rectangle<int> StereoKey::frame() const
{
    constexpr int line = 4;
    const auto width = juce::GlyphArrangement::getStringWidth(fontOfWord(), word);
    const int beside = juce::roundToInt((width - static_cast<float>(field().getWidth())) / 2) + line;
    return field().expanded(std::clamp(beside, 1, besideKey), 0).withTop(0).withBottom(field().getBottom() + 2);
}

void StereoKey::paint(juce::Graphics& g)
{
    constexpr float lightTop = 87, cornerOfFrame = 2; // A round one would lie on the first letter.
    if (isMouseOverOrDragging())
        drawTouched(g, art.letters, field(), isMouseButtonDown());
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-getPosition());
        if (isChosen)
            art.keys[place].draw(g, {placesOfKeys[place].leftOfLight, lightTop});
    }
    const EdgesOnPedal edges{.hasKeyboard = hasKeyboardFocus(false), .isInNote = isInNote()};
    drawEdgesOnPedal(g, frame(), edges, cornerOfFrame);
    auto letters = art.letters;
    letters.colour = isChosen ? juce::Colours::white : juce::Colour{0xffc4ced2};
    g.setFont(fontOfWord());
    const juce::Rectangle line{0, topOfWords - getY(), getWidth(), heightOfWords};
    drawOnPedal(g, letters, word, line, juce::Justification::centred);
}

// The dial

StereoDial::StereoDial(const StereoArt& artToUse, std::function<StereoKey&()> chosenKey)
    : art(artToUse), chosen(std::move(chosenKey))
{
    setTooltip("Switches the effect on or off. Drag it up or right for more of what the lit key sets.");
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setMouseClickGrabsKeyboardFocus(false); // The shelf would slide to the keyboard, and the dial leave the hand.
    setRepaintsOnMouseActivity(true);
    setViewportIgnoreDragFlag(true); // A press here is not for the shelf.
    setBounds(dialField);
}

juce::Rectangle<int> StereoDial::placeBeside() const
{
    return allOnGlass() - getPosition();
}

void StereoDial::switchWith(RackButton& button, std::function<bool()> isMovementUnwanted)
{
    on = &button;
    showsLessMovement = std::move(isMovementUnwanted);
}

void StereoDial::show(bool isNowOn)
{
    isOn = isNowOn;
    if (std::exchange(arrives, false))
        setHeight(wantedHeight());
    else
        beginToMove();
}

void StereoDial::glow(float strength)
{
    if (!juce::exactlyEqual(std::exchange(strengthOfRing, strength), strength) && isRingLit())
        repaint();
}

juce::Point<float> StereoDial::middle() const
{
    return {dialAcross, dialMiddles[static_cast<size_t>(heightNow)]};
}

DialHeight StereoDial::wantedHeight() const
{
    if (isOn) // Also during a press. That can still become a turn, for which the ring should not go dark.
        return DialHeight::out;
    const bool isPressed = held != nullptr && !isTurning && !held->hasDragEnded();
    return isPressed ? DialHeight::deep : DialHeight::in;
}

void StereoDial::beginToMove()
{
    constexpr int millisecondsPerPicture = 40; // From one end to the other, that is 0.12 seconds.
    if (showsLessMovement())
        return setHeight(wantedHeight());
    if (pace.isTimerRunning() || heightNow == wantedHeight())
        return;
    moveOn();
    pace.startTimer(millisecondsPerPicture);
}

void StereoDial::moveOn()
{
    const auto wanted = wantedHeight();
    if (heightNow == wanted)
        return pace.stopTimer();
    setHeight(static_cast<DialHeight>(static_cast<int>(heightNow) + (wanted > heightNow ? 1 : -1)));
}

void StereoDial::setHeight(DialHeight height)
{
    if (std::exchange(heightNow, height) == height)
        return;
    repaint();
    if (auto* pedal = getParentComponent())
        pedal->repaint(dialPicture);
}

void StereoDial::paintBelowScreen(juce::Graphics& g) const
{
    const auto& picture = art.dials[static_cast<size_t>(heightNow)];
    if (picture && g.clipRegionIntersects(dialPicture))
        picture->draw(g, dialPicture.getPosition().toFloat());
}

void StereoDial::moveMark(float way)
{
    wayOfMark += way;
    markAt = std::remainder(markAt + way * degreesOfMark, 360.0f);
    repaint();
}

void StereoDial::follow(const StereoKey& lit)
{
    const auto way = static_cast<float>(lit.getValue()) * lit.wayForOne();
    if (std::exchange(followed, &lit) != &lit)
        wayOfMark = way;
    // A hand moves it without steps.
    const bool isInHand = held.getComponent() == &lit && isTurning && !lit.hasDragEnded();
    if (!isInHand && !juce::exactlyEqual(way, wayOfMark))
        moveMark(way - wayOfMark);
}

void StereoDial::paint(juce::Graphics& g)
{
    g.setOrigin(-getPosition());
    if (isRingLit())
        art.ringOfDial.draw(g, {27, 10}, strengthOfRing);
    if (isMouseOverOrDragging()) {
        constexpr float faceRadius = 28;
        g.setColour(art.letters.colour.withAlpha(isMouseButtonDown() ? 0.16f : 0.08f));
        g.fillEllipse(roundOnPedal(middle().translated(0, -1.7f), faceRadius));
    }
    const auto at = [angle = juce::degreesToRadians(markAt), centre = middle()](float radius) {
        return centre + juce::Point{std::sin(angle), -std::cos(angle) * stereoLean} * radius;
    };
    paintEdges(g);
    g.setColour(juce::Colour{0xff10141a});
    g.drawLine({at(33.4f), at(37)}, 2.25f);
}

// Of the button that lies here. The ring for the keyboard is inside the edge of an automation note, as everywhere.
void StereoDial::paintEdges(juce::Graphics& g) const
{
    if (on == nullptr)
        return;
    const auto drawEdge = [&](float radius, juce::Colour colour) {
        juce::Path line;
        line.addEllipse(roundOnPedal(middle(), radius));
        drawEdgeOnPedal(g, line, colour);
    };
    constexpr float outside = 36, inside = 32;
    if (on->isInNote())
        drawEdge(outside, look::colour::automation);
    if (on->hasKeyboardFocus(false))
        drawEdge(on->isInNote() ? inside : outside, look::colour::focus);
}

juce::String StereoDial::getTooltip()
{
    return SettableTooltipClient::getTooltip() + (on != nullptr && on->isInNote() ? howToTakeOutOfNote : "");
}

// The round top, and the grip below it. While the dial is in, a press also counts where its top is when it is out, so
// that a second click in the same place switches back.
bool StereoDial::hitTest(int x, int y)
{
    const auto place = (juce::Point{x, y} + getPosition()).toFloat() + juce::Point{0.5f, 0.5f};
    const auto across = (place.x - dialAcross) / dialReach;
    if (std::abs(across) > 1)
        return false;
    constexpr float highestOfTop = dialReach * stereoLean;
    const auto halfHeight = highestOfTop * std::sqrt(1 - across * across);
    const auto endOfTop = std::max(endOfGrip, middle().y + highestOfTop) - highestOfTop;
    return place.y >= dialMiddles.front() - halfHeight && place.y <= endOfTop + halfHeight;
}

void StereoDial::mouseDown(const juce::MouseEvent& event)
{
    if (held != nullptr) {
        if (held->isPressOfOther(event))
            return;
        held->letGo(event); // Its release never arrived.
    }
    if (on != nullptr && on->rightClick.uses(event))
        return;
    if (on != nullptr)
        on->beginPress(); // Before the hand holds the setting, as for a press on that button.
    held = &chosen();
    held->hold(event);
    canTurn = isOn;
    isTurning = false;
    turned = 0;
    leeway = held->wayLeft();
    beginToMove();
}

void StereoDial::mouseDrag(const juce::MouseEvent& event)
{
    if (held == nullptr || !held->isHeldBy(event) || held->hasDragEnded())
        return;
    if (!isTurning) {
        const auto moved = event.position - event.mouseDownPosition;
        const auto distance = moved.getDistanceFromOrigin();
        if (distance < StereoKey::tapSlip)
            return;
        isTurning = true;
        hand = event.mouseDownPosition + moved * (StereoKey::tapSlip / distance);
        if (on != nullptr)
            on->endPress(); // It is no press for that any more, so automation can go on with it.
        beginToMove();
    }
    if (!canTurn)
        return;
    const auto by = wayToMore(event.position - std::exchange(hand, event.position));
    const auto before = std::exchange(turned, leeway.clipValue(turned + by)); // At an end, a way back counts at once.
    moveMark(turned - before);
    held->turn(event, turned);
}

void StereoDial::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event); // The last movement can arrive with the release alone.
    if (held == nullptr || !held->isHeldBy(event))
        return;
    const bool isClick = !isTurning && !held->hasDragEnded();
    held->letGo(event);
    held = nullptr;
    follow(chosen());
    if (on != nullptr) {
        if (isClick && on->onClick != nullptr)
            on->onClick();
        on->endPress();
    }
    beginToMove();
}

void StereoDial::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    chosen().turnWheel(event, wheel);
}

// The pad

class StereoPad::Side final : public juce::Button, public ShowsBeside {
public:
    Side(int numberToUse, StereoPad& padToUse)
        : Button(juce::String{}), number(numberToUse), pad(padToUse), art(padToUse.art)
    {
        setMouseClickGrabsKeyboardFocus(false);
        setWantsKeyboardFocus(false); // The keyboard has the arrow keys for this.
        setBounds(padField.withZeroOrigin());
    }

    // The nearest side has the press.
    bool hitTest(int x, int y) override
    {
        const auto place = (juce::Point{x, y} + padField.getPosition()).toFloat() + juce::Point{0.5f, 0.5f} - padMiddle;
        const juce::Point inCircle{place.x / padReach, place.y / (padReach * stereoLean)};
        const bool isUpright = std::abs(inCircle.y) > std::abs(inCircle.x);
        const int nearest = isUpright ? (inCircle.y > 0 ? 1 : 3) : (inCircle.x > 0 ? 0 : 2);
        return nearest == number && inCircle.getDistanceFromOrigin() <= 1;
    }

    juce::Rectangle<int> placeBeside() const override { return allOnGlass() - padField.getPosition(); }

    bool counts() const { return press != Press::isOver; }
    void forgetPress()
    {
        if (std::exchange(press, Press::isOver) != Press::isOver)
            repaint();
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        press = Press::hasBegun;
        Button::mouseDown(event);
    }

    // JUCE clicks while up or down is held, and then once more here. That would be one step too many.
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (press == Press::hasClicked)
            forgetPress();
        Button::mouseUp(event);
    }

    void clicked() override
    {
        if (!counts())
            return;
        press = Press::hasClicked;
        pad.onPress(number);
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isHeld) override
    {
        static const std::array<juce::Point<float>, 4> corners{{{467, 36}, {448, 52}, {428, 36}, {448, 19}}};
        const auto place = static_cast<size_t>(number);
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-padField.getPosition());
        if (isHeld && counts())
            return art.heldSides[place].draw(g, corners[place]);
        if (!isHovered)
            return;
        constexpr float quarter = juce::MathConstants<float>::halfPi, faceRadius = 28;
        const auto from = quarter * (static_cast<float>(number) + 0.5f); // Clockwise from the top.
        juce::Path face;
        face.addPieSegment(roundOnPedal(padMiddle, faceRadius), from, from + quarter, 0);
        g.setColour(art.letters.colour.withAlpha(0.08f));
        g.fillPath(face);
    }

private:
    enum class Press { isOver, hasBegun, hasClicked };

    const int number;
    StereoPad& pad;
    const StereoArt& art;
    Press press = Press::isOver;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Side)
};

StereoPad::StereoPad(const StereoArt& artToUse) : art(artToUse)
{
    setInterceptsMouseClicks(false, true);
    setBounds(padField);
    int number = 0;
    for (const char* tooltip : {"Goes to the next setting.", "Lowers the value by one small step. Hold to go on.",
                                "Goes to the setting before.", "Raises the value by one small step. Hold to go on."}) {
        auto* added = sides.add(new Side(number++, *this));
        added->setTooltip(tooltip);
        addAndMakeVisible(added);
    }
    for (const int upOrDown : {1, 3})
        side(upOrDown).setRepeatSpeed(400, 60);
}

StereoPad::~StereoPad() = default;

juce::Button& StereoPad::side(int number)
{
    return *sides[number];
}

bool StereoPad::pressCounts() const
{
    return std::ranges::any_of(sides, [](const Side* side) { return side->counts(); });
}

void StereoPad::forgetPress()
{
    for (auto* side : sides)
        side->forgetPress();
}

void StereoPad::setLit(bool isNowLit)
{
    if (std::exchange(isLit, isNowLit) != isNowLit)
        repaint();
}

void StereoPad::glow(float strength)
{
    if (!juce::exactlyEqual(std::exchange(strengthOfRing, strength), strength) && isLit)
        repaint();
}

void StereoPad::paint(juce::Graphics& g)
{
    g.setOrigin(-getPosition());
    if (isLit)
        art.ringOfPad.draw(g, {426, 22}, strengthOfRing);
}

// The value

StereoValue::StereoValue(const StereoArt& artToUse, std::function<StereoKey&()> chosenKey)
    : art(artToUse), chosen(std::move(chosenKey))
{
    setMouseClickGrabsKeyboardFocus(false); // As on the dial.
    setBounds(valueField);
}

void StereoValue::show(const juce::String& nameToShow, const juce::String& amountToShow)
{
    const bool wasSame = name == nameToShow && amount == amountToShow;
    name = nameToShow;
    amount = amountToShow;
    if (!wasSame)
        repaint();
}

void StereoValue::paint(juce::Graphics& g)
{
    constexpr int between = 4;
    auto area = getLocalBounds();
    g.setFont(look::font::heading());
    drawOnPedal(g, art.letters, amount, area, juce::Justification::centredRight);
    area.removeFromRight(juce::GlyphArrangement::getStringWidthInt(look::font::heading(), amount) + between);
    g.setFont(look::font::label());
    drawOnPedal(g, art.letters, name, area, juce::Justification::centredRight);
}

void StereoValue::mouseDoubleClick(const juce::MouseEvent&)
{
    chosen().bringBackUsual();
}

void StereoValue::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    chosen().turnWheel(event, wheel);
}

// View

StereoView::StereoView(const StereoArt& artToUse) : Button("View"), art(artToUse)
{
    setBounds(viewField);
    setToggleable(true); // Screen readers say whether it is on.
    setMouseClickGrabsKeyboardFocus(false);
    setViewportIgnoreDragFlag(true);
}

void StereoView::show(bool isPumpShown, bool isEffectOn)
{
    setToggleState(isPumpShown, juce::dontSendNotification);
    setTooltip(isPumpShown ? "Shows the frogs on the screen again."
                           : "Shows on the screen what the pumping does to the sound, in place of the frogs.");
    if (std::exchange(isLit, isPumpShown && isEffectOn) != (isPumpShown && isEffectOn))
        repaint();
}

void StereoView::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (isHovered)
        drawTouched(g, art.letters, getLocalBounds(), isPressed);
    if (isLit)
        art.view.draw(g, {});
    auto letters = art.letters;
    letters.edge = juce::Colours::transparentBlack;
    g.setFont(look::font::label().boldened());
    drawOnPedal(g, letters, "View", getLocalBounds().translated(0, -1), juce::Justification::centred);
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
}

// All together

StereoControls::StereoControls(std::shared_ptr<const StereoArt> artToUse) : art(std::move(artToUse))
{
    for (auto* part : std::initializer_list<juce::Component*>{&dial, &drum, &curve, &pad, &value}) {
        part->setAccessible(false); // Screen readers have a slider for each setting, and a button for the switch.
        addAndMakeVisible(part);
    }
    addAndMakeVisible(view);
    pad.onPress = [this](int side) { pressPad(side); };
    view.onClick = [this] { onView(); };
}

std::unique_ptr<SliderBox> StereoControls::boxFor(const juce::String& name, const SliderBox::Range& range,
                                                  std::function<juce::String(int)> textOf, size_t row)
{
    auto key = std::make_unique<StereoKey>(name, range, std::move(textOf), row, *art);
    key->showChosen(row == chosenPlace);
    key->setExplicitFocusOrder(static_cast<int>(row) + 1); // The first of them has the keyboard first, before View.
    key->onChoose = [this, row] { choose(row); };
    key->onKeyboardByPress = [this] { chosen().grabKeyboardFocus(); };
    keys.push_back(key.get());
    if (row == placeOfSidechain)
        drum.belongTo(*key);
    if (row == placeOfBass)
        curve.belongTo(*key);
    return key;
}

juce::String StereoControls::howToChange(const juce::String& usual) const
{
    return "Drag the dial up or right for more. Double-click this key to return to " + usual + ".";
}

void StereoControls::switchWith(RackButton& on, std::function<bool()> showsLessMovement)
{
    dial.switchWith(on, std::move(showsLessMovement));
}

void StereoControls::forgetInput()
{
    pad.forgetPress();
    dial.arriveWithNextShow();
}

StereoKey& StereoControls::chosen() const
{
    const auto isChosen = [this](const StereoKey* key) { return key->place == chosenPlace; };
    const auto shown = std::ranges::find_if(keys, [&](const auto* key) { return isChosen(key) && key->isVisible(); });
    return **(shown != keys.end() ? shown : std::ranges::find_if(keys, isChosen));
}

void StereoControls::pressPad(int side)
{
    const auto places = art->keys.size();
    if (side == 0)
        return choose((chosenPlace + 1) % places);
    if (side == 2)
        return choose((chosenPlace + places - 1) % places);
    chosen().beforeMove(); // Another song can be in view already, and this press was not meant for that.
    if (pad.pressCounts())
        chosen().step(side == 3 ? 1 : -1);
}

void StereoControls::choose(size_t place)
{
    if (place != chosenPlace) {
        chosen().endDrag(); // Of another finger, which holds the dial.
        const bool isOnKeys = std::ranges::any_of(keys, [](const auto* key) { return key->hasKeyboardFocus(false); });
        chosenPlace = place;
        for (auto* key : keys)
            key->showChosen(key->place == place);
        if (isOnKeys && !chosen().hasKeyboardFocus(false))
            chosen().grabKeyboardFocus(); // Or the arrow keys would change another one than the dial.
    }
    showValue();
}

void StereoControls::showValue()
{
    auto& key = chosen();
    value.show(key.name, key.getTextFromValue(key.getValue()));
    dial.follow(key);
    drum.show(isOn);
    curve.show(isOn);
}

void StereoControls::show(const Effect& effect)
{
    isOn = isSwitchedOn(effect);
    dial.show(isOn);
    pad.setLit(isOn);
    view.show(showsPump, isOn);
    showValue();
}

void StereoControls::glow(float strength)
{
    dial.glow(strength);
    pad.glow(strength);
}

void StereoControls::showView(bool isPump)
{
    showsPump = isPump;
    view.show(showsPump, isOn);
}

// The line between the screen and the two values beside it.
void StereoControls::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour{0xff284a52});
    g.fillRect(juce::Rectangle{344.525f, 33.0f, 0.75f, 41.0f});
}

} // namespace iconsequence::mixer
