#include "EchoPlot.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float besideSteps = 34, underSteps = 17; // For the words at the left and below.
constexpr float afterLastStep = 20;
constexpr float besideTallest = 17; // For the words over the echoes and under them.
} // namespace

EchoPlot::EchoPlot(juce::Rectangle<int> bounds)
    : inside(bounds.toFloat().withTrimmedLeft(besideSteps).withTrimmedBottom(underSteps))
{
}

juce::Rectangle<float> EchoPlot::rowOfWords(bool isLeft) const
{
    auto rest = inside;
    return isLeft ? rest.removeFromTop(besideTallest) : rest.removeFromBottom(besideTallest);
}

float EchoPlot::stepWidth() const
{
    return (inside.getWidth() - beforeSound - afterLastStep) / steps;
}

float EchoPlot::tallest() const
{
    return inside.getHeight() / 2 - besideTallest;
}

float EchoPlot::heightOf(float level) const
{
    return tallest() * std::sqrt(std::min(1.0f, level));
}

float EchoPlot::levelAt(float height) const
{
    const auto share = juce::jlimit(0.0f, 1.0f, height / tallest());
    return share * share;
}

void EchoPlot::paint(juce::Graphics& g, const SentHistory& history) const
{
    g.fillAll(look::colour::panel);
    g.setColour(look::fixed::meterGround);
    g.fillRect(inside);
    paintSound(g, history);
    paintScale(g);
    paintWords(g);
}

// One shape for both sides. It ends at the sound, because nothing has gone in after that.
void EchoPlot::paintSound(juce::Graphics& g, const SentHistory& history) const
{
    const auto& parts = history.parts();
    const auto placeOf = [&](size_t part, float level, float up) {
        const auto stepsAgo = history.ageOfNewest() + (static_cast<float>(part) - 0.5f) / SentHistory::partsInStep;
        return juce::Point{xOf(std::max(0.0f, stepsAgo)), middle() - up * heightOf(level)};
    };
    juce::Path sound;
    sound.startNewSubPath(placeOf(0, parts.front().left, 1));
    for (size_t part = 1; part < parts.size(); ++part)
        sound.lineTo(placeOf(part, parts[part].left, 1));
    for (size_t part = parts.size(); part-- > 0;)
        sound.lineTo(placeOf(part, parts[part].right, -1));
    sound.closeSubPath();

    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(inside.toNearestInt());
    g.setColour(look::fixed::meterGround.interpolatedWith(look::fixed::soundLeft, 0.6f));
    g.fillPath(sound);
}

void EchoPlot::paintScale(juce::Graphics& g) const
{
    constexpr int stepsInBeat = 4, stepsInBar = 16;
    for (int step = 0; step <= steps; ++step) {
        const auto strength = step % stepsInBar == 0 ? 0.3f : step % stepsInBeat == 0 ? 0.15f : 0.055f;
        g.setColour(look::fixed::meterMark.withAlpha(strength));
        g.fillRect(inside.withWidth(1).withX(xOf(static_cast<float>(step)) - 0.5f));
    }
    g.setColour(look::fixed::meterMark.withAlpha(0.43f));
    g.fillRect(inside.withHeight(1).withY(middle() - 0.5f));
}

void EchoPlot::paintWords(juce::Graphics& g) const
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    const juce::Rectangle<float> beside{0, 0, inside.getX() - 5, 16};
    g.drawText("Left", beside.withY(middle() - tallest() / 2 - 8), juce::Justification::centredRight, false);
    g.drawText("Right", beside.withY(middle() + tallest() / 2 - 8), juce::Justification::centredRight, false);

    const juce::Rectangle<float> below{0, inside.getBottom(), 64, underSteps};
    const auto under = [&](const juce::String& text, int step) {
        g.drawText(text, below.withCentre({xOf(static_cast<float>(step)), below.getCentreY()}),
                   juce::Justification::centred, false);
    };
    under("Sound", 0);
    for (int step = 4; step < steps; step += 4)
        under(juce::String(step), step);
    g.drawText(juce::String(steps) + " steps", below.withRightX(inside.getRight()), juce::Justification::centredRight,
               false);
}

} // namespace iconsequence::mixer
