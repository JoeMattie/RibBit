#include "PedalNeedle.h"

namespace iconsequence::mixer {

float needleAngle(juce::Range<float> dial, float decibels)
{
    return juce::jmap(dial.clipValue(decibels), dial.getStart(), dial.getEnd(), -120.0f, 120.0f);
}

void drawNeedle(juce::Graphics& g, const PedalNeedle& needle, float degreesFromTop)
{
    constexpr float tail = 7, halfOfTip = 0.4f, halfOfTail = 1.5f;
    const auto shape = [&needle](float wider) {
        juce::Path outline;
        outline.startNewSubPath(-halfOfTip - wider, -needle.tip - wider);
        outline.lineTo(halfOfTip + wider, -needle.tip - wider);
        outline.lineTo(halfOfTail + wider, tail + wider);
        outline.lineTo(-halfOfTail - wider, tail + wider);
        outline.closeSubPath();
        return outline;
    };
    const auto onDial = juce::AffineTransform::rotation(juce::degreesToRadians(degreesFromTop))
                            .scaled(1, needle.heightOfDial)
                            .translated(needle.middle);
    g.setColour(juce::Colours::black.withAlpha(0.12f));
    for (const float wider : {0.8f, 0.4f, 0.0f})
        g.fillPath(shape(wider), onDial.translated(0, 1.25f)); // Its soft shadow.
    g.setColour(needle.colour);
    g.fillPath(shape(0), onDial);
}

} // namespace iconsequence::mixer
