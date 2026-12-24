#pragma once

#include "core/model/Values.h"

/// Where the keys lie. White keys count from 0, which is C-0, to 49, which is C-7.
namespace iconsequence::piano {

inline constexpr int whiteKeyCount = 50;
inline constexpr int whiteKeysPerOctave = 7;
inline constexpr int whiteKeysShown = 14;
inline constexpr int lastFirstKey = whiteKeyCount - whiteKeysShown;

bool isBlack(Pitch);

/// The white key itself, or the one to the left of a black key.
int whiteKeyOf(Pitch);
Pitch pitchOfWhiteKey(int whiteKey);

/// Such as C-2 or F#3.
juce::String nameOf(Pitch);

/// The place of a key when `firstWhiteKey` is at the left edge of the area. May lie outside it.
juce::Rectangle<float> keyBounds(Pitch, int firstWhiteKey, int whiteKeysInArea, juce::Rectangle<float> area);

/// The key at a point, black keys first. Empty outside the area.
std::optional<Pitch> keyAt(juce::Point<float>, int firstWhiteKey, int whiteKeysInArea, juce::Rectangle<float> area);

} // namespace iconsequence::piano
