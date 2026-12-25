#pragma once

#include "core/model/Values.h"

namespace iconsequence {

inline constexpr int semitonesPerOctave = 12;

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
/// A view shows about two octaves. It is named by the key that it starts at.
class KeyLayout {
public:
    virtual ~KeyLayout() = default;

    /// The key nearest to this pitch that a view can start at. The pitch may lie outside the range.
    virtual Pitch nearestStart(int pitch) const = 0;

    /// The keys that a view reaches from end to end.
    virtual KeySpan keysInView(Pitch start) const = 0;

    /// The key at a point of the area. Empty where there is none.
    virtual std::optional<Pitch> keyAt(juce::Point<float>, Pitch start, juce::Rectangle<float> area) const = 0;

    virtual void paint(juce::Graphics&, Pitch start, juce::Rectangle<float> area,
                       const std::function<KeyState(Pitch)>& stateOf) const = 0;
};

} // namespace iconsequence
