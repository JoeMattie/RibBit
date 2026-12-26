#pragma once

#include "KeyLayout.h"
#include "RootAndScale.h"

#include <utility>

namespace iconsequence {

/// Two rows with a key for every semitone in each, so that a chord has the same shape wherever it is played.
///
/// The bottom row has wide keys. On the line between two of them lies a narrow key of the top row, 5 semitones above
/// the one to its left, like the next string of a guitar. A view starts at a C and also shows the key before it, so
/// that the top key on the left edge of the C is there as a whole.
///
/// The notes of a scale are light keys and all others dark ones. That changes nothing about what they play.
class TwoRowLayout final : public KeyLayout {
public:
    /// Returns whether it is another one. The components that paint the keys have to repaint them then.
    bool setScale(RootAndScale wanted) { return std::exchange(scale, wanted) != wanted; }

    Pitch nearestStart(int pitch) const override;
    KeySpan keysInView(Pitch start) const override;
    std::optional<Key> keyAt(juce::Point<float>, Pitch start, juce::Rectangle<float> area) const override;
    void paint(juce::Graphics&, Pitch start, juce::Rectangle<float> area,
               const std::function<KeyState(Key)>& stateOf) const override;

    int wideKeyOf(Pitch pitch) const override { return pitch.value() - Pitch::lowest; }
    Pitch pitchOfWideKey(int wideKey) const override { return Pitch(Pitch::lowest + wideKey); }
    KeySpan wideKeysInView(Pitch start) const override;
    juce::Rectangle<float> overviewIn(juce::Rectangle<float> area, const grid::Pixels&) const override;
    void paintOverview(juce::Graphics&, Pitch start, juce::Rectangle<float> keys, const grid::Pixels&) const override;
    void paintOverFrame(juce::Graphics&, juce::Rectangle<float> keys, const grid::Pixels&) const override;

private:
    RootAndScale scale;
};

} // namespace iconsequence
