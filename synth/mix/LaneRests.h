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
    /// `shares` is 0, and a lane counts as quiet for long enough there.
    template <typename StartAnew>
    std::size_t listen(std::span<const Lanes> sounds, std::span<const Lanes> shares, std::span<Lanes> heard,
        int framesOfRest, StartAnew startAnew)
    {
        for (std::size_t frame = 0; frame < sounds.size(); ++frame) {
            const Counts before = quietFrames;
            const Lanes sound = sounds[frame];
            const Lanes share = shares[frame];
            Counts now;
            Lanes in;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                // A broken sample, also one that is not a number, would stay in the filters for good.
                const float fine = std::abs(sound[lane]) < loudestSound ? sound[lane] : 0.0f;
                in[lane] = share[lane] != 0 ? fine : 0.0f;
                const std::int32_t waited = std::min(before[lane] + 1, longEnough);
                const std::int32_t quiet = share[lane] != 0 ? waited : std::max(waited, framesOfRest);
                now[lane] = in[lane] != 0 ? 0 : quiet;
            }
            bool changes = false;
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                changes = changes || (before[lane] >= framesOfRest) != (now[lane] >= framesOfRest);
            if (changes) {
                if (frame > 0)
                    return frame;
                for (std::size_t lane = 0; lane < laneCount; ++lane)
                    if ((before[lane] >= framesOfRest) != (now[lane] >= framesOfRest))
                        startAnew(lane);
            }
            quietFrames = now;
            heard[frame] = in;
        }
        return sounds.size();
    }

    /// Handles the input of one frame before it goes through the effect. `heard` is what goes in. A lane that was
    /// resting and now gets a sound calls `startAnew` before the sound goes in, and every lane that will be heard in
    /// this frame is 1 in the answer. The matching endFrame() updates the output tail and lets a lane rest.
    template <typename StartAnew>
    Lanes beginFrame(const Lanes& sound, const Lanes& share, Lanes& heard, int framesOfRest, int framesOfTailRest,
        StartAnew startAnew)
    {
        Lanes awake{};
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            const float fine = std::abs(sound[lane]) < loudestSound ? sound[lane] : 0.0f;
            const float in = share[lane] != 0 ? fine : 0.0f;
            heard[lane] = in;
            const bool wasRested = quietFrames[lane] >= framesOfRest && tailQuietFrames[lane] >= framesOfTailRest;
            if (share[lane] == 0) {
                quietFrames[lane] = longEnough;
                tailQuietFrames[lane] = longEnough;
                if (!wasRested)
                    startAnew(lane);
                continue;
            }
            if (in != 0) {
                if (wasRested)
                    startAnew(lane);
                quietFrames[lane] = 0;
                awake[lane] = 1;
            } else {
                quietFrames[lane] = std::min(quietFrames[lane] + 1, longEnough);
                awake[lane] = wasRested ? 0.0f : 1.0f;
            }
        }
        return awake;
    }

    /// Handles the active output tail of one frame after it has gone through the effect, and calls `startAnew` when a
    /// lane has rested. Only the lanes that beginFrame() said are awake count.
    template <typename StartAnew>
    void endFrame(
        const Lanes& awake, const Lanes& tail, int framesOfRest, int framesOfTailRest, StartAnew startAnew)
    {
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            if (awake[lane] == 0)
                continue;
            tailQuietFrames[lane] = std::abs(tail[lane]) > tailLevel
                ? 0
                : std::min(tailQuietFrames[lane] + 1, longEnough);
            if (quietFrames[lane] >= framesOfRest && tailQuietFrames[lane] >= framesOfTailRest)
                startAnew(lane);
        }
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
