#pragma once

#include "synth/mix/HalfBand.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace iconsequence {

/// Knows which lanes rest. A lane rests when nothing has gone into it for so long that nobody could hear anything of it
/// any more. At its next sound it starts anew, as if nothing had ever gone through it.
class LaneRests {
public:
    /// Works out what goes into each lane, up to the next frame in which one starts anew, and says how many frames
    /// these are. `startAnew` gets each lane that begins or ends its rest at the first of them. Nothing goes in where
    /// `shares` is 0, and a lane counts as quiet for long enough there. `tails` optionally carries the energy of each
    /// lane's output and feedback state; a lane only rests once that has fallen below `tailLevel` for
    /// `framesOfTailRest` frames too.
    template <typename StartAnew>
    std::size_t listen(std::span<const Lanes> sounds, std::span<const Lanes> shares, std::span<Lanes> heard,
        int framesOfRest, StartAnew startAnew, std::span<const Lanes> tails = {}, int framesOfTailRest = 0)
    {
        for (std::size_t frame = 0; frame < sounds.size(); ++frame) {
            const Counts before = quietFrames;
            const Counts beforeTail = tailQuietFrames;
            const Lanes sound = sounds[frame];
            const Lanes share = shares[frame];
            const Lanes tail = tails.empty() ? Lanes{} : tails[frame];
            Counts now;
            Counts nowTail;
            Lanes in;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                // A broken sample, also one that is not a number, would stay in the filters for good.
                const float fine = std::abs(sound[lane]) < loudestSound ? sound[lane] : 0.0f;
                in[lane] = share[lane] != 0 ? fine : 0.0f;
                const std::int32_t waited = std::min(before[lane] + 1, longEnough);
                const std::int32_t quiet = share[lane] != 0 ? waited : std::max(waited, framesOfRest);
                now[lane] = in[lane] != 0 ? 0 : quiet;
                const std::int32_t tailWaited = std::min(beforeTail[lane] + 1, longEnough);
                const bool tailLoud = !tails.empty() && std::abs(tail[lane]) > tailLevel;
                nowTail[lane]
                    = share[lane] == 0 ? longEnough : (tailLoud ? 0 : std::max(tailWaited, framesOfTailRest));
            }
            bool changes = false;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const bool wasRested = before[lane] >= framesOfRest && beforeTail[lane] >= framesOfTailRest;
                const bool isRested = now[lane] >= framesOfRest && nowTail[lane] >= framesOfTailRest;
                changes = changes || wasRested != isRested;
            }
            if (changes) {
                if (frame > 0)
                    return frame;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    const bool wasRested = before[lane] >= framesOfRest && beforeTail[lane] >= framesOfTailRest;
                    const bool isRested = now[lane] >= framesOfRest && nowTail[lane] >= framesOfTailRest;
                    if (wasRested != isRested)
                        startAnew(lane);
                }
            }
            quietFrames = now;
            tailQuietFrames = nowTail;
            heard[frame] = in;
        }
        return sounds.size();
    }

    /// 0 for a lane that rests, and 1 for the others.
    Lanes awake(int framesOfRest, int framesOfTailRest = 0) const
    {
        Lanes result;
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            result[lane]
                = quietFrames[lane] < framesOfRest || tailQuietFrames[lane] < framesOfTailRest ? 1.0f : 0.0f;
        return result;
    }

    bool isAllAtRest(int framesOfRest, int framesOfTailRest = 0) const
    {
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            if (quietFrames[lane] < framesOfRest || tailQuietFrames[lane] < framesOfTailRest)
                return false;
        return true;
    }

private:
    /// No sound gets there, also not through several compressors with all their Gain.
    static constexpr float loudestSound = 1e12f;
    /// Below this an output and feedback tail is too quiet to hear.
    static constexpr float tailLevel = 1e-4f;

    using Counts = std::array<std::int32_t, laneCount>;
    static constexpr std::int32_t longEnough = INT32_MAX / 2;
    static constexpr Counts allQuiet()
    {
        Counts all{};
        all.fill(longEnough);
        return all;
    }

    Counts quietFrames = allQuiet();    ///< Since the last sound of each lane.
    Counts tailQuietFrames = allQuiet(); ///< Since the last loud output or feedback of each lane.
};

} // namespace iconsequence
