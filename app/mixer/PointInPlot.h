#pragma once

#include "EffectSettings.h"
#include "EqSettings.h"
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

// After a drag to the side. It is one that hertzText() can say, so that a person reads what the song has.
template <typename Frequency>
Frequency timesHigher(Frequency before, double times)
{
    if (juce::exactlyEqual(times, 1.0)) // Only up or down.
        return before;
    return Frequency{asInText(nearest<Frequency>(before.value() * times).value())};
}

// As so many presses of an arrow key change it on its slider.
Effect stepped(Effect, const EffectSetting&, int steps);

// Where one that lies outside is shown, so that a hand can still take it.
juce::Point<float> keptInside(const TonePlot&, juce::Point<float>);

void drawCircle(juce::Graphics&, juce::Point<float> middle, juce::Colour);
void drawRing(juce::Graphics&, juce::Point<float> middle, bool hasKeyboard); // Around the chosen one.
void drawInNote(juce::Graphics&, juce::Point<float> middle);                 // The edge of what a note changes.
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

// A picture with such points. A press on it brings the keyboard, and then the arrow keys move the chosen point.
class PictureWithPoints : public juce::Component, public juce::SettableTooltipClient {
public:
    // Without this, JUCE would give the keyboard to the first control near the picture, such as a send of Track 1.
    PictureWithPoints() { setWantsKeyboardFocus(true); }

    bool keyPressed(const juce::KeyPress&) final;
    void focusGained(FocusChangeType) final { repaint(); }
    void focusLost(FocusChangeType) final { repaint(); }

private:
    virtual void stepBy(juce::Point<int> way) = 0; // One to the right or up is 1.
};

} // namespace iconsequence::mixer
