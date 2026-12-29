#include "RouteButton.h"
#include "../synth/SmallButtons.h"
#include "EffectNames.h"

namespace iconsequence::mixer {

namespace {
bool isForSends(const Song& song, int place)
{
    const auto& effect = effectAt(song, place);
    return rackOf(place) == Rack::tracks &&
           (std::holds_alternative<Delay>(effect) || std::holds_alternative<Reverb>(effect));
}
} // namespace

RouteButton::RouteButton() : Button({}) {}

void RouteButton::show(const Song& song, int place)
{
    const bool isSend = isForSends(song, place);
    above = isSend ? "Send to" : "";
    words = isSend ? "Master" : "Insert";
    setTitle(isSend ? above + " " + words : words);
    setEnabled(isSend);
    repaint();
}

void RouteButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    constexpr int margin = 6, aboveAndBelow = 4, heightAbove = 15;
    const float strength = isEnabled() ? 1.0f : 0.6f;
    g.setColour(look::colour::text.withMultipliedAlpha(strength));
    ArrowOfList::draw(g, *this);
    auto area = getLocalBounds().withTrimmedLeft(margin).withTrimmedRight(ArrowOfList::room);
    g.setFont(look::font::body());
    if (above.isEmpty())
        return g.drawText(words, area, juce::Justification::centred, false);
    area.reduce(0, aboveAndBelow);
    const auto top = area.removeFromTop(heightAbove);
    g.setFont(look::font::body().boldened());
    g.drawText(words, area, juce::Justification::centred, false);
    g.setColour(look::colour::textQuiet.withMultipliedAlpha(strength));
    g.setFont(look::font::label());
    g.drawText(above, top, juce::Justification::centred, false);
}

} // namespace iconsequence::mixer
