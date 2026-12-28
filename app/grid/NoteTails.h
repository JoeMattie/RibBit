#pragma once

#include "GridLayout.h"
#include "RaisedKey.h"
#include "core/model/Column.h"
#include "core/model/Song.h"
#include "synth/voices/Tails.h"

#include <array>
#include <memory>
#include <vector>

namespace iconsequence::grid {

// How opaque a tail is at the full loudness of its note. Everything softer follows in a straight line, down to nothing
// for silence.
inline constexpr float tailStrength = 1.0f;

// The tail of a note, with what gives it its colour.
struct NoteTail {
    Pitch pitch;
    InstrumentNumber instrument;
    Tail tail;

    friend bool operator==(const NoteTail&, const NoteTail&) = default;
};

// For each track, those of its notes from left to right.
using NoteTails = std::array<std::vector<NoteTail>, trackCount>;

// The tails of the notes on screen. They follow from the notes, the sounds, the tempo and the shuffle, and are never
// saved.
class TailsOnScreen {
public:
    // Works them out only when the notes or the song have changed. The pointer stays the same as long as the tails do.
    std::shared_ptr<const NoteTails> of(const SlotGrid&, std::shared_ptr<const Song>);

    int timesWorkedOut() const { return times; } // So that a test notices when this happens more often than needed.

private:
    std::shared_ptr<const Song> song;
    std::vector<InstrumentSound> sounds;
    SlotGrid slots;
    std::shared_ptr<const NoteTails> tails;
    int times = 0;
};

// From under the key of the note to where the tail ends. Empty when it does not come out on the other side.
juce::Rectangle<float> tailBounds(const GridLayout&, int track, const Tail&);

// The fill of its note.
juce::Colour colourOf(const NoteTail&, const look::InstrumentColours&);

// All tails of a track. Draw the notes and stops after them.
void drawTails(juce::Graphics&, const GridLayout&, int track, const std::vector<NoteTail>&,
               const look::InstrumentColours&, const Pixels&);

} // namespace iconsequence::grid
