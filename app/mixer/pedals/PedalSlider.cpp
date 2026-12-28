#include "PedalSlider.h"

namespace iconsequence::mixer {

PedalSlider::PedalSlider(const juce::String& nameToShow, const Range& range, std::function<juce::String(int)> textOf,
                         std::shared_ptr<const PedalDesign> designToUse, size_t placeOnPedal)
    : SliderBox(nameToShow, range, std::move(textOf)),
      name(nameToShow),
      design(std::move(designToUse)),
      index(placeOnPedal)
{
    const auto way = place().highest - place().lowest;
    const bool isUpright = place().isUpright();
    setSliderStyle(isUpright ? RotaryVerticalDrag : RotaryHorizontalDrag);
    setMouseDragSensitivity(juce::roundToInt(way.getDistanceFromOrigin()));
    setMouseCursor(isUpright ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
}

juce::Point<float> PedalSlider::capOnPedal()
{
    const auto way = place().highest - place().lowest;
    return place().lowest + way * static_cast<float>(valueToProportionOfLength(getValue()));
}

void PedalSlider::paint(juce::Graphics& g)
{
    if (isEnabled() && isMouseOverOrDragging())
        drawTouched(g, design->letters, getLocalBounds(), isMouseButtonDown());
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-place().field.getPosition()); // From here on, places are those on the pedal.
        (place().isUpright() ? design->cap : design->lyingCap).value().draw(g, capOnPedal());
        g.setFont(look::font::label());
        drawOnPedal(g, design->letters, name, place().name, place().nameAt);
        g.setFont(look::font::heading());
        drawOnPedal(g, design->letters, getTextFromValue(getValue()), place().value, place().valueAt);
    }
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
}

void PedalSlider::paintOverChildren(juce::Graphics& g)
{
    if (isInNote())
        drawInNoteOnPedal(g, getLocalBounds());
}

} // namespace iconsequence::mixer
