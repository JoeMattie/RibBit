#pragma once

#include "synth/engine/LiveEngine.h"

#include <array>

namespace iconsequence {

/// One press of a piano key, a slot or a step button, from when it goes down until it is let go.
enum class Press : int { none };

/// Knows which press sounds on each track, so that each press ends only its own notes.
///
/// A track plays one note at a time. A new press takes its track over, and when the earlier press lets go,
/// the newer note sounds on.
class HeldNotes final : private juce::Timer {
public:
    explicit HeldNotes(LiveEngine&);

    /// A number that no other press has. It sounds nothing yet.
    Press newPress();
    /// Sounds a note until letGo(). One press can sound on several tracks.
    void sound(Press, int track, const Note&);
    /// Sounds the note in a slot for a beat. It takes the track over from the press that held it.
    void soundForABeat(PatternId, SlotPosition);
    /// Does nothing for a press that is over, or whose tracks were all taken over.
    void letGo(Press);

private:
    struct Track {
        Press owner = Press::none;
        bool owesKeyUp = false; // The engine had no room for it.
    };

    Track& at(int track) { return tracks.at(static_cast<std::size_t>(track)); }
    void sendKeyUp(int track);
    void timerCallback() override;

    LiveEngine& engine;
    std::array<Track, trackCount> tracks;
    int pressCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeldNotes)
};

} // namespace iconsequence
