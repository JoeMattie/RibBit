#include "PianoLayout.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace piano {

namespace {

constexpr std::array whiteKeyOfSemitone{0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
constexpr std::array semitoneOfWhiteKey{0, 2, 4, 5, 7, 9, 11};
constexpr std::array semitoneNames{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

constexpr float blackKeyWidth = 0.6f; // Of a white key.
constexpr float blackKeyHeight = 0.6f;

int semitoneOf(Pitch pitch)
{
    return (pitch.value() - Pitch::lowest) % semitonesPerOctave;
}

int octaveOf(Pitch pitch)
{
    return (pitch.value() - Pitch::lowest) / semitonesPerOctave;
}

} // namespace

bool isBlack(Pitch pitch)
{
    const int semitone = semitoneOf(pitch);
    return semitoneOfWhiteKey[static_cast<std::size_t>(whiteKeyOfSemitone[static_cast<std::size_t>(semitone)])] !=
           semitone;
}

bool isC(Pitch pitch)
{
    return semitoneOf(pitch) == 0;
}

int whiteKeyOf(Pitch pitch)
{
    return octaveOf(pitch) * whiteKeysPerOctave + whiteKeyOfSemitone[static_cast<std::size_t>(semitoneOf(pitch))];
}

Pitch pitchOfWhiteKey(int whiteKey)
{
    const int octave = whiteKey / whiteKeysPerOctave;
    const auto keyInOctave = static_cast<std::size_t>(whiteKey % whiteKeysPerOctave);
    return Pitch(Pitch::lowest + octave * semitonesPerOctave + semitoneOfWhiteKey[keyInOctave]);
}

juce::String nameOf(Pitch pitch)
{
    return noteNameOf(pitch) + (isBlack(pitch) ? "" : "-") + juce::String(octaveOf(pitch));
}

juce::String noteNameOf(Pitch pitch)
{
    return semitoneNames[static_cast<std::size_t>(semitoneOf(pitch))];
}

juce::Rectangle<float> keyBounds(Pitch pitch, int firstWhiteKey, int whiteKeysInArea, juce::Rectangle<float> area)
{
    const float width = area.getWidth() / static_cast<float>(whiteKeysInArea);
    const float left = area.getX() + static_cast<float>(whiteKeyOf(pitch) - firstWhiteKey) * width;
    if (!isBlack(pitch))
        return {left, area.getY(), width, area.getHeight()};
    const float blackWidth = width * blackKeyWidth;
    return {left + width - blackWidth / 2, area.getY(), blackWidth, area.getHeight() * blackKeyHeight};
}

std::optional<Pitch> keyAt(juce::Point<float> point, int firstWhiteKey, int whiteKeysInArea,
                           juce::Rectangle<float> area)
{
    if (!area.contains(point))
        return std::nullopt;
    const float width = area.getWidth() / static_cast<float>(whiteKeysInArea);
    const int whiteKey = firstWhiteKey + static_cast<int>((point.x - area.getX()) / width);
    const Pitch white = pitchOfWhiteKey(juce::jlimit(0, whiteKeyCount - 1, whiteKey));
    for (const int neighbour : {white.value() - 1, white.value() + 1})
        if (const auto black = Pitch::from(neighbour); black && isBlack(*black))
            if (keyBounds(*black, firstWhiteKey, whiteKeysInArea, area).contains(point))
                return black;
    return white;
}

} // namespace piano

namespace {

constexpr int whiteKeysShown = 14;
constexpr int keyNameHeight = 22;

void drawPianoKey(juce::Graphics& g, Pitch pitch, juce::Rectangle<float> whole, const KeyState& state)
{
    const bool black = piano::isBlack(pitch);
    // Keys hang from the top edge, so only their lower corners look round.
    auto key = whole.reduced(1.0f, 0).withTop(-look::size::corner);
    if (state.isDown)
        key.removeFromBottom(3.0f);
    const auto held = black ? look::colour::heldDarkKey : look::colour::active;
    const auto textOnHeld = black ? look::colour::textOnHeldDarkKey : look::colour::textOnActive;
    g.setColour(state.isDown ? held : (black ? look::colour::blackKey : look::colour::whiteKey));
    g.fillRoundedRectangle(key, look::size::corner);
    if (black) {
        g.setColour(look::colour::outline);
        g.drawRoundedRectangle(key, look::size::corner, look::size::outline);
    }

    const auto names = whole.withTop(whole.getBottom() - keyNameHeight);
    g.setColour(state.isDown ? textOnHeld : look::colour::textOnWhiteKey);
    g.setFont(look::font::heading());
    if (piano::isC(pitch) || (state.isDown && !black))
        g.drawText(piano::nameOf(pitch), names, juce::Justification::centredTop, false);

    if (state.letter.isNotEmpty()) {
        const auto atRest = black ? look::colour::textOnBlackKey : look::colour::textOnWhiteKey;
        g.setColour(state.isDown ? textOnHeld : atRest);
        g.setFont(look::font::label());
        drawComputerKey(g, state.letter, black ? names : names.translated(0, -names.getHeight()));
    }
}

} // namespace

Pitch PianoLayout::nearestStart(int pitch) const
{
    constexpr int last = piano::whiteKeyCount - whiteKeysShown;
    return piano::pitchOfWhiteKey(std::min(piano::whiteKeyOf(Pitch::clamped(pitch)), last));
}

KeySpan PianoLayout::keysInView(Pitch start) const
{
    return {start, piano::pitchOfWhiteKey(piano::whiteKeyOf(start) + whiteKeysShown - 1)};
}

std::optional<Key> PianoLayout::keyAt(juce::Point<float> point, Pitch start, juce::Rectangle<float> area) const
{
    return piano::keyAt(point, piano::whiteKeyOf(start), whiteKeysShown, area);
}

void PianoLayout::paint(juce::Graphics& g, Pitch start, juce::Rectangle<float> area,
                        const std::function<KeyState(Key)>& stateOf) const
{
    for (const bool blackKeys : {false, true})
        for (int value = Pitch::lowest; value <= Pitch::highest; ++value) {
            const Pitch pitch(value);
            if (piano::isBlack(pitch) != blackKeys)
                continue;
            const auto key = piano::keyBounds(pitch, piano::whiteKeyOf(start), whiteKeysShown, area);
            if (g.getClipBounds().toFloat().intersects(key))
                drawPianoKey(g, pitch, key, stateOf(pitch));
        }
}

void PianoLayout::paintOverview(juce::Graphics& g, Pitch start, juce::Rectangle<float> keys, const grid::Pixels&) const
{
    g.setColour(look::colour::behindSmallKeys);
    g.fillRect(keys);
    const KeySpan inView = keysInView(start);
    for (const bool blackKeys : {false, true})
        for (int value = Pitch::lowest; value <= Pitch::highest; ++value) {
            const Pitch pitch(value);
            if (piano::isBlack(pitch) != blackKeys)
                continue;
            const auto key = piano::keyBounds(pitch, 0, piano::whiteKeyCount, keys);
            const bool isInFrame = pitch >= inView.lowest && pitch <= inView.highest;
            const auto whiteColour = isInFrame ? look::colour::whiteKey : look::colour::outline;
            g.setColour(blackKeys ? look::colour::blackKey : whiteColour);
            g.fillRect(blackKeys ? key : key.reduced(0.5f, 0));
        }
}

} // namespace iconsequence
