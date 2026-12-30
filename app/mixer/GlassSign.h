#pragma once

#include "../look/Look.h"

namespace iconsequence::mixer {

// A studio-glass sign with a lamp behind it, as over the door of a studio, for words that stand dark on the light.
// With the lamp out, the glass is dark. Its light does not move, so a sign is drawn once for each size and kept.
class GlassSign {
public:
    static constexpr int reach = 8; // So far around a lit sign, its light falls on what is there.

    struct Palette {
        juce::Colour atEdge, around, before; // Lit glass radial gradient around the lamp in the middle.
        juce::Colour frame, topOfFrame;      // Lit metallic/tinted rim.
        juce::Colour darkEdge, darkAround, darkBefore;
        juce::Colour darkFrame, darkTopOfFrame;
        juce::Colour glow;
        juce::Colour wordsLit, wordsDark;
        float shineLit = 0.2f, shineDark = 0.1f;
        float edgeShade = 0.2f;
        float glowAtEdge = 0.31f;
    };

    static const Palette& redFx();     // Red studio glass for FX slots (same in every skin).
    static const Palette& boneWhite(); // Black unlit / warm bone-white backlit studio glass for MUTE and SOLO.

    explicit GlassSign(const Palette& paletteToUse = redFx()) : palette(paletteToUse) {}

    static juce::Colour ofWords(bool isLit, const Palette& paletteToUse = redFx());
    juce::Colour wordColour(bool isLit) const { return ofWords(isLit, palette); }

    void paint(juce::Graphics&, juce::Rectangle<int> sign, bool isLit);
    void paintLightAround(juce::Graphics&, juce::Rectangle<int> sign, float strength); // Of a lit one.

private:
    struct Kept {
        juce::Point<int> size;
        float scale = 0; // Pixels of the screen for each unit of the page.
        juce::Image image;
    };
    const juce::Image& pictureOf(const juce::Graphics&, juce::Rectangle<int> sign, bool isLit);

    Palette palette;
    Kept lit, dark; // With the light around it.
};

} // namespace iconsequence::mixer
