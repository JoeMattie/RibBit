#pragma once

#include "core/model/Values.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In percent.
using FuzzDrive = Bounded<struct FuzzDriveTag, 0, 100>;
using FuzzAmount = Bounded<struct FuzzAmountTag, 0, 100>;
using FuzzTone = Bounded<struct FuzzToneTag, 0, 100>;
using FuzzOctave = Bounded<struct FuzzOctaveTag, 0, 100>;
using FuzzStarve = Bounded<struct FuzzStarveTag, 0, 100>;

/// In halves of a decibel.
using FuzzVolume = Bounded<struct FuzzVolumeTag, -24, 48>;

/// Makes whole tracks thick, and lets each note sing on. TubeDrive is the warm one. Each track goes through by itself.
struct Fuzz {
    FuzzDrive drive{60};  ///< Also how long a note holds. At 0, a sound stays as good as it was.
    FuzzAmount fuzz{0};   ///< From smooth to torn.
    FuzzTone tone{50};    ///< From dark to bright, with quieter mids halfway.
    FuzzVolume volume{0}; ///< At 0, a loud note stays about as loud as it was, whatever the others say.
    bool isOn = true;
    EffectMix mix{100};
    FuzzOctave octave{0}; ///< Blends upper-octave fuzz shimmer into the first stage.
    FuzzStarve starve{0}; ///< Fixed dying-battery bias gap that chokes and sputters decaying notes.

    friend bool operator==(const Fuzz&, const Fuzz&) = default;
};

} // namespace iconsequence
