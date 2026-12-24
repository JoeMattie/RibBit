// STUB: volume is a plain multiplication that jumps when a fader moves, and nothing guards against
// overload except a fixed amount of headroom.

#include "synth/mix/Mixer.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr float headroom = 0.25f;

float gainOf(Volume volume)
{
    return headroom * static_cast<float>(volume.value()) / static_cast<float>(Volume::highest);
}

} // namespace

Levels Mixer::mix(const std::array<TrackSettings, trackCount>& settings, const TrackBlocks& tracks, StereoBlock out)
{
    out.clear();
    Levels levels;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const float gain = gainOf(settings[track].volume);
        for (int frame = 0; frame < out.frames(); ++frame) {
            const float left = gain * tracks[track].left[frame];
            const float right = gain * tracks[track].right[frame];
            out.left[frame] += left;
            out.right[frame] += right;
            levels.tracks[track] = std::max({levels.tracks[track], std::abs(left), std::abs(right)});
        }
    }
    for (int frame = 0; frame < out.frames(); ++frame) {
        levels.left = std::max(levels.left, std::abs(out.left[frame]));
        levels.right = std::max(levels.right, std::abs(out.right[frame]));
    }
    return levels;
}

} // namespace iconsequence
