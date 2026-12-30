#pragma once

#include "core/model/Values.h"
#include "core/support/Bounded.h"

#include <optional>

namespace iconsequence {

/// In percent.
using TubeDriveAmount = Bounded<struct TubeDriveAmountTag, 0, 100>;
using TubeDriveTone = Bounded<struct TubeDriveToneTag, 0, 100>;

/// In hertz.
using TubeDriveBass = Bounded<struct TubeDriveBassTag, 60, 500>;

/// In halves of a decibel.
using TubeDriveVolume = Bounded<struct TubeDriveVolumeTag, -24, 48>;

/// Makes whole tracks warm or dirty, like a tube amplifier that is turned up too far. Each track goes through by
/// itself.
struct TubeDrive {
    enum class Mode { tube, tape, transistor };
    static constexpr int modeCount = 3;

    TubeDriveAmount drive{40}; ///< At 0, a sound stays as good as it was.
    TubeDriveTone tone{50};    ///< How bright the dirt is.
    /// At 0, Drive changes the loudness of most sounds by 3 dB at most. A loud bass or lead can lose up to 6 dB, and a
    /// quiet lead can gain up to 7 dB. A hi-hat, or a track with its fader near the bottom, can lose up to 10 dB.
    TubeDriveVolume volume{0};
    bool isOn = true;
    EffectMix mix{100};
    std::optional<TubeDriveBass> cleanBass{}; ///< What lies below it goes past clean. Empty when it is off.
    Mode mode = Mode::tube;

    friend bool operator==(const TubeDrive&, const TubeDrive&) = default;
};

} // namespace iconsequence
