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

void ArrowOfList::draw(juce::Graphics& g, const juce::Button& button)
{
    constexpr float fromTheEdge = 12;
    const auto area = button.getLocalBounds().toFloat();
    drawArrow(g, {area.getRight() - fromTheEdge, area.getCentreY()}, juce::MathConstants<float>::halfPi, smallArrow);
}

void SoundNameButton::showName(const juce::String& name, const juce::String& whatItDoes)
{
    wholeName = name;
    fitWords();
    setTitle(kind + ": " + name);
    setTooltip(name + ". " + whatItDoes);
}

bool SoundNameButton::haveRoom(const juce::String& words, const juce::Font& font) const
{
    constexpr int atTheLeft = 6;
    const int room = getWidth() - atTheLeft - arrowRoom();
    for (const auto& word : juce::StringArray::fromTokens(words, " ", {})) // One that is too wide is a line as well.
        if (juce::GlyphArrangement::getStringWidthInt(font, word) > room)
            return false;
    juce::AttributedString text{words};
    text.setFont(font);
    juce::TextLayout layout;
    layout.createLayout(text, static_cast<float>(room));
    return layout.getNumLines() <= 2;
}

void SoundNameButton::fitWords()
{
    setButtonText(wholeName);
    if (size == Room::usual || getWidth() == 0)
        return;
    const bool isSmall = !haveRoom(wholeName, look::font::body());
    look::setSmallWords(*this, isSmall);
    if (!isSmall)
        return;
    const bool hasRemark = wholeName.endsWithChar(')') && wholeName.contains(" (");
    const auto remark = hasRemark ? wholeName.fromLastOccurrenceOf(" (", true, false) : juce::String{};
    auto name = wholeName.dropLastCharacters(remark.length());
    while (!haveRoom(getButtonText(), look::font::label()) && name.isNotEmpty()) {
        name = name.dropLastCharacters(1).trimEnd();
        setButtonText(name + juce::String::fromUTF8("\xe2\x80\xa6") + remark);
    }
}

int SoundNameButton::arrowRoom() const
{
    constexpr int halfAnArrow = 6;
    constexpr int besideTheArrow = 4;
    return size == Room::narrow ? ArrowOfList::room : getHeight() / 2 + halfAnArrow + besideTheArrow;
}

void SoundNameButton::resized()
{
    look::setFreeAtRight(*this, arrowRoom());
    fitWords();
}

void SoundNameButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    TextButton::paintButton(g, isHovered, isPressed);
    const auto area = getLocalBounds().toFloat();
    g.setColour(
        findColour(getToggleState() ? textColourOnId : textColourOffId).withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    if (size == Room::narrow)
        return ArrowOfList::draw(g, *this);
    drawArrow(g, {area.getRight() - area.getHeight() / 2, area.getCentreY()}, juce::MathConstants<float>::halfPi,
              smallArrow);
}

} // namespace iconsequence
