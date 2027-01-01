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

constexpr int keyNameHeight = 22;

void drawPianoKey(juce::Graphics& g, Pitch pitch, bool black, bool root, juce::Rectangle<float> whole,
                  const KeyState& state)
{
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
    if (root || (state.isDown && !black))
        g.drawText(piano::nameOf(pitch), names, juce::Justification::centredTop, false);

    if (state.letter.isNotEmpty()) {
        const auto atRest = black ? look::colour::textOnBlackKey : look::colour::textOnWhiteKey;
        g.setColour(state.isDown ? textOnHeld : atRest);
        g.setFont(look::font::label());
        drawComputerKey(g, state.letter, black ? names : names.translated(0, -names.getHeight()));
    }
}

} // namespace

PianoLayout::PianoLayout()
{
    setScale({});
}

bool PianoLayout::setScale(RootAndScale wanted)
{
    if (wanted.scale == Scale::off)
        wanted = {};
    if (!white.empty() && scale == wanted)
        return false;
    scale = wanted;
    white.clear();
    for (int value = Pitch::lowest; value <= Pitch::highest; ++value)
        if (scale.contains(Pitch(value)))
            white.emplace_back(value);
    shown = 2 * wideKeyOf(Pitch(white.front().value() + semitonesPerOctave));
    return true;
}

int PianoLayout::wideKeyOf(Pitch pitch) const
{
    const auto next = std::upper_bound(white.begin(), white.end(), pitch);
    return std::max(0, static_cast<int>(next - white.begin()) - 1);
}

Pitch PianoLayout::nearestStart(int pitch) const
{
    return pitchOfWideKey(std::min(wideKeyOf(Pitch::clamped(pitch)), count() - shown));
}

KeySpan PianoLayout::keysInView(Pitch start) const
{
    const int end = wideKeyOf(start) + shown;
    if (scale == RootAndScale{})
        return {start, pitchOfWideKey(end - 1)};
    const int high = end == count() ? Pitch::highest : pitchOfWideKey(end).value() - 1;
    return {start == white.front() ? Pitch(Pitch::lowest) : start, Pitch(high)};
}

template <typename Visit>
void PianoLayout::visitKeys(int first, int number, juce::Rectangle<float> area, Visit visit) const
{
    const float width = area.getWidth() / static_cast<float>(number);
    const auto left = [&](int index) { return area.getX() + static_cast<float>(index - first) * width; };
    const int end = first + number;
    for (int i = first; i < end; ++i)
        visit(pitchOfWideKey(i), false, juce::Rectangle<float>{left(i), area.getY(), width, area.getHeight()});

    // At the ends of the instrument there may be black keys beyond the first or last white key.
    const bool standard = scale == RootAndScale{};
    for (int i = first; i <= end; ++i) {
        if (i == first && first != 0 && !standard)
            continue;
        const int low = i == 0 ? Pitch::lowest : pitchOfWideKey(i - 1).value() + 1;
        const int high = i == count() ? Pitch::highest + 1 : pitchOfWideKey(i).value();
        const int gap = high - low;
        if (gap == 0)
            continue;
        const bool edge = !standard && (i == first || i == end);
        const float fraction = gap == 1 ? piano::blackKeyWidth : 0.9f;
        const float group = width * (edge ? 0.5f : fraction);
        const float step = group / static_cast<float>(gap);
        const float inset = i == first ? 0.0f : group;
        // Match the rounding in piano::keyBounds at the edges of standard black keys.
        const float boundary = standard ? left(i - 1) + width : left(i);
        const float x = boundary - (edge ? inset : group / 2);
        for (int value = low; value < high; ++value)
            visit(Pitch(value), true, juce::Rectangle<float>{x + static_cast<float>(value - low) * step,
                                                            area.getY(), step, area.getHeight() * piano::blackKeyHeight});
    }
}

std::optional<Key> PianoLayout::keyAt(juce::Point<float> point, Pitch start, juce::Rectangle<float> area) const
{
    if (!area.contains(point))
        return std::nullopt;
    std::optional<Key> hit;
    visitKeys(wideKeyOf(start), shown, area, [&](Pitch pitch, bool, juce::Rectangle<float> bounds) {
        if (bounds.contains(point))
            hit = pitch;
    });
    return hit;
}

void PianoLayout::paint(juce::Graphics& g, Pitch start, juce::Rectangle<float> area,
                        const std::function<KeyState(Key)>& stateOf) const
{
    visitKeys(wideKeyOf(start), shown, area, [&](Pitch pitch, bool black, juce::Rectangle<float> bounds) {
        if (g.getClipBounds().toFloat().intersects(bounds))
            drawPianoKey(g, pitch, black, scale.isRoot(pitch), bounds, stateOf(pitch));
    });
}

void PianoLayout::paintOverview(juce::Graphics& g, Pitch start, juce::Rectangle<float> keys, const grid::Pixels&) const
{
    g.setColour(look::colour::behindSmallKeys);
    g.fillRect(keys);
    const KeySpan inView = keysInView(start);
    visitKeys(0, count(), keys, [&](Pitch pitch, bool black, juce::Rectangle<float> bounds) {
        const bool isInFrame = pitch >= inView.lowest && pitch <= inView.highest;
        const auto whiteColour = isInFrame ? look::colour::whiteKey : look::colour::outline;
        g.setColour(black ? look::colour::blackKey : whiteColour);
        g.fillRect(black ? bounds : bounds.reduced(0.5f, 0));
    });
}

} // namespace iconsequence
