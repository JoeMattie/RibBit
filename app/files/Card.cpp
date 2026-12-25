#include "Card.h"

namespace iconsequence {

juce::Rectangle<int> card::draw(juce::Graphics& g, juce::Rectangle<int> box, const juce::String& title)
{
    constexpr float dimmed = 0.7f;
    g.fillAll(look::colour::page.withAlpha(dimmed));
    g.setColour(look::colour::panel);
    g.fillRoundedRectangle(box.toFloat(), look::size::corner);
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(box.toFloat().reduced(look::size::outline / 2), look::size::corner, look::size::outline);

    auto area = box.reduced(padding);
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawFittedText(title, area.removeFromTop(titleHeight), juce::Justification::centredLeft, 1);
    return area.withTrimmedTop(look::size::gap);
}

} // namespace iconsequence
