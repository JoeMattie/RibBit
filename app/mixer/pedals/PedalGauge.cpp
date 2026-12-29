#include "PedalGauge.h"

namespace iconsequence::mixer {

float PedalGauge::angleAt(float decibels) const
{
    return juce::jmap(dial.clipValue(decibels), dial.getStart(), dial.getEnd(), -120.0f, 120.0f);
}

void PedalGauge::drawNeedle(juce::Graphics& g, float decibels) const
{
    constexpr float tail = 7, halfOfTip = 0.4f, halfOfTail = 1.5f;
    const auto shape = [this](float wider) {
        juce::Path outline;
        outline.startNewSubPath(-halfOfTip - wider, -toTip - wider);
        outline.lineTo(halfOfTip + wider, -toTip - wider);
        outline.lineTo(halfOfTail + wider, tail + wider);
        outline.lineTo(-halfOfTail - wider, tail + wider);
        outline.closeSubPath();
        return outline;
    };
    const auto onDial = juce::AffineTransform::rotation(juce::degreesToRadians(angleAt(decibels)))
                            .scaled(1, height)
                            .translated(middle);
    g.setColour(juce::Colours::black.withAlpha(0.12f));
    for (const float wider : {0.8f, 0.4f, 0.0f})
        g.fillPath(shape(wider), onDial.translated(0, 1.25f)); // Its soft shadow.
    g.setColour(juce::Colour{0xffce161e});
    g.fillPath(shape(0), onDial);
}

} // namespace iconsequence::mixer
