#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// One cycle of a wave that a person has drawn.
///
/// The points stand at equal distances, the first at the start of the cycle and the last at its end, with straight
/// lines between them. When the last one is at another height than the first, the wave jumps there, as a saw does.
struct DrawnWave {
    static constexpr int longestName = 40; ///< In characters. See characterCount().
    static constexpr std::size_t fewestPoints = 2;
    static constexpr std::size_t mostPoints = 1'024;
    static constexpr int highest = 10'000; ///< The lowest is as far below 0.

    std::string name;
    std::vector<std::int16_t> points;

    friend bool operator==(const DrawnWave&, const DrawnWave&) = default;
};

/// The setting that holds the drawn wave of an oscillator. It plays when the setting "waveform" is "drawn", and stays
/// when a person chooses another wave.
inline constexpr std::string_view drawnWaveSetting = "drawn_wave";
inline constexpr std::string_view drawnWaveform = "drawn";

} // namespace iconsequence
