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
class HeldNotes final : private juce::Timer {
public:
    explicit HeldNotes(LiveEngine&);

    /// A number that no other press has. It sounds nothing yet.
    Press newPress();
    /// Whether a note sounds here until somebody lets go of it. One that ends by itself does not count.
    bool isHeld(int track) const;
    /// Sounds a note until letGo(), or for this long at most, and without its glide. One press can sound on
    /// several tracks.
    void sound(Press, int track, const Note&, std::optional<std::chrono::milliseconds> atMost = std::nullopt);
    /// Does nothing on tracks that a newer press has taken over, and where the note has ended by itself.
    void letGo(Press);
    /// Ends every note that sounds from a press, whoever began it.
    void letGoOfAll();
    /// How many commands letGo() sends for this press.
    int commandsToLetGo(Press) const;

private:
    struct Track {
        Press owner = Press::none;
        std::optional<LiveEngine::Clock::time_point> endsAt; // Unless it is let go before.
        bool owesKeyUp = false;                              // The engine had no room for it.
    };

    const Track& at(int track) const { return tracks.at(static_cast<std::size_t>(track)); }
    Track& at(int track) { return tracks.at(static_cast<std::size_t>(track)); }
    void sendKeyUp(int track);
    void timerCallback() override;

    LiveEngine& engine;
    std::array<Track, trackCount> tracks;
    int pressCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeldNotes)
};

} // namespace iconsequence
