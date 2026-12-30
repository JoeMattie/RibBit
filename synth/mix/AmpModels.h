#pragma once

#include "core/model/Amp.h"
#include "synth/mix/Loudspeaker.h"

#include <array>

namespace iconsequence {

/// The numbers that make one amplifier out of the parts of Amps. All places are in hertz, and the way of Gain goes from
/// 0 to 1.
struct AmpDesign {
    /// Less of what lies below goes into the first tube, or low notes would flap.
    double thinnedBelow;
    float thinning;

    double firstRoundedAbove; ///< The steepest highs of what goes into the first tube.
    float leastGain;          ///< Of the first tube, with Gain at 0.
    float gainRange;          ///< So many times that with Gain at 100.
    /// The bias of the first tube grows with its gain, or a loud sound would clip on both sides alike. With more of it,
    /// a quiet sound would no longer get out of the cold part of the tube, and all Gain would make it quieter.
    float leastBias;
    float coldness; ///< As a share of the level that counts as 0 dB.

    double coupledAbove;
    double secondRoundedAbove;
    float secondGain;
    float secondMore; ///< Added over the way of Gain.
    float secondBias;

    double bassBelow;
    double midAbove;
    double midBelow;
    double trebleAbove;
    /// How hard each of the three pulls the point where they meet.
    float bassPull;
    float midPull;
    float treblePull;
    float thirdGain;
    float thirdMore; ///< Added over the way of Gain.

    /// How far Gain at 100 evens out loud and quiet notes, before the first tube. At 1, all loud ones are alike. At 0,
    /// it leaves them as they are.
    float evening;

    Loudspeaker::Design speaker;

    /// What makeupFor() says at each tenth of the way of Gain. This is the middle of what our own sounds need with the
    /// other sliders at 50% and the fader of their track at 60%.
    std::array<float, 11> makeup;
};

const AmpDesign& designOf(Amp::Model model);

/// How many decibels louder or quieter the amp has to be with this Gain, so that a sound stays as loud as it was.
float makeupFor(Amp::Model model, float gain);

} // namespace iconsequence
