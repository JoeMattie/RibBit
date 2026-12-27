#include "SharpSquare.h"
#include "../grid/RaisedKey.h"

namespace iconsequence {

SharpSquare::SharpSquare(const juce::Component& component, const juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto pixels = grid::Pixels::under(component, g);
    pixelsInUnit = pixels.perUnit;
    // Rounding may have made it smaller by a hair.
    side = static_cast<int>(static_cast<float>(area.getWidth()) * pixelsInUnit + 0.01f);
    const auto onScreen = (pixels.origin + area.getPosition().toFloat() * pixelsInUnit).roundToInt().toFloat();
    corner = (onScreen - pixels.origin) / pixelsInUnit;
}

void SharpSquare::draw(juce::Graphics& g, const juce::Image& picture) const
{
    if (!picture.isValid())
        return;
    const auto size = static_cast<float>(side) / static_cast<float>(picture.getWidth()) / pixelsInUnit;
    g.drawImageTransformed(picture, juce::AffineTransform::scale(size).translated(corner));
}

} // namespace iconsequence
