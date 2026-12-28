#pragma once

namespace iconsequence {

/// What a track is multiplied by with its fader at 100%. Eight square waves at full velocity, with the faders where they
/// start, then just fit below full scale.
inline constexpr float headroom = 0.3125f;

/// What 0 dB means wherever a person sees or sets a loudness in the Mixer, such as the threshold of a compressor.
inline constexpr float fullLevel = headroom;

} // namespace iconsequence
