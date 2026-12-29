#include "EchoPlot.h"

namespace iconsequence::mixer {

float EchoPlot::stepWidth() const
{
    constexpr float afterLastStep = 20;
    return (area().getWidth() - beforeSound - afterLastStep) / steps;
}

void EchoPlot::paint(juce::Graphics& g, const SentHistory& history) const
{
    paintEmpty(g);
    paintSound(g, history);
    paintScale(g);
    paintMiddle(g);
    paintNamesOfSides(g);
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
    g.reduceClipRegion(area().toNearestInt());
    g.setColour(onGround(look::fixed::soundLeft, 0.6f));
    g.fillPath(sound);
}

void EchoPlot::paintScale(juce::Graphics& g) const
{
    constexpr int stepsInBeat = 4, stepsInBar = 16;
    for (int step = 0; step <= steps; ++step)
        paintLine(g, xOf(static_cast<float>(step)),
                  step % stepsInBar == 0 ? 0.3f : step % stepsInBeat == 0 ? 0.15f : 0.055f);
    paintWordsBelow(g, "Sound", xOf(0));
    for (int step = 4; step < steps; step += 4)
        paintWordsBelow(g, juce::String(step), xOf(static_cast<float>(step)));
    g.drawText(juce::String(steps) + " steps", rowBelow().withRightX(area().getRight()),
               juce::Justification::centredRight, false);
}

} // namespace iconsequence::mixer
