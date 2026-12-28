#pragma once

#include "core/support/Bounded.h"

namespace iconsequence {

/// In percent.
using TubeDriveAmount = Bounded<struct TubeDriveAmountTag, 0, 100>;
using TubeDriveTone = Bounded<struct TubeDriveToneTag, 0, 100>;

/// In halves of a decibel.
using TubeDriveVolume = Bounded<struct TubeDriveVolumeTag, -24, 24>;

/// The first version of a song that can have one, and a note that changes one.
inline constexpr int tubeDriveVersion = 21;

/// Makes whole tracks warm or dirty, like a tube amplifier that is turned up too far. Each track goes through by
/// itself.
struct TubeDrive {
    TubeDriveAmount drive{40}; ///< At 0, a sound stays as good as it was.
    TubeDriveTone tone{50};    ///< How bright the dirt is.
    /// At 0, Drive changes the loudness of most sounds by 3 dB at most. A loud bass or lead can lose up to 6 dB. A
    /// hi-hat, or a track with its fader near the bottom, can lose up to 10 dB.
    TubeDriveVolume volume{0};
    bool isOn = true;

    friend bool operator==(const TubeDrive&, const TubeDrive&) = default;
};

} // namespace iconsequence
