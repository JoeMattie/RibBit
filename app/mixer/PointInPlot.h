#pragma once

#include "TonePlot.h"

namespace iconsequence::mixer {

// What the points in the large views of effects have in common. A hand can take one and drag it.
namespace point {

inline constexpr float radius = 10.0f;
inline constexpr float reach = look::size::touchTarget / 2.0f; // Around its middle.
inline constexpr float slip = 5.0f; // How far the mouse or a finger may slip in any direction.

// How far a hand has gone in one direction. The first bit does not count, so that a tap moves nothing.
inline float withoutSlip(float moved)
{
    return moved - juce::jlimit(-slip, slip, moved);
}

// A hand can go so far beyond the edge that the number would be too large for an int.
template <typename Amount>
Amount nearest(double value)
{
    return Amount{juce::roundToInt(juce::jlimit<double>(Amount::lowest, Amount::highest, value))};
}

// Where one that lies outside is shown, so that a hand can still take it.
juce::Point<float> keptInside(const TonePlot&, juce::Point<float>);

void drawCircle(juce::Graphics&, juce::Point<float> middle, juce::Colour);
void drawRing(juce::Graphics&, juce::Point<float> middle);   // Around the chosen one.
void drawInNote(juce::Graphics&, juce::Point<float> middle); // The edge of what an automation note changes.
// Dark inside, with a letter or without one.
void drawEmpty(juce::Graphics&, juce::Point<float> middle, float radiusOfThis, const juce::String& letter);

// Words beside the points of a picture, in one row. Each begins beside its point, because a tall one reaches into the
// row, and never on the words before it. To measure them costs far more than to draw them, so a picture keeps them.
class WordsBeside {
public:
    explicit WordsBeside(juce::Rectangle<float> rowToUse) : row(rowToUse), end(rowToUse.getX()) {}

    struct Word {
        juce::String text;
        bool isBold = false;
    };
    void add(std::initializer_list<Word>, float rightOfPoint);
    void paint(juce::Graphics&) const;

private:
    struct Placed {
        Word word;
        juce::Rectangle<float> area;
    };
    juce::Rectangle<float> row;
    float end;
    std::vector<Placed> all;
};

} // namespace point
} // namespace iconsequence::mixer
