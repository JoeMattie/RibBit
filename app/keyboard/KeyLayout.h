#pragma once

#include "core/model/Values.h"

namespace iconsequence {

inline constexpr int semitonesPerOctave = 12;

/// A piano has all its keys in the bottom row: the black ones lie in front, but no note is there twice.
enum class KeyRow { bottom, top };

/// Two rows can each have a key for the same note, so the note alone does not say which key is meant.
struct Key {
    Key(Pitch pitchOfKey, KeyRow rowOfKey = KeyRow::bottom) : pitch(pitchOfKey), row(rowOfKey) {}

    Pitch pitch;
    KeyRow row;

    friend bool operator==(const Key&, const Key&) = default;
};

/// What a key shows besides its name.
struct KeyState {
    bool isDown = false;
    juce::String letter; ///< The key of the computer that plays it. Empty for none.
};

struct KeySpan {
    Pitch lowest;
    Pitch highest;
};

/// Where the keys lie and what they look like. Everything else about playing them is the same for every layout.
///
/// A view shows about two octaves. It is named by the note that it starts at.
class KeyLayout {
public:
    virtual ~KeyLayout() = default;

    /// The note nearest to this pitch that a view can start at. The pitch may lie outside the range.
    virtual Pitch nearestStart(int pitch) const = 0;

    /// The lowest and the highest note that can be played in a view.
    virtual KeySpan keysInView(Pitch start) const = 0;

    /// The key at a point of the area. Empty where there is none.
    virtual std::optional<Key> keyAt(juce::Point<float>, Pitch start, juce::Rectangle<float> area) const = 0;

    virtual void paint(juce::Graphics&, Pitch start, juce::Rectangle<float> area,
                       const std::function<KeyState(Key)>& stateOf) const = 0;
};

} // namespace iconsequence
