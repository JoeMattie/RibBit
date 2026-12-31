#pragma once

#include "KeyLayout.h"
#include "RootAndScale.h"

#include <vector>

namespace iconsequence {

/// Two octaves in each row, with one extra bottom key before the first octave.
/// Scale only removes the dark keys from each row, keeping the octave repeats aligned.
class TwoRowLayout final : public KeyLayout {
public:
    TwoRowLayout();
    bool setScale(RootAndScale wanted, bool only = false);

    /// Offset zero is the first bottom key of the octave or the top key on its right edge.
    std::optional<Pitch> noteAt(KeyRow, int offset, Pitch start) const;

    Pitch nearestStart(int pitch) const override;
    KeySpan keysInView(Pitch start) const override;
    std::optional<Key> keyAt(juce::Point<float>, Pitch start, juce::Rectangle<float> area) const override;
    Key keyThatShows(Key held, Pitch start) const override;
    void paint(juce::Graphics&, Pitch start, juce::Rectangle<float> area,
               const std::function<KeyState(Key)>& stateOf) const override;

    int wideKeyOf(Pitch) const override;
    Pitch pitchOfWideKey(int) const override;
    KeySpan wideKeysInView(Pitch start) const override;

    /// What a key of a MIDI keyboard plays, by its number. Its white keys play the bottom row, and its black ones the
    /// top row, each the key on the right edge of the one that the white key to its left plays. The C with number 48
    /// plays the C that the view starts at. Empty when it plays nothing.
    static std::optional<Key> keyOfMidi(int number, Pitch start);

    juce::Rectangle<float> overviewIn(juce::Rectangle<float> area, const grid::Pixels&) const override;
    void paintOverview(juce::Graphics&, Pitch start, juce::Rectangle<float> keys, const grid::Pixels&) const override;
    void paintOverFrame(juce::Graphics&, juce::Rectangle<float> keys, const grid::Pixels&) const override;

private:
    int keyCount() const { return static_cast<int>(notes.size()); }
    int bottomKeys() const { return 2 * perOctave + 1; }
    int firstOffset(Pitch start) const;
    KeySpan span(Pitch start, int count) const;

    RootAndScale scale;
    bool scaleOnly = false;
    std::vector<Pitch> notes;
    int perOctave = 0;
    int rowOffset = 0;
};

} // namespace iconsequence
