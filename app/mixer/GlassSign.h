#pragma once

#include "../look/Look.h"

namespace iconsequence::mixer {

// A sign of red glass with a lamp behind it, as over the door of a studio, for words that stand dark on the light. With
// the lamp out, the glass is very dark. It is red in every skin. Its light does not move, so a sign is drawn once for
// each size and kept.
class GlassSign {
public:
    static constexpr int reach = 8; // So far around a lit sign, its light falls on what is there.

    static juce::Colour ofWords(bool isLit);

    void paint(juce::Graphics&, juce::Rectangle<int> sign, bool isLit);
    void paintLightAround(juce::Graphics&, juce::Rectangle<int> sign, float strength); // Of a lit one.

private:
    struct Kept {
        juce::Point<int> size;
        float scale = 0; // Pixels of the screen for each unit of the page.
        juce::Image image;
    };
    const juce::Image& pictureOf(const juce::Graphics&, juce::Rectangle<int> sign, bool isLit);

    Kept lit, dark; // With the light around it.
};

} // namespace iconsequence::mixer
