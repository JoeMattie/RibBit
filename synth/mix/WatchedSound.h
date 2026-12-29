#pragma once

#include "synth/mix/StereoBlock.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// What comes out of the EQ or the filter that is on screen: all its tracks together, each by its amount. It is for a
/// picture, so the sound thread writes on without a look at who reads. A reader that is very late gets a mix of old and
/// new sound. While none is on screen, all this costs the sound thread one look at one number in each block.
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

} // namespace iconsequence
