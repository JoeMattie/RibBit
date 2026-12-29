#pragma once

#include "core/model/Racks.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// What comes out of an EQ, a filter or a pumper that is on screen: all its tracks together, each by its amount. It is
/// for a picture, so the sound thread writes on without a look at who reads. A reader that is very late gets a mix of
/// old and new sound. While nobody watches, all this costs the sound thread one look at one number for each place in a
/// block.
class WatchedSound {
public:
    /// The most that copyNewest() can give. The memory holds more, so that nothing is written over while it is copied.
    static constexpr std::size_t mostFrames = 16384;

    WatchedSound();

    /// From now on, the one in this place, or none. They count as in SquashOfPlaces. Screen's thread.
    void watch(std::optional<int> place);
    /// The one that is watched. Screen's thread.
    std::optional<int> place() const;

    /// Counts everything that ever came. It stands still while no track goes through. Any thread.
    std::uint64_t framesHeard() const { return written.load(std::memory_order_acquire); }

    /// Replaces what is in `out`, with the newest sound at its end. Where there was none since watch(), it is silent.
    /// Screen's thread.
    void copyNewest(StereoBlock out) const;

    /// Sound thread, like add().
    bool isWatched(std::size_t place) const
    {
        return watchedPlace.load(std::memory_order_relaxed) == static_cast<int>(place);
    }
    void add(std::span<const float> left, std::span<const float> right);

private:
    static constexpr std::size_t framesKept = 2 * mostFrames;
    static constexpr int none = -1;

    std::vector<std::atomic<float>> samples; ///< Left and right in turn.
    std::atomic<std::uint64_t> written{0};   ///< In frames.
    std::atomic<int> watchedPlace{none};
    std::uint64_t watchedSince = 0; ///< Screen's thread only.
};

/// Where the sound of one of these goes in this block. A large view and a pedal can show the same one. Sound thread.
class SoundToScreen {
public:
    SoundToScreen() = default; ///< To nobody.
    SoundToScreen(WatchedSound* one, WatchedSound* other = nullptr) : watchers{one, other} {}

    bool isWatched() const { return watchers != Watchers{}; }
    void add(std::span<const float> left, std::span<const float> right) const;

private:
    using Watchers = std::array<WatchedSound*, 2>; ///< Null for one that shows something else.
    Watchers watchers{};
};

/// Every picture of what comes out of the EQs, filters and pumpers of one song.
class WatchedSounds {
public:
    WatchedSound inLargeView;

    /// For the small screen of a pedal. Only one rack is on the shelf, so the same places of all racks share one.
    /// `number` counts from 0 in the rack. Screen's thread.
    WatchedSound& onPedal(int number) { return onPedals[static_cast<std::size_t>(number)]; }

    /// Nothing here is watched any more. The other song goes on with the same places. Screen's thread.
    void handOverTo(WatchedSounds& other);

    /// `place` counts as in SquashOfPlaces. Sound thread.
    SoundToScreen watchersOf(std::size_t place);

private:
    std::array<WatchedSound, effectPlaceCount> onPedals; ///< No rack has more places.
};

} // namespace iconsequence
