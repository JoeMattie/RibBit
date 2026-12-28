#pragma once

#include "core/model/Values.h"

namespace iconsequence {

namespace grid {
struct Pixels;
}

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

/// Looks like a key of the computer, so that nobody takes its letter for the name of a note.
inline void drawComputerKey(juce::Graphics& g, const juce::String& letter, juce::Rectangle<float> area)
{
    constexpr float width = 14.0f;
    constexpr float height = 13.0f;
    const auto cap = area.withSizeKeepingCentre(width, height);
    g.drawRoundedRectangle(cap, 3.0f, 1.0f);
    g.drawText(letter, cap, juce::Justification::centred, false);
}

struct KeySpan {
    Pitch lowest;
    Pitch highest;
};

/// Where the keys lie and what they look like. Everything else about playing them is the same for every layout.
///
/// A view shows about two octaves. It is named by the note that it starts at. The overview shows the whole range in
/// small. Its wide keys all have the same width. They count from 0, which is C-0, and the last one is C-7.
class KeyLayout {
public:
    virtual ~KeyLayout() = default;

    /// The note nearest to this pitch that a view can start at. The pitch may lie outside the range.
    virtual Pitch nearestStart(int pitch) const = 0;

    /// The lowest and the highest note that can be played in a view.
    virtual KeySpan keysInView(Pitch start) const = 0;

    /// The key at a point of the area. Empty where there is none.
    virtual std::optional<Key> keyAt(juce::Point<float>, Pitch start, juce::Rectangle<float> area) const = 0;

    /// The key that turns green for a held one. When that one is not in this view, it can be the same note elsewhere.
    virtual Key keyThatShows(Key held, Pitch /*start*/) const { return held; }

    virtual void paint(juce::Graphics&, Pitch start, juce::Rectangle<float> area,
                       const std::function<KeyState(Key)>& stateOf) const = 0;

    /// The wide key of a note, or the one to the left of a narrow key.
    virtual int wideKeyOf(Pitch) const = 0;
    virtual Pitch pitchOfWideKey(int wideKey) const = 0;
    /// The lowest and the highest wide key in a view. The overview has its frame round them.
    virtual KeySpan wideKeysInView(Pitch start) const = 0;

    /// The part of the area that the keys of the overview take.
    virtual juce::Rectangle<float> overviewIn(juce::Rectangle<float> area, const grid::Pixels&) const { return area; }
    /// The keys of the overview. Those outside the view are less bright.
    virtual void paintOverview(juce::Graphics&, Pitch start, juce::Rectangle<float> keys,
                               const grid::Pixels&) const = 0;
    /// What the frame of the overview must not cover.
    virtual void paintOverFrame(juce::Graphics&, juce::Rectangle<float> /*keys*/, const grid::Pixels&) const {}
};

} // namespace iconsequence
