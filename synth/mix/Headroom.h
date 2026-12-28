#pragma once

namespace iconsequence {

/// How loud one oscillator at full velocity is when its fader is at 100%. Eight square waves at full velocity, with the
/// faders where they start, then just fit below full scale.
inline constexpr float headroom = 0.3125f;

} // namespace iconsequence
