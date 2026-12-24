#pragma once

#include "synth/engine/LiveEngine.h"

#include <array>
#include <chrono>
#include <optional>

namespace iconsequence {

/// One press of a piano key, a slot or a step button, from when it goes down until it is let go.
enum class Press : int { none };

/// Knows which press sounds on each track, so that each press ends only its own notes.
///
/// A track plays one note at a time. A new press takes its track over, and when the earlier press lets go,
/// the newer note sounds on.
///
/// `when` is the moment of the touch itself, which live recording needs.
class HeldNotes final : private juce::Timer {
public:
    using Moment = LiveEngine::Clock::time_point;

    explicit HeldNotes(LiveEngine&);

    /// A number that no other press has. It sounds nothing yet.
    Press newPress();
    /// Sounds a note until letGo(). One press can sound on several tracks.
    void sound(Press, int track, const Note&, Moment when = LiveEngine::Clock::now());
    /// The same, but for this long at most.
    void soundFor(std::chrono::milliseconds, Press, int track, const Note&);
    /// Does nothing on tracks that a newer press has taken over, and where the note has ended by itself.
    void letGo(Press, Moment when = LiveEngine::Clock::now());

private:
    struct Track {
        Press owner = Press::none;
        std::optional<Moment> endsAt;    // Unless it is let go before.
        std::optional<Moment> owedKeyUp; // The engine had no room for it.
    };

    Track& at(int track) { return tracks.at(static_cast<std::size_t>(track)); }
    void sendKeyUp(int track, Moment when);
    void timerCallback() override;

    LiveEngine& engine;
    std::array<Track, trackCount> tracks;
    int pressCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeldNotes)
};

} // namespace iconsequence
