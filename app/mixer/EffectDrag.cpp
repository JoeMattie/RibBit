#include "EffectDrag.h"
#include "../controls/DragOnto.h"

namespace iconsequence::mixer {

namespace {
constexpr int firstPixels = 10;       // Less than this is a click.
constexpr int firstPixelsOfSwipe = 8; // From here on, JUCE slides the shelf.
constexpr int holdMilliseconds = 300; // As for a block of the song.
} // namespace

class EffectDrag::Picture final : public juce::Component {
public:
    explicit Picture(juce::Image imageToShow) : image(std::move(imageToShow))
    {
        setSize(image.getWidth() / 2, image.getHeight() / 2);
        setInterceptsMouseClicks(false, false);
        setAccessible(false); // It says nothing that its place does not say.
        setAlwaysOnTop(true);
    }

    /// Beside the pointer, so that the place below it can be read.
    void hangAt(juce::Point<int> pointer)
    {
        constexpr int away = 12;
        const auto page = getParentComponent()->getLocalBounds();
        const bool fits = pointer.x + away + getWidth() <= page.getRight();
        const bool fitsBelow = pointer.y + away + getHeight() <= page.getBottom();
        const juce::Point<int> corner{fits ? pointer.x + away : pointer.x - away - getWidth(),
                                      fitsBelow ? pointer.y + away : pointer.y - away - getHeight()};
        setBounds(getLocalBounds().withPosition(corner).constrainedWithin(page));
    }

    void paint(juce::Graphics& g) override
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(image, getLocalBounds().toFloat());
    }

private:
    const juce::Image image;
};

DraggedEffect::Role DraggedEffect::roleOf(int place) const
{
    if (place == from)
        return Role::old;
    if (!takes.at(static_cast<size_t>(place)))
        return Role::none;
    return place == below ? Role::below : Role::canTake;
}

juce::String DraggedEffect::namesInRoom(int width) const
{
    const auto fits = [width](const juce::String& line) {
        return juce::GlyphArrangement::getStringWidthInt(look::font::readout(), line) <= width;
    };
    if (fits(bothNames))
        return bothNames;
    const auto ofPedal = bothNames.upToFirstOccurrenceOf(" (", false, false);
    const auto kind = bothNames.fromFirstOccurrenceOf(" (", true, false).trimStart();
    return fits(ofPedal) && fits(kind) ? ofPedal + "\n" + kind : name;
}

EffectDrag::EffectDrag(std::vector<juce::Component*> partsWithPlaces, Places placesToUse)
    : parts(std::move(partsWithPlaces)), places(std::move(placesToUse)), escape(*parts.front(), [this] { stop(); })
{
    for (auto* part : parts)
        part->addMouseListener(this, true);
}

EffectDrag::~EffectDrag()
{
    for (auto* part : parts)
        part->removeMouseListener(this);
}

void EffectDrag::mouseDown(const juce::MouseEvent& event)
{
    const bool isOtherDown = holder && *holder != event.source && holder->isDragging();
    if (isOtherDown)
        return;
    endPress(); // In case the last release never arrived.
    if (!event.mods.isLeftButtonDown() || event.mods.isPopupMenu())
        return;
    holder = event.source;
    pageOfPress = &pageAround(*event.eventComponent);
    hand = event.eventComponent->localPointToGlobal(event.position);
    pressed = places.gripOf(event);
    if (pressed && pressed->needsHold)
        hold.startTimer(holdMilliseconds);
}

void EffectDrag::mouseDrag(const juce::MouseEvent& event)
{
    if (holder != event.source)
        return;
    const int moved = event.getDistanceFromDragStart();
    if (pressed && pressed->needsHold && moved >= firstPixelsOfSwipe)
        letGoOfGrip();
    else if (pressed && !pressed->needsHold && moved >= firstPixels)
        begin();
    if (!hasDragged)
        return;
    // Or a release on the button where the drag began would be a click.
    if (auto* button = dynamic_cast<juce::Button*>(event.eventComponent))
        button->setState(juce::Button::buttonNormal);
    if (effect)
        follow(event);
}

void EffectDrag::begin()
{
    const int place = pressed->place;
    letGoOfGrip();
    effect = pageOfPress != nullptr ? places.pickUp(place) : std::nullopt;
    if (!effect)
        return;
    hasDragged = true;
    picture = std::make_unique<Picture>(places.pictureOf(place));
    pageOfPress->addAndMakeVisible(*picture);
    escape.pressed();
    placesHaveMoved(); // A hand that holds it still sees that it has it.
}

void EffectDrag::letGoOfGrip()
{
    hold.stopTimer();
    pressed.reset();
}

void EffectDrag::follow(const juce::MouseEvent& event)
{
    hand = event.eventComponent->localPointToGlobal(event.position);
    placesHaveMoved();
    if (effect)
        onPointer(hand);
}

void EffectDrag::placesHaveMoved()
{
    if (!effect)
        return;
    if (picture->getParentComponent() != nullptr)
        picture->hangAt(picture->getParentComponent()->getLocalPoint(nullptr, hand).roundToInt());
    effect->below = places.placeAt(hand);
    onMove(&*effect);
}

void EffectDrag::mouseUp(const juce::MouseEvent& event)
{
    if (holder != event.source)
        return;
    if (MouseCarry::isMouseLost())
        stop();
    if (effect)
        follow(event);
    const auto dropped = effect;
    endPress();
    if (dropped && dropped->below && *dropped->below != dropped->from)
        onDrop(dropped->from, *dropped->below);
}

void EffectDrag::endPress()
{
    stop();
    holder.reset();
    letGoOfGrip();
    if (std::exchange(hasDragged, false))
        escape.released();
}

void EffectDrag::stop()
{
    picture.reset();
    if (std::exchange(effect, std::nullopt))
        onMove(nullptr);
}

} // namespace iconsequence::mixer
