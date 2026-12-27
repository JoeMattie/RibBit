#include "SynthDisplay.h"
#include "ValueText.h"
#include "WaveShape.h"

#include <utility>

namespace iconsequence {

namespace {
constexpr int litForMs = 600;
constexpr float sideMargin = 10.0f;
constexpr float topMargin = 7.0f;
constexpr float lineThickness = 2.0f;
constexpr float lightOfFill = 0.16f;
constexpr float lightOfBackground = 0.08f;
constexpr float heightOfMiddleMark = 6.0f;
} // namespace

SynthDisplay::SynthDisplay(const OpenInstrument& openInstrument)
    : instrument(openInstrument), sound(openInstrument.soundHere()), shown(fromInstrument())
{
    setTitle("Display");
    refresh();
}

SynthDisplay::Shown SynthDisplay::fromInstrument() const
{
    const auto waveform = static_cast<Waveform>(juce::roundToInt(instrument.value(controlInfo(Control::waveform))));
    return {waveform, hasWidth(waveform) ? instrument.value(controlInfo(Control::width)) : 50};
}

void SynthDisplay::refresh()
{
    setEnabled(!instrument.isEmptySlot());
    const auto now = fromInstrument();
    const auto soundNow = instrument.soundHere();
    const auto isOtherSound = std::exchange(sound, soundNow) != soundNow;
    if (const auto isChanged = std::exchange(shown, now) != now; isChanged || isOtherSound) {
        isLit = isChanged && !isOtherSound;
        if (isLit)
            startTimer(litForMs);
        repaint();
    }
    const auto name = valueText(controlInfo(Control::waveform), static_cast<double>(now.waveform));
    setDescription("One cycle of " + name
                   + (hasWidth(now.waveform) ? ", Width " + valueText(controlInfo(Control::width), now.width) : ""));
}

void SynthDisplay::timerCallback()
{
    stopTimer();
    isLit = false;
    repaint();
}

juce::Rectangle<float> SynthDisplay::waveArea() const
{
    return getLocalBounds().toFloat().reduced(sideMargin, topMargin);
}

void SynthDisplay::paint(juce::Graphics& g)
{
    const auto edge = getLocalBounds().toFloat().reduced(look::size::outline / 2);
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(edge, look::size::corner);
    if (isLit) {
        g.setColour(look::colour::active.withAlpha(lightOfBackground));
        g.fillRoundedRectangle(edge, look::size::corner);
    }
    g.setColour(isLit ? look::colour::active : look::colour::outline);
    g.drawRoundedRectangle(edge, look::size::corner, look::size::outline);
    paintWave(g);
}

void SynthDisplay::paintWave(juce::Graphics& g) const
{
    const auto area = waveArea();
    const auto wave = waveShape(shown.waveform, shown.width, area);
    g.setColour(look::colour::divider);
    g.fillRect(area.withY(wave.silence - 0.5f).withHeight(1));
    g.fillRect(juce::Rectangle{1.0f, heightOfMiddleMark}.withCentre({area.getCentreX(), wave.silence}));

    auto body = wave.line;
    body.lineTo(area.getRight(), wave.silence);
    body.lineTo(area.getX(), wave.silence);
    body.closeSubPath();
    const auto ink = look::colour::active.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f);
    g.setColour(ink.withMultipliedAlpha(lightOfFill));
    g.fillPath(body);
    g.setColour(ink);
    g.strokePath(wave.line, juce::PathStrokeType{lineThickness, juce::PathStrokeType::curved});
}

std::unique_ptr<juce::AccessibilityHandler> SynthDisplay::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence
