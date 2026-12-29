#pragma once

#include "synth/mix/EqDesign.h"
#include "synth/mix/SmoothGain.h"

#include <array>
#include <cstddef>
#include <memory>

namespace iconsequence {

/// The Shimmer of a reverb: takes a part of the sound that goes round out of it, and gives it back an octave higher.
///
/// On each side, two readers go through the last sound at double speed. When one gets to the newest sample it jumps
/// back, and meanwhile the other one is heard. Their fades add up to 1, and one reads the even samples and the other
/// one the odd ones. So each sample comes out as often as it went in, whatever the sound is, and nothing gets louder.
/// What goes in and what comes back is a turn between the two, which adds no energy either.
class OctaveUp {
public:
    /// Allocates the memory.
    explicit OctaveUp(double sampleRate);

    /// Of the energy that goes round, about an eighth of `share` rises in each round. It is from 0 to 1.
    void follow(HeardValue share, int frames);
    /// What has risen gets 60 dB quieter in this time, and twice as fast at `highCut`, as all else does.
    void ringFor(double framesOfLength, double highCut, bool slides, int frames);
    void arrive();

    /// While it is off, it does not have to be asked, and holds nothing.
    bool isOff() const { return sine.isStill() && sine.now() == 0; }
    /// How long it holds a sound, in frames.
    int reach() const { return isOff() ? 0 : sides.back().frames; }

    /// What goes round next, from what comes back now. The even ones are heard on the left, the odd ones on the right.
    void addTo(std::array<float, 16>& next, const std::array<float, 16>& now);
    void forget();

private:
    /// Takes away what would come back as a wrong tone, because twice its frequency is too high for the sample rate.
    struct LowPass {
        std::array<float, 2> first{};
        std::array<float, 2> second{};
        float next(float sound, const std::array<EqCoefficients, 2>& both);
    };
    struct Side {
        int frames = 0; ///< The way of each reader. It is twice an odd number.
        int step = 0;   ///< Of the first reader on its way. The other one is half a way before or behind it.
        double turnSine = 0;
        double turnCosine = 1;
        double fadeSine = 0;
        double fadeCosine = 1;
        LowPass lowPass;
        float dampened = 0;
    };
    float read(Side& side, const float* line) const;

    double sampleRate;
    std::size_t length; ///< Of the memory of each side. A power of two.
    std::unique_ptr<float[]> samples;
    std::array<Side, 2> sides;
    std::array<EqCoefficients, 2> filters;
    std::size_t newest = 0; ///< Where the next sample goes.
    std::size_t kept = 0;   ///< What is further back does not count any more.
    SmoothGain sine;  ///< Of the angle of the turn.
    SmoothGain fresh; ///< The share of each new sample in `dampened`, and of the one before.
    SmoothGain held;
};

} // namespace iconsequence
