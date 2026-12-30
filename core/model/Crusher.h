#pragma once

#include "core/model/Values.h"
#include "core/support/Bounded.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace iconsequence {

/// So many samples a Crusher can take in a second. There are about twelve to an octave, and the numbers of old consoles
/// and computers are among them.
inline constexpr std::array crusherHertz{1000, 1100, 1200, 1300, 1400, 1500, 1600, 1700, 1800, 1900, 2000, 2100, 2200,
    2400, 2500, 2700, 2800, 3000, 3200, 3400, 3600, 3800, 4000, 4200, 4500, 4800, 5000, 5300, 5600, 6000, 6400, 6700,
    7100, 7500, 8000, 8500, 9000, 9500, 10000, 10500, 11000, 12000, 13000, 14000, 15000, 16000, 17000, 18000, 19000,
    20000, 21000, 22000, 24000, 25000, 27000, 28000, 30000, 32000, 34000, 36000, 38000, 40000, 42000, 45000, 48000};

/// With 16, a sound keeps all its steps of loudness.
using CrusherBits = Bounded<struct CrusherBitsTag, 1, 16>;

/// In hertz. Between two of crusherHertz, the nearest one counts, so whatever moves it goes through the list.
using CrusherRate = Bounded<struct CrusherRateTag, crusherHertz.front(), crusherHertz.back()>;

inline int nearestCrusherHertz(double hertz)
{
    return *std::ranges::min_element(crusherHertz, {}, [&](int each) { return std::abs(each - hertz); });
}

/// In percent.
using CrusherJitter = Bounded<struct CrusherJitterTag, 0, 100>;
using CrusherTone = Bounded<struct CrusherToneTag, 0, 100>;

/// In hertz.
using CrusherBass = Bounded<struct CrusherBassTag, 60, 500>;

/// In halves of a decibel.
using CrusherVolume = Bounded<struct CrusherVolumeTag, -24, 48>;

/// Makes whole tracks rough and small, like an old game console: fewer steps of loudness, and fewer samples each
/// second. Each track goes through by itself. With Bits and Rate at their highest, a sound stays exactly as it was.
struct Crusher {
    CrusherBits bits{4};
    CrusherRate rate{8000};
    CrusherJitter jitter{0}; ///< Shakes the moments of the samples, so the false tones of Rate turn into a soft noise.
    CrusherTone tone{70};    ///< Takes the sharpest edge off the top. At 100, nothing of it.
    std::optional<CrusherBass> cleanBass{}; ///< What lies below it goes past uncrushed. Empty when it is off.
    CrusherVolume volume{0}; ///< At 0, most sounds stay as loud as they were within 2 dB, whatever Bits says.
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Crusher&, const Crusher&) = default;
};

} // namespace iconsequence
