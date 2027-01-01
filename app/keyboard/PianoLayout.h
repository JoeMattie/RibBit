#pragma once

#include "KeyLayout.h"
#include "RootAndScale.h"

#include <vector>

namespace iconsequence {

/// Where the keys of a piano lie. White keys count from 0, which is C-0, to 49, which is C-7.
namespace piano {

inline constexpr int whiteKeyCount = 50;
inline constexpr int whiteKeysPerOctave = 7;

bool isBlack(Pitch);
bool isC(Pitch);

/// The white key itself, or the one to the left of a black key.
int whiteKeyOf(Pitch);
Pitch pitchOfWhiteKey(int whiteKey);

/// Such as C-2 or F#3.
juce::String nameOf(Pitch);
/// The same without the octave, such as C or F#.
juce::String noteNameOf(Pitch);

/// The place of a key when `firstWhiteKey` is at the left edge of the area. May lie outside it.
juce::Rectangle<float> keyBounds(Pitch, int firstWhiteKey, int whiteKeysInArea, juce::Rectangle<float> area);

/// The key at a point, black keys first. Empty outside the area.
std::optional<Pitch> keyAt(juce::Point<float>, int firstWhiteKey, int whiteKeysInArea, juce::Rectangle<float> area);

} // namespace piano

/// White keys with black ones in front of them, as on a piano. Shows two octaves.
class PianoLayout final : public KeyLayout {
public:
    PianoLayout();
    bool setScale(RootAndScale);

    Pitch nearestStart(int pitch) const override;
    KeySpan keysInView(Pitch start) const override;
    std::optional<Key> keyAt(juce::Point<float>, Pitch start, juce::Rectangle<float> area) const override;
    void paint(juce::Graphics&, Pitch start, juce::Rectangle<float> area,
               const std::function<KeyState(Key)>& stateOf) const override;

    int wideKeyOf(Pitch pitch) const override;
    Pitch pitchOfWideKey(int wideKey) const override { return white.at(static_cast<std::size_t>(wideKey)); }
    KeySpan wideKeysInView(Pitch start) const override { return keysInView(start); }
    void paintOverview(juce::Graphics&, Pitch start, juce::Rectangle<float> keys, const grid::Pixels&) const override;

private:
    int count() const { return static_cast<int>(white.size()); }
    template <typename Visit>
    void visitKeys(int first, int number, juce::Rectangle<float>, Visit) const;

    RootAndScale scale;
    std::vector<Pitch> white;
    int shown = 0;
};

} // namespace iconsequence
