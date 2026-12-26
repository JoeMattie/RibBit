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
/// Each layer of a track plays one note at a time. A new press takes it over, and when the earlier press lets go,
/// the newer note sounds on.
class HeldNotes final : private juce::Timer {
public:
    explicit HeldNotes(LiveEngine&);

    /// A number that no other press has. It sounds nothing yet.
    Press newPress();
    /// Whether a note sounds here, on either layer, until somebody lets go of it. One that ends by itself does
    /// not count.
    bool isHeld(int track) const;
    /// Sounds a note until letGo(), or for this long at most, and without its glide. One press can sound on
    /// several tracks.
    void sound(Press, int track, const Note&, Layer, std::optional<std::chrono::milliseconds> atMost = std::nullopt);
    /// Does nothing where a newer press has taken over, and where the note has ended by itself.
    void letGo(Press);
    /// Gives the places of one press to another, without ending them, so that the note sounds on without a new start.
    /// Does nothing where another press has taken over, and where the note has ended by itself.
    void handOver(Press from, Press to);
    /// Ends every note that sounds from a press, whoever began it.
    void letGoOfAll();
    /// How many commands letGo() sends for this press.
    int commandsToLetGo(Press) const;

private:
    struct Place {
        Press owner = Press::none;
        std::optional<LiveEngine::Clock::time_point> endsAt; // Unless it is let go before.
        bool owesKeyUp = false;                              // The engine had no room for it.
    };

    static constexpr int placeCount = 2 * trackCount; // The main layer of each track, then the preview layer of each.

    const Place& at(int place) const { return places.at(static_cast<std::size_t>(place)); }
    Place& at(int place) { return places.at(static_cast<std::size_t>(place)); }
    void sendKeyUp(int place);
    void timerCallback() override;

    LiveEngine& engine;
    std::array<Place, placeCount> places;
    int pressCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeldNotes)
};

} // namespace iconsequence
