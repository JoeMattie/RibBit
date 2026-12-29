#pragma once

#include "core/model/Racks.h"
#include "synth/mix/HeardEffects.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

/// One round of a pumper for a picture: how loud the sound is that goes into it at each place of the round, and which
/// place the song has got to. The sound thread writes on without a look at who reads.
class WatchedRound {
public:
    static constexpr int pointCount = 48;

    struct Seen {
        /// At each point it is what came last. Only how they compare says something, because the level that counts as
        /// 0 dB is not the same in each rack.
        std::array<float, pointCount> loudness{};
        /// From 0 at the beat to 1, or empty while the song stands still. What came last stays then.
        std::optional<float> share;
        float seconds = 0; ///< How long the round is.
        /// Counts on with each note of the track that the pumper listens to, also when nobody hears that track.
        std::uint32_t hits = 0;

        friend bool operator==(const Seen&, const Seen&) = default;
    };

    /// Any thread.
    Seen look() const;

    // The sound thread alone calls these.
    /// `share` may be of any round.
    void show(double share, double seconds, float loudnessThere);
    void standStill();
    void hit();
    void clear();

private:
    static constexpr float nowhere = -1;

    std::array<std::atomic<float>, pointCount> loudness{};
    std::atomic<float> shareNow{nowhere};
    std::atomic<float> secondsOfRound{0};
    std::atomic<std::uint32_t> hits{0};
    int lastPoint = -1; ///< Empty below 0.
    bool isEmpty = true;
};

/// One for each place, as they count in Racks.h.
class WatchedRounds {
public:
    /// Whether they are on screen from now on. What came last stays, also when the song stands still then. Screen's
    /// thread.
    void watch(bool areOnScreen) { onScreen.store(areOnScreen, std::memory_order_relaxed); }
    /// While they are not, all this costs the sound thread one look at one number in each block. Any thread.
    bool areWatched() const { return onScreen.load(std::memory_order_relaxed); }

    WatchedRound& at(std::size_t place) { return places[place]; }
    const WatchedRound& at(std::size_t place) const { return places[place]; }

    /// Sound thread.
    void clear();

private:
    /// Not inside this object, because an engine should fit on a small stack.
    std::vector<WatchedRound> places = std::vector<WatchedRound>(allEffectPlaceCount);
    std::atomic<bool> onScreen{false};
};

/// Where the effect in this place shows its round. Null for any but a pumper, and while nobody looks. What a pumper
/// has shown there goes with it, so that the next one begins without it. Sound thread.
WatchedRound* roundToShow(WatchedRounds* watched, std::size_t place, const HeardEffect& effect);

} // namespace iconsequence
