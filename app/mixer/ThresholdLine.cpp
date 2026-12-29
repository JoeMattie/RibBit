#include "ThresholdLine.h"

namespace iconsequence::mixer {

namespace {
SliderBox::Range rangeOf(const EffectSetting& setting)
{
    return {setting.lowest, setting.highest, setting.read(Compressor{}), setting.perNotch};
}
} // namespace

ThresholdLine::ThresholdLine(const EffectSetting& setting) : SliderBox(setting.name, rangeOf(setting), setting.text)
{
    setSliderStyle(RotaryVerticalDrag);
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    setAccessible(false);
    setTitle(setting.name);
    explain(juce::String(setting.explanation) + ".\nDrag up or down to change. Double-click to return to " +
            setting.text(setting.read(Compressor{})) + ".");
}

float ThresholdLine::lineAt() const
{
    return LoudnessScale::below(static_cast<float>(amount()), static_cast<float>(getHeight()));
}

juce::Rectangle<int> ThresholdLine::labelArea() const
{
    const juce::Rectangle<int> area{8, juce::roundToInt(lineAt()) - 11, 142, 22};
    return area.constrainedWithin(getLocalBounds().reduced(2));
}

bool ThresholdLine::hitTest(int x, int y)
{
    constexpr float reachOfLine = look::size::touchTarget / 2.0f;
    return std::abs(static_cast<float>(y) - lineAt()) <= reachOfLine || labelArea().contains(x, y);
}

void ThresholdLine::resized()
{
    SliderBox::resized();
    // The line goes exactly with the hand.
    const auto wayOfRange = LoudnessScale::below(static_cast<float>(getMinimum()), static_cast<float>(getHeight())) -
                            LoudnessScale::below(static_cast<float>(getMaximum()), static_cast<float>(getHeight()));
    setMouseDragSensitivity(std::max(1, juce::roundToInt(wayOfRange)));
}

// White with a dark edge, because it lies over all colours of the picture.
void ThresholdLine::paint(juce::Graphics& g)
{
    const float thickness = isMouseOverOrDragging() ? 3.0f : 2.0f;
    const auto line = getLocalBounds().toFloat().withHeight(thickness).withY(lineAt() - thickness / 2);
    g.setColour(look::fixed::meterGround);
    g.fillRect(line.expanded(0, 1));
    g.setColour(look::fixed::faderLine);
    g.fillRect(line);

    const auto label = labelArea();
    g.fillRoundedRectangle(label.toFloat(), look::size::corner / 2);
    if (hasKeyboardFocus(false)) {
        constexpr float ring = look::size::focusRing;
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(label.toFloat().reduced(ring / 2), look::size::corner / 2, ring);
    }
    const auto words = label.reduced(8, 0);
    g.setColour(look::fixed::meterGround);
    g.setFont(look::font::label());
    g.drawText(getTitle(), words, juce::Justification::centredLeft, false);
    g.setFont(look::font::heading());
    g.drawText(getTextFromValue(getValue()), words, juce::Justification::centredRight, false);
}

void ThresholdLine::paintOverChildren(juce::Graphics& g)
{
    if (isInNote())
        look::drawInNote(g, labelArea().expanded(2));
}

} // namespace iconsequence::mixer
