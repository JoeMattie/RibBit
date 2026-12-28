#pragma once

#include "../look/Palette.h"

#include "core/model/Song.h"
#include "synth/instruments/ControlTable.h"

namespace iconsequence::patterns {

// What decides how long the notes of a song ring, apart from the notes themselves.
struct SongSounds {
    SongSounds() = default;
    explicit SongSounds(const Song&);

    Tempo tempo{120};
    Shuffle shuffle{0};
    std::vector<InstrumentSound> instruments;
};

// Whether every note rings as long with one as with the other. They can differ in all else.
bool ringAlike(const SongSounds&, const SongSounds&);

// Where a pattern has colour: that of the fill of its notes in the grid. A note has it in its own slot, and in those
// after it for as long as Tail::fills() says that it still rings there. A stop has none.
using ColouredPattern = std::array<std::array<std::optional<juce::Colour>, stepCount>, tracksInPattern>;
ColouredPattern colouredPattern(const Pattern&, const SongSounds&, const look::Palette&);

// How many of its 128 slots have colour.
int filledSlots(const ColouredPattern&);

// From this many on, a chip has the full colours of its notes.
inline constexpr int slotsForFullColour = 26;

// How much of these colours a chip has away from its notes, from 0.2 for one filled slot to 1. The rest is dark.
float brightnessWith(int filled);

// How many points a gradient has: 132 x 66, 24 x 12 or 12 x 6. The fewer, the faster, so a small chip needs only few.
enum class Fineness { full, small, tiny };

// The pattern as a small picture, with the space between its notes blended: dark with few notes, and brighter the more
// slots are filled. None for a pattern without a note. The usual kind of image is only for the message thread.
juce::Image gradientOf(const ColouredPattern&, const juce::ImageType& = juce::NativeImageType{},
                       Fineness = Fineness::full);

// The gradient over a whole chip, whatever its size.
juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip);

} // namespace iconsequence::patterns
