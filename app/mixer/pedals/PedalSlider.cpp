#include "PedalSlider.h"

namespace iconsequence::mixer {

// How much is left of a slider that does nothing now.
static constexpr float greyLetters = 0.45f, greyCap = 0.35f;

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

void PedalSlider::enablementChanged()
{
    SliderBox::enablementChanged();
    setAlpha(isEnabled() ? 1.0f : greyLetters);
}

void PedalSlider::paint(juce::Graphics& g)
{
    if (isEnabled() && isMouseOverOrDragging())
        drawTouched(g, design->lettersOfSliders(), getLocalBounds(), isMouseButtonDown());
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-place().field.getPosition()); // From here on, places are those on the pedal.
        const float ofCap = isEnabled() ? 1.0f : greyCap / greyLetters;
        (place().isUpright() ? design->cap : design->lyingCap).value().draw(g, capOnPedal(), ofCap);
        g.setFont(look::font::label());
        drawOnPedal(g, design->lettersOfNames(), name, place().name, place().nameAt);
        const auto text = getTextFromValue(getValue());
        auto font = look::font::heading();
        if (place().fitValue) {
            const float width = juce::GlyphArrangement::getStringWidth(font, text);
            const float room = static_cast<float>(place().value.getWidth() - 1);
            if (width > room)
                font.setHorizontalScale(font.getHorizontalScale() * room / width);
        }
        g.setFont(font);
        drawOnPedal(g, design->lettersOfSliders(), text, place().value, place().valueAt);
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = isInNote()});
}

} // namespace iconsequence::mixer
