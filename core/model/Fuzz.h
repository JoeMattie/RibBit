#pragma once

#include "core/support/Bounded.h"

namespace iconsequence {

/// In percent.
using FuzzDrive = Bounded<struct FuzzDriveTag, 0, 100>;
using FuzzAmount = Bounded<struct FuzzAmountTag, 0, 100>;
using FuzzTone = Bounded<struct FuzzToneTag, 0, 100>;

/// In halves of a decibel.
using FuzzVolume = Bounded<struct FuzzVolumeTag, -24, 24>;

/// Cuts whole tracks off hard, so that they buzz. TubeDrive is the warm one. Each track goes through by itself.
struct Fuzz {
    FuzzDrive drive{70};  ///< At 0, a sound stays as good as it was.
    FuzzAmount fuzz{30};  ///< From tight to torn.
    FuzzTone tone{60};    ///< How much of the buzz comes through.
    FuzzVolume volume{0}; ///< At 0, a sound stays about as loud as it was, whatever the others say.
    bool isOn = true;

    friend bool operator==(const Fuzz&, const Fuzz&) = default;
};

} // namespace iconsequence
