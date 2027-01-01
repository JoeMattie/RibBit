#include "TwoRowLayout.h"
#include "../grid/RaisedKey.h"
#include "PianoLayout.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr int semitonesToNextRow = 5; // From a bottom key to the top key on its right edge.
constexpr Pitch lastStart{96};        // C-5. The top row reaches C-7 from here.

constexpr float topKeyWidth = 0.6f; // Of a bottom key.
constexpr float topKeyHeight = 0.56f;

juce::Rectangle<float> boundsOf(KeyRow row, int place, juce::Rectangle<float> area, int bottomKeys)
{
    const float width = area.getWidth() / static_cast<float>(bottomKeys);
    const float left = area.getX() + static_cast<float>(place) * width;
    if (row == KeyRow::bottom)
        return {left, area.getY(), width, area.getHeight()};
    const float topWidth = width * topKeyWidth;
    return {left + width - topWidth / 2, area.getY(), topWidth, area.getHeight() * topKeyHeight};
}

struct KeyColours {
    juce::Colour fill;
    juce::Colour text;
    bool hasEdge; ///< The top row lies on other keys, and dark neighbours in the bottom row would look like one key.
};

/// Both for the keys and for the overview.
KeyColours coloursOf(Key key, const RootAndScale& scale, bool isDown = false)
{
    const bool isTop = key.row == KeyRow::top;
    const bool isDark = !scale.contains(key.pitch);
    if (isDown && isDark)
        return {look::colour::heldDarkKey, look::colour::textOnHeldDarkKey, isTop};
    if (isDown)
        return {look::colour::active, look::colour::textOnActive, isTop};
    if (isDark)
        return {look::colour::rowKeyDark, look::colour::textOnDark, true};
    return {isTop ? look::colour::topKeyLight : look::colour::bottomKeyLight, look::colour::textOnBright, isTop};
}

constexpr float circleSize = 12.0f;

float dotDiameter(float perUnit) { return std::max(5.4f, 5.7f * perUnit); }

int edgeLineOf(int keyWidth) { return std::max(1, juce::roundToInt(static_cast<float>(keyWidth) / 12.0f)); }

void drawCircleOfC(juce::Graphics& g, juce::Point<float> centre, float size = circleSize, float edge = 1.0f)
{
    const auto circle = juce::Rectangle<float>{size, size}.withCentre(centre);
    g.setColour(look::colour::goldOfC);
    g.fillEllipse(circle);
    g.setColour(look::colour::goldOfCEdge);
    g.drawEllipse(circle.reduced(edge / 2), edge);
}

void drawKeyInRow(juce::Graphics& g, Key key, juce::Rectangle<float> whole, const RootAndScale& scale,
                  const KeyState& state)
{
    const bool isTop = key.row == KeyRow::top;
    const auto colours = coloursOf(key, scale, state.isDown);
    // Keys hang from the top edge, so only their lower corners look round.
    constexpr float cornerOfKey = 3.0f;
    auto shape = whole.reduced(0.5f, 0).withTop(-look::size::corner);
    if (state.isDown)
        shape.removeFromBottom(3.0f);
    g.setColour(colours.fill);
    g.fillRoundedRectangle(shape, cornerOfKey);
    if (colours.hasEdge) {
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

/// The keys of the overview, in pixels from its upper left corner. They are only a few pixels wide. So they all have
/// the same number of whole ones, or some would look thicker than others.
struct SmallKeys {
    SmallKeys(juce::Rectangle<float> keys, const grid::Pixels& pixels, int smallKeys)
        : perUnit(pixels.perUnit),
          corner(keys.getPosition()),
          keyWidth(juce::roundToInt(keys.getWidth() * perUnit) / smallKeys),
          height(juce::roundToInt(keys.getHeight() * perUnit)),
          topHeight(juce::roundToInt(static_cast<float>(height) * topKeyHeight)),
          line(edgeLineOf(keyWidth))
    {
    }

    juce::AffineTransform toUnits() const
    {
        return juce::AffineTransform::scale(1.0f / perUnit).translated(corner.x, corner.y);
    }

    /// Without the line to the next key.
    juce::Rectangle<int> bottomKey(int place) const { return {place * keyWidth, 0, keyWidth - line, height}; }

    /// The one on the line after a bottom key, with its edge.
    juce::Rectangle<int> topKey(int place) const
    {
        // Between narrower ones, no pixel would be left for the bottom key. So they share their edges.
        constexpr int smallestWithGaps = 8;
        const int onEachSide = juce::roundToInt(static_cast<float>(keyWidth) * 0.34f);
        const int width = line + (keyWidth < smallestWithGaps ? keyWidth : 2 * onEachSide);
        return {bottomKey(place).getRight() - (width - line) / 2, 0, width, topHeight};
    }

    float perUnit;
    juce::Point<float> corner;
    int keyWidth, height, topHeight, line;
};

} // namespace

TwoRowLayout::TwoRowLayout()
{
    setScale({}, false);
}

bool TwoRowLayout::setScale(RootAndScale wanted, bool only)
{
    if (!notes.empty() && scale == wanted && scaleOnly == only)
        return false;
    scale = wanted;
    scaleOnly = only;
    notes.clear();
    for (int value = Pitch::lowest; value <= Pitch::highest; ++value)
        if (!only || scale.contains(Pitch(value)))
            notes.emplace_back(value);

    perOctave = wideKeyOf(Pitch(Pitch::lowest + semitonesPerOctave));
    // The first narrow key starts at E or the next scale note. It sits over the lead-in key.
    rowOffset = 1 + wideKeyOf(Pitch(Pitch::lowest + semitonesToNextRow - 1));
    return true;
}

int TwoRowLayout::wideKeyOf(Pitch pitch) const
{
    const auto next = std::lower_bound(notes.begin(), notes.end(), pitch);
    return std::min(static_cast<int>(next - notes.begin()), keyCount() - 1);
}

Pitch TwoRowLayout::pitchOfWideKey(int index) const
{
    return notes[static_cast<std::size_t>(index)];
}

std::optional<Pitch> TwoRowLayout::noteAt(KeyRow row, int offset, Pitch start) const
{
    const int index = wideKeyOf(start) + offset + (row == KeyRow::top ? rowOffset : 0);
    if (index < 0 || index >= keyCount())
        return std::nullopt;
    return pitchOfWideKey(index);
}

Pitch TwoRowLayout::nearestStart(int pitch) const
{
    const int semitones = std::clamp(pitch, Pitch::lowest, lastStart.value()) - Pitch::lowest;
    const int octave = (semitones + semitonesPerOctave / 2) / semitonesPerOctave;
    return Pitch(Pitch::lowest + octave * semitonesPerOctave);
}

int TwoRowLayout::firstOffset(Pitch start) const
{
    return start.value() == Pitch::lowest && perOctave < semitonesPerOctave ? 0 : -1;
}

KeySpan TwoRowLayout::span(Pitch start, int count) const
{
    const int first = wideKeyOf(start) + firstOffset(start);
    return {pitchOfWideKey(std::max(0, first)), pitchOfWideKey(std::min(first + count - 1, keyCount() - 1))};
}

KeySpan TwoRowLayout::keysInView(Pitch start) const
{
    return span(start, bottomKeys() - 1 + rowOffset);
}

KeySpan TwoRowLayout::wideKeysInView(Pitch start) const
{
    return span(start, bottomKeys());
}

std::optional<Key> TwoRowLayout::keyOfMidi(int number, Pitch start)
{
    constexpr int numberOfStart = 48; // A C, as in every octave of MIDI.
    const int octaves = number / semitonesPerOctave - numberOfStart / semitonesPerOctave;
    const Pitch inFirstOctave(Pitch::lowest + number % semitonesPerOctave);
    const int whiteKeys = octaves * piano::whiteKeysPerOctave + piano::whiteKeyOf(inFirstOctave);

    const bool isTop = piano::isBlack(inFirstOctave);
    const auto pitch = Pitch::from(start.value() + whiteKeys + (isTop ? semitonesToNextRow : 0));
    if (!pitch)
        return std::nullopt;
    return Key(*pitch, isTop ? KeyRow::top : KeyRow::bottom);
}

Key TwoRowLayout::keyThatShows(Key held, Pitch start) const
{
    const auto isInView = [&](Key key) {
        const bool top = key.row == KeyRow::top;
        const int place = wideKeyOf(key.pitch) - wideKeyOf(start) - firstOffset(start) - (top ? rowOffset : 0);
        return place >= 0 && place < bottomKeys() - (top ? 1 : 0);
    };
    const Key sameNote(held.pitch, held.row == KeyRow::top ? KeyRow::bottom : KeyRow::top);
    // A key that sounds should be seen, if only in the other row.
    return !isInView(held) && isInView(sameNote) ? sameNote : held;
}

std::optional<Key> TwoRowLayout::keyAt(juce::Point<float> point, Pitch start, juce::Rectangle<float> area) const
{
    if (!area.contains(point))
        return std::nullopt;
    const float width = area.getWidth() / static_cast<float>(bottomKeys());
    const int place = std::min(static_cast<int>((point.x - area.getX()) / width), bottomKeys() - 1);
    for (const int topPlace : {place - 1, place}) {
        if (topPlace < 0 || topPlace >= bottomKeys() - 1)
            continue;
        if (boundsOf(KeyRow::top, topPlace, area, bottomKeys()).contains(point))
            if (const auto pitch = noteAt(KeyRow::top, topPlace + firstOffset(start), start))
                return Key(*pitch, KeyRow::top);
    }
    if (const auto pitch = noteAt(KeyRow::bottom, place + firstOffset(start), start))
        return Key(*pitch);
    return std::nullopt;
}

void TwoRowLayout::paint(juce::Graphics& g, Pitch start, juce::Rectangle<float> area,
                         const std::function<KeyState(Key)>& stateOf) const
{
    for (const KeyRow row : {KeyRow::bottom, KeyRow::top})
        for (int place = 0; place < (row == KeyRow::bottom ? bottomKeys() : bottomKeys() - 1); ++place) {
            const auto pitch = noteAt(row, place + firstOffset(start), start);
            const auto bounds = boundsOf(row, place, area, bottomKeys());
            if (pitch && g.getClipBounds().toFloat().intersects(bounds))
                drawKeyInRow(g, Key(*pitch, row), bounds, scale, stateOf(Key(*pitch, row)));
        }
}

juce::Rectangle<float> TwoRowLayout::overviewIn(juce::Rectangle<float> area, const grid::Pixels& pixels) const
{
    const int smallKeys = keyCount();
    constexpr float roundingError = 0.01f;
    const auto onScreen = area * pixels.perUnit + pixels.origin;
    const float radius = dotDiameter(pixels.perUnit) / 2;
    const float available = onScreen.getWidth() + roundingError;
    int keyWidth = std::max(1, static_cast<int>(std::floor(available / static_cast<float>(smallKeys))));
    float left = 0;
    for (;;) {
        const int line = edgeLineOf(keyWidth);
        const float across = static_cast<float>(keyWidth * smallKeys);
        // The circles on C-0 and C-7 stick out of their keys.
        const float reachLeft = std::max(0.0f, radius - (static_cast<float>(keyWidth) - static_cast<float>(line)) / 2);
        const float reachRight =
            std::max(0.0f, radius - (static_cast<float>(keyWidth) + static_cast<float>(line)) / 2);
        const float firstLeft = std::ceil(onScreen.getX() + reachLeft);
        const float lastLeft = std::floor(onScreen.getRight() - reachRight - across);
        if (keyWidth == 1 || firstLeft <= lastLeft) {
            left = std::clamp(std::round(onScreen.getCentreX() - across / 2), firstLeft,
                              std::max(firstLeft, lastLeft));
            break;
        }
        --keyWidth;
    }
    const float width = static_cast<float>(keyWidth * smallKeys);
    const auto whole = juce::Rectangle<float>::leftTopRightBottom(left, std::round(onScreen.getY()), left + width,
                                                                  std::floor(onScreen.getBottom() + roundingError));
    return (whole - pixels.origin) / pixels.perUnit;
}

void TwoRowLayout::paintOverview(juce::Graphics& g, Pitch start, juce::Rectangle<float> keys,
                                 const grid::Pixels& pixels) const
{
    const int smallKeys = keyCount();
    const SmallKeys small{keys, pixels, smallKeys};
    const juce::Graphics::ScopedSaveState state{g};
    g.addTransform(small.toUnits());
    g.setColour(look::colour::behindKeys);
    g.fillRect(0, 0, small.keyWidth * smallKeys, small.height);

    const KeySpan inView = wideKeysInView(start);
    const auto draw = [&](Key key, juce::Rectangle<int> whole, juce::Rectangle<int> inside, bool isInFrame) {
        const auto colours = coloursOf(key, scale);
        const auto shade = [isInFrame](juce::Colour colour) {
            return isInFrame ? colour : colour.interpolatedWith(look::colour::behindSmallKeys, 0.5f);
        };
        if (colours.hasEdge) {
            g.setColour(shade(look::colour::rowKeyEdge));
            g.fillRect(whole);
        }
        g.setColour(shade(colours.fill));
        g.fillRect(inside);
    };
    const juce::Rectangle<int> row{0, 0, small.keyWidth * smallKeys, small.height};
    const int frameFirst = wideKeyOf(inView.lowest);
    const int frameLast = wideKeyOf(inView.highest) + 1;
    const auto frame = row.withX(frameFirst * small.keyWidth).withWidth((frameLast - frameFirst) * small.keyWidth);
    for (int place = 0; place < smallKeys; ++place) {
        const Pitch pitch = pitchOfWideKey(place);
        const auto key = small.bottomKey(place);
        const bool isInFrame = pitch >= inView.lowest && pitch <= inView.highest;
        auto whole = key.expanded(small.line, 0).getIntersection(row);
        if (isInFrame)
            whole = whole.getIntersection(frame);
        draw(pitch, whole, key, isInFrame);
    }
    for (int place = 0; place < smallKeys - rowOffset; ++place) {
        const Pitch below = pitchOfWideKey(place);
        const auto key = small.topKey(place);
        draw(Key(pitchOfWideKey(place + rowOffset), KeyRow::top), key,
             key.reduced(small.line, 0).withTrimmedBottom(small.line),
             below >= inView.lowest && below < inView.highest);
    }
}

void TwoRowLayout::paintOverFrame(juce::Graphics& g, juce::Rectangle<float> keys, const grid::Pixels& pixels) const
{
    const int smallKeys = keyCount();
    const SmallKeys small{keys, pixels, smallKeys};
    const juce::Graphics::ScopedSaveState state{g};
    g.addTransform(small.toUnits());
    // In a small window, they need this many pixels to look round and to have an edge.
    const float edge = std::max(1.0f, 0.75f * small.perUnit);
    const float size = dotDiameter(small.perUnit);
    const auto middleOfRest =
        (static_cast<float>(small.topHeight + small.height) - look::size::focusRing * small.perUnit) / 2;
    for (int place = 0; place < smallKeys; ++place) {
        if (!piano::isC(pitchOfWideKey(place)))
            continue;
        drawCircleOfC(g, small.bottomKey(place).toFloat().getCentre().withY(middleOfRest), size, edge);
        if (place >= rowOffset) {
            const auto top = small.topKey(place - rowOffset).toFloat();
            drawCircleOfC(g, {top.getCentreX(), top.getBottom() - static_cast<float>(small.line) - size / 2}, size,
                          edge);
        }
    }
}

} // namespace iconsequence
