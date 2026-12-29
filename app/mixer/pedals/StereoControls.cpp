#include "StereoControls.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

// All places are in page units from the top left corner of the pedal.
namespace {
constexpr float stereoLean = 0.848f; // The height of a circle beside its width, because the pedal leans back.
const juce::Point<float> dialMiddle{68.5f, 38.11f}, padMiddle{381.5f, 48.33f};
constexpr float dialReach = 39, padReach = 38; // For a hand, from the middle to the side.
constexpr float dialGrip = 12.8f;              // So much below its top, the dial is as wide as there.
// The field of the dial ends where the letters on the glass begin, because its light would lie on them.
const juce::Rectangle<int> dialField{27, 5, 81, 80}, padField{343, 16, 77, 65}, valueField{232, 15, 110, 17};
constexpr std::array keyEdges{104, 139, 173, 208, 242, 277, 312, 346};
constexpr int besideKey = 5, aboveKey = 3; // Room for the frame.
constexpr int topOfWords = 78, heightOfWords = 11;
constexpr size_t speedPlace = 1;

// How far a hand has gone towards more. Up or right is more, as on the other sliders.
float wayToMore(juce::Point<float> moved)
{
    return moved.x - moved.y;
}
constexpr float degreesOfMark = 3; // For each page unit of that.

juce::Rectangle<int> fieldOfKey(size_t place)
{
    return {keyEdges[place], 79, keyEdges[place + 1] - keyEdges[place], 18};
}

// The number that the dial and the pad change, and the keys with the one that is lit.
juce::Rectangle<int> allOnGlass()
{
    return valueField.getUnion(fieldOfKey(0)).getUnion(fieldOfKey(keyEdges.size() - 2));
}

juce::Rectangle<float> roundOnPedal(juce::Point<float> middle, float radius)
{
    return juce::Rectangle{2 * radius, 2 * radius * stereoLean}.withCentre(middle);
}
} // namespace

// A key

StereoKey::StereoKey(const juce::String& nameToShow, const Range& range, std::function<juce::String(int)> textOf,
                     size_t placeToUse, const StereoArt& artToUse)
    : SliderBox(nameToShow, range, std::move(textOf)), name(nameToShow), place(placeToUse), art(artToUse)
{
    setMouseDragSensitivity(juce::roundToInt(wayForOne() * static_cast<float>(range.highest - range.lowest)));
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setBounds(fieldOfKey(place).expanded(besideKey, aboveKey));
}

// One percent is the same everywhere. All of Speed takes as long a way as 0 to 100%.
float StereoKey::wayForOne() const
{
    constexpr float forOnePercent = 2;
    return place == speedPlace ? 100 * forOnePercent / static_cast<float>(getMaximum() - getMinimum()) : forOnePercent;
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

void StereoKey::bringBackUsual(const juce::MouseEvent& event)
{
    MixerSlider::mouseDoubleClick(event);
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
    return look::font::label().withHeight(heightOfWords).withStyle(isChosen ? juce::Font::bold : juce::Font::plain);
}

// Close around the word and the light, because the words beside them leave little room.
juce::Rectangle<int> StereoKey::frame() const
{
    constexpr int line = 4;
    const auto word = juce::GlyphArrangement::getStringWidth(fontOfWord(), name);
    const int beside = juce::roundToInt((word - static_cast<float>(field().getWidth())) / 2) + line;
    return field().expanded(std::clamp(beside, 1, besideKey), 0).withTop(0).withBottom(field().getBottom() + 2);
}

void StereoKey::paint(juce::Graphics& g)
{
    constexpr float lightTop = 87, cornerOfFrame = 2; // A round one would lie on the first letter.
    constexpr std::array lightLefts{104.0f, 138.0f, 173.0f, 208.0f, 242.0f, 277.0f, 311.0f};
    if (isMouseOverOrDragging())
        drawTouched(g, art.letters, field(), isMouseButtonDown());
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-getPosition());
        if (isChosen)
            art.keys[place].draw(g, {lightLefts[place], lightTop});
    }
    const EdgesOnPedal edges{.hasKeyboard = hasKeyboardFocus(false), .isInNote = isInNote()};
    drawEdgesOnPedal(g, frame(), edges, cornerOfFrame);
    auto letters = art.letters;
    letters.colour = isChosen ? juce::Colours::white : juce::Colour{0xffc4ced2};
    g.setFont(fontOfWord());
    const juce::Rectangle word{0, topOfWords - getY(), getWidth(), heightOfWords};
    drawOnPedal(g, letters, name, word, juce::Justification::centred);
}

// The dial

StereoDial::StereoDial(const StereoArt& artToUse, std::function<StereoKey&()> chosenKey)
    : art(artToUse), chosen(std::move(chosenKey))
{
    setTooltip("Changes the value of the lit key. Drag up or right for more. Double-click to return to its usual "
               "amount.");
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

void StereoDial::setLit(bool isNowLit)
{
    if (std::exchange(isLit, isNowLit) != isNowLit)
        repaint();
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
    if (isLit)
        art.dial.draw(g, {27, 10});
    if (isMouseOverOrDragging()) {
        constexpr float faceRadius = 28;
        g.setColour(art.letters.colour.withAlpha(isMouseButtonDown() ? 0.16f : 0.08f));
        g.fillEllipse(roundOnPedal(dialMiddle.translated(0, -1.7f), faceRadius));
    }
    const auto at = [angle = juce::degreesToRadians(markAt)](float radius) {
        return dialMiddle + juce::Point{std::sin(angle), -std::cos(angle) * stereoLean} * radius;
    };
    g.setColour(juce::Colour{0xff10141a});
    g.drawLine({at(33.4f), at(37)}, 2.25f);
}

// The round top, and the grip below it.
bool StereoDial::hitTest(int x, int y)
{
    const auto place = (juce::Point{x, y} + getPosition()).toFloat() + juce::Point{0.5f, 0.5f} - dialMiddle;
    const auto across = place.x / dialReach;
    if (std::abs(across) > 1)
        return false;
    const auto halfHeight = dialReach * stereoLean * std::sqrt(1 - across * across);
    return place.y >= -halfHeight && place.y <= halfHeight + dialGrip;
}

void StereoDial::mouseDown(const juce::MouseEvent& event)
{
    if (held != nullptr) {
        if (held->isPressOfOther(event))
            return;
        held->letGo(event); // Its release never arrived.
    }
    held = &chosen();
    held->hold(event);
    isTurning = false;
    turned = 0;
    leeway = held->wayLeft();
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
    }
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
    held->letGo(event);
    held = nullptr;
    follow(chosen());
}

void StereoDial::mouseDoubleClick(const juce::MouseEvent& event)
{
    chosen().bringBackUsual(event);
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
        static const std::array<juce::Point<float>, 4> corners{{{388, 36}, {368, 52}, {349, 36}, {368, 19}}};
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

void StereoPad::paint(juce::Graphics& g)
{
    g.setOrigin(-getPosition());
    if (isLit)
        art.pad.draw(g, {347, 22});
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

void StereoValue::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    chosen().turnWheel(event, wheel);
}

// All together

StereoControls::StereoControls(std::shared_ptr<const StereoArt> artToUse) : art(std::move(artToUse))
{
    setAccessible(false); // Screen readers have a slider for each setting, and need no dial.
    for (auto* part : std::initializer_list<juce::Component*>{&dial, &pad, &value})
        addAndMakeVisible(part);
    pad.onPress = [this](int side) { pressPad(side); };
}

std::unique_ptr<SliderBox> StereoControls::boxFor(const juce::String& name, const SliderBox::Range& range,
                                                  std::function<juce::String(int)> textOf, size_t row)
{
    auto key = std::make_unique<StereoKey>(name, range, std::move(textOf), row, *art);
    key->showChosen(row == chosenPlace);
    key->onChoose = [this, row] { choose(row); };
    key->onKeyboardByPress = [this] { chosen().grabKeyboardFocus(); };
    keys.push_back(key.get());
    return key;
}

juce::String StereoControls::howToChange(const juce::String& usual) const
{
    return "Drag the dial up or right for more. Double-click the dial to return to " + usual + ".";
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
}

void StereoControls::show(const Effect& effect)
{
    const bool isOn = isSwitchedOn(effect);
    dial.setLit(isOn);
    pad.setLit(isOn);
    showValue();
}

} // namespace iconsequence::mixer
