#pragma once

#include "synth/engine/LiveEngine.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace iconsequence {

/// One press of a piano key, a slot or a step button, from when it goes down until it is let go.
enum class Press : int { none };

/// Knows which press sounds on each track, so that each press ends only its own notes.
///
/// Each layer of a track plays one note at a time. A press with another pitch takes the place over from all its
/// owners, and when one of several owners of the same pitch goes, the note sounds on until the last one has left.
class HeldNotes final : private juce::Timer {
public:
    explicit HeldNotes(LiveEngine&);

    /// A number that no other press has. It sounds nothing yet.
    Press newPress();
    /// Whether a note sounds here, on either layer, until somebody lets go of it. One that ends by itself does
    /// not count.
    bool isHeld(int track) const;
    /// Sounds a note until letGo(), or for this long at most, and without its glide. One press can sound on
    /// several tracks. With `joins`, a place that already sounds this pitch gains this press as another owner;
    /// otherwise the press takes the place over from all its owners. A sound that ends by itself leaves a held key
    /// of its pitch in its place, unless `replacesHeldKey` says that it sounds for its beat as a copy or a step.
    void sound(Press, int track, const Note&, Layer, std::optional<std::chrono::milliseconds> atMost = std::nullopt,
               bool joins = false, bool replacesHeldKey = false);
    /// Sounds keys that belong together as one note, until the last of them is let go. `note` is what sounds: with the
    /// pitch of the key that began it, and with the chord. When these keys or others of the same chord sound there
    /// already, the note goes on and only its chord changes, unless it `startsAgain`. See record() about the visit.
    void soundTogether(const std::vector<Press>& keys, int track, const Note&, bool startsAgain,
                       std::optional<std::uint32_t> visit = std::nullopt);
    /// Sounds a key of live recording, which takes the place over from all its owners. See LiveEngine::keyDown() about
    /// the visit.
    void record(Press, int track, const Note&, std::optional<std::uint32_t> visit);
    /// Does nothing where a newer press has taken over, and where the note has ended by itself. A recorded key can go
    /// on until a visit begins.
    void letGo(Press, std::optional<std::uint32_t> visit = std::nullopt);
    /// Ends every note that sounds from a press, whoever began it.
    void letGoOfAll();
    /// Call it together with LiveEngine::changeSongs(), after letGoOfAll(). What the engine had no room for still goes
    /// to the song in which the note sounds.
    void changeSongs() { std::swap(places, placesInBackground); }
    /// How many commands letGo() sends for this press.
    int commandsToLetGo(Press) const;
    /// For tests: whether any place still has an owner.
    bool hasOwners() const;

private:
    struct Place {
        std::vector<Press> owners;
        Pitch pitch = Pitch(Pitch::lowest);
        std::optional<LiveEngine::Clock::time_point> endsAt; // Unless it is let go before.
        bool owesKeyUp = false;                              // The engine had no room for it.
    };

    static constexpr int placeCount = 2 * trackCount; // The main layer of each track, then the preview layer of each.

    const Place& at(int place) const { return places.at(static_cast<std::size_t>(place)); }
    Place& at(int place) { return places.at(static_cast<std::size_t>(place)); }
    void sendKeyUp(int place, std::optional<std::uint32_t> visit = std::nullopt);
    void timerCallback() override;

    LiveEngine& engine;
    std::array<Place, placeCount> places;
    std::array<Place, placeCount> placesInBackground; // Nobody holds any of them. They can only owe a key-up.
    int pressCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeldNotes)
};

} // namespace iconsequence
