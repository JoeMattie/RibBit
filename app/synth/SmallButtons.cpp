#include "SmallButtons.h"

namespace iconsequence {

namespace {
constexpr float arrowLength = 10.0f;
constexpr float arrowWidth = 16.0f;
constexpr float smallArrow = 0.7f;

// Points to the right at an angle of 0.
void drawArrow(juce::Graphics& g, juce::Point<float> centre, float angle, float size)
{
    juce::Path arrow;
    arrow.addTriangle(-arrowLength / 2, -arrowWidth / 2, -arrowLength / 2, arrowWidth / 2, arrowLength / 2, 0);
    g.fillPath(arrow, juce::AffineTransform::scale(size).rotated(angle).translated(centre));
}
} // namespace

ArrowButton::ArrowButton(const juce::String& title, Points pointsTo) : Button(title), direction(pointsTo)
{
    setTitle(title);
    setTooltip(title);
}

void ArrowButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    const auto angle = direction == Points::right ? 0.0f : juce::MathConstants<float>::pi;
    drawArrow(g, getLocalBounds().toFloat().getCentre(), angle, 1);
}

void SoundNameButton::showName(const juce::String& name, const juce::String& whatItDoes)
{
    setButtonText(name);
    setTitle(kind + ": " + name);
    setTooltip(name + ". " + whatItDoes);
}

void SoundNameButton::resized()
{
    constexpr int halfAnArrow = 6;
    constexpr int besideTheArrow = 4;
    look::setFreeAtRight(*this, getHeight() / 2 + halfAnArrow + besideTheArrow);
}

void SoundNameButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    TextButton::paintButton(g, isHovered, isPressed);
    const auto area = getLocalBounds().toFloat();
    g.setColour(
        findColour(getToggleState() ? textColourOnId : textColourOffId).withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    drawArrow(g, {area.getRight() - area.getHeight() / 2, area.getCentreY()}, juce::MathConstants<float>::halfPi,
              smallArrow);
}

} // namespace iconsequence
