#include "TwoRowLayout.h"
#include "PianoLayout.h"

#include <algorithm>

namespace iconsequence {

namespace {

constexpr int bottomKeys = 25; // Two octaves and one key.
constexpr int topKeys = bottomKeys - 1;
constexpr int keysBeforeStart = 1;
constexpr int semitonesToNextRow = 5; // From a bottom key to the top key on its right edge.
constexpr Pitch lastStart{96};        // C-5. The top row reaches C-7 from here.

constexpr float topKeyWidth = 0.6f; // Of a bottom key.
constexpr float topKeyHeight = 0.56f;

/// The note of a key, counted from the left end of its row. Empty below C-0 and above C-7.
std::optional<Pitch> noteAt(KeyRow row, int place, Pitch start)
{
    const int inBottomRow = start.value() - keysBeforeStart + place;
    return Pitch::from(row == KeyRow::bottom ? inBottomRow : inBottomRow + semitonesToNextRow);
}

juce::Rectangle<float> boundsOf(KeyRow row, int place, juce::Rectangle<float> area)
{
    const float width = area.getWidth() / bottomKeys;
    const float left = area.getX() + static_cast<float>(place) * width;
    if (row == KeyRow::bottom)
        return {left, area.getY(), width, area.getHeight()};
    const float topWidth = width * topKeyWidth;
    return {left + width - topWidth / 2, area.getY(), topWidth, area.getHeight() * topKeyHeight};
}

struct KeyColours {
    juce::Colour fill;
    juce::Colour text;
};

KeyColours coloursOf(Key key, bool isLight, bool isDown)
{
    if (isDown)
        return {look::colour::active, look::colour::textOnActive};
    if (!isLight)
        return {look::colour::rowKeyDark, look::colour::textOnDark};
    const bool isTop = key.row == KeyRow::top;
    return {isTop ? look::colour::topKeyLight : look::colour::bottomKeyLight, look::colour::textOnBright};
}

constexpr float circleSize = 12.0f;

void drawCircleOfC(juce::Graphics& g, juce::Point<float> centre)
{
    constexpr float edge = 1.0f;
    const auto circle = juce::Rectangle<float>{circleSize, circleSize}.withCentre(centre);
    g.setColour(look::colour::goldOfC);
    g.fillEllipse(circle);
    g.setColour(look::colour::goldOfCEdge);
    g.drawEllipse(circle.reduced(edge / 2), edge);
}

/// Looks like a key of the computer, so that nobody takes its letter for the name of a note.
void drawComputerKey(juce::Graphics& g, const juce::String& letter, juce::Rectangle<float> area)
{
    constexpr float width = 14.0f;
    constexpr float height = 13.0f;
    const auto cap = area.withSizeKeepingCentre(width, height);
    g.drawRoundedRectangle(cap, 3.0f, 1.0f);
    g.drawText(letter, cap, juce::Justification::centred, false);
}

void drawKeyInRow(juce::Graphics& g, Key key, juce::Rectangle<float> whole, const RootAndScale& scale,
                  const KeyState& state)
{
    const bool isTop = key.row == KeyRow::top;
    const bool isLight = scale.contains(key.pitch);
    const auto colours = coloursOf(key, isLight, state.isDown);
    // Keys hang from the top edge, so only their lower corners look round.
    constexpr float cornerOfKey = 3.0f;
    auto shape = whole.reduced(0.5f, 0).withTop(-look::size::corner);
    if (state.isDown)
        shape.removeFromBottom(3.0f);
    g.setColour(colours.fill);
    g.fillRoundedRectangle(shape, cornerOfKey);
    // The top row lies on other keys, and dark neighbours in the bottom row would look like one key.
    if (isTop || (!isLight && !state.isDown)) {
        g.setColour(look::colour::rowKeyEdge);
        g.drawRoundedRectangle(shape, cornerOfKey, look::size::outline);
    }

    constexpr float heightOfName = 15.0f;
    auto words = whole.withTrimmedBottom(1.0f);
    auto name = words.removeFromBottom(heightOfName);
    constexpr float circleAboveName = 5.0f;
    if (piano::isC(key.pitch))
        drawCircleOfC(g, {whole.getCentreX(), name.getY() - circleAboveName});

    g.setColour(colours.text);
    g.setFont(look::font::label());
    if (state.letter.isNotEmpty())
        drawComputerKey(g, state.letter,
                        isTop ? words.withTrimmedBottom(circleSize) : name.removeFromRight(name.getWidth() * 0.47f));
    if (scale.isRoot(key.pitch))
        g.setFont(look::font::label().boldened());
    g.drawText(piano::noteNameOf(key.pitch), name, juce::Justification::centred, false);
}

} // namespace

Pitch TwoRowLayout::nearestStart(int pitch) const
{
    const int semitones = std::clamp(pitch, Pitch::lowest, lastStart.value()) - Pitch::lowest;
    const int octave = (semitones + semitonesPerOctave / 2) / semitonesPerOctave;
    return Pitch(Pitch::lowest + octave * semitonesPerOctave);
}

KeySpan TwoRowLayout::keysInView(Pitch start) const
{
    const int first = start.value() - keysBeforeStart;
    return {Pitch::clamped(first), Pitch::clamped(first + topKeys - 1 + semitonesToNextRow)};
}

std::optional<Key> TwoRowLayout::keyAt(juce::Point<float> point, Pitch start, juce::Rectangle<float> area) const
{
    if (!area.contains(point))
        return std::nullopt;
    const float width = area.getWidth() / bottomKeys;
    const int place = std::min(static_cast<int>((point.x - area.getX()) / width), bottomKeys - 1);
    for (const int topPlace : {place - 1, place})
        if (topPlace >= 0 && topPlace < topKeys && boundsOf(KeyRow::top, topPlace, area).contains(point))
            if (const auto pitch = noteAt(KeyRow::top, topPlace, start))
                return Key(*pitch, KeyRow::top);
    if (const auto pitch = noteAt(KeyRow::bottom, place, start))
        return Key(*pitch);
    return std::nullopt;
}

void TwoRowLayout::paint(juce::Graphics& g, Pitch start, juce::Rectangle<float> area,
                         const std::function<KeyState(Key)>& stateOf) const
{
    for (const KeyRow row : {KeyRow::bottom, KeyRow::top})
        for (int place = 0; place < (row == KeyRow::bottom ? bottomKeys : topKeys); ++place) {
            const auto pitch = noteAt(row, place, start);
            const auto bounds = boundsOf(row, place, area);
            if (pitch && g.getClipBounds().toFloat().intersects(bounds))
                drawKeyInRow(g, Key(*pitch, row), bounds, scale, stateOf(Key(*pitch, row)));
        }
}

} // namespace iconsequence
