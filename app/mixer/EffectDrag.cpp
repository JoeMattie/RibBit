#include "EffectDrag.h"
#include "../controls/DragOnto.h"

namespace iconsequence::mixer {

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
        const juce::Point<int> corner{fits ? pointer.x + away : pointer.x - away - getWidth(), pointer.y + away};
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

EffectDrag::EffectDrag(juce::Component& partWithPlaces, Places placesToUse)
    : part(partWithPlaces), places(std::move(placesToUse)), escape(partWithPlaces, [this] { stop(); })
{
    part.addMouseListener(this, true);
}

EffectDrag::~EffectDrag()
{
    part.removeMouseListener(this);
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
    pressed = places.placeAt(event.getEventRelativeTo(&part).getPosition());
}

void EffectDrag::mouseDrag(const juce::MouseEvent& event)
{
    constexpr int firstPixels = 10; // Less than this is a click.
    if (holder != event.source)
        return;
    if (pressed && event.getDistanceFromDragStart() >= firstPixels)
        begin(*std::exchange(pressed, std::nullopt));
    if (!hasDragged)
        return;
    // Or a release on the button where the drag began would be a click.
    if (auto* button = dynamic_cast<juce::Button*>(event.eventComponent))
        button->setState(juce::Button::buttonNormal);
    if (effect)
        follow(event);
}

void EffectDrag::begin(int place)
{
    effect = places.pickUp(place);
    if (!effect)
        return;
    hasDragged = true;
    picture = std::make_unique<Picture>(places.pictureOf(place));
    pageAround(part).addAndMakeVisible(*picture);
    escape.pressed();
}

void EffectDrag::follow(const juce::MouseEvent& event)
{
    picture->hangAt(event.getEventRelativeTo(picture->getParentComponent()).getPosition());
    effect->below = places.placeAt(event.getEventRelativeTo(&part).getPosition());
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
    pressed.reset();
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
