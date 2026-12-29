#pragma once

#include "synth/mix/HalfBand.h"

#include <cstddef>
#include <span>

namespace iconsequence {

/// Divides the sound of a few lanes into the bass below a frequency and the rest above it, with 24 dB per octave for
/// both (a Linkwitz-Riley split of the 4th order).
///
/// Together, the two are as loud as before at every frequency. Only their phase turns on the way up: by half a round at
/// the frequency of the split, and by a whole one far above it. So whatever goes past an effect that works on one of
/// the two has to go through the split as well, or the turned sound and the other one would take each other away. Safe
/// on the sound thread.
class BassSplit {
public:
    /// The numbers for one frequency. They can move with each sample.
    struct Point {
        /// `octaves` count from 1 Hz.
        static Point at(float octaves, double sampleRate);

        float open;
        float opened;
        float openedTwice;
    };

    struct Parts {
        Lanes both;
        Lanes bass;
    };

    /// All four are as long as each other: one entry for each frame. `shares` say how much of the split is heard. A
    /// lane without any leaves nothing behind.
    void letThrough(std::span<const Lanes> sounds, std::span<const Lanes> shares, std::span<const Point> points,
        std::span<Parts> parts);

    /// What it still holds is this much quieter from now on.
    void turnDown(std::size_t lane, float gain);

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    /// What the two halves of a filter remember of the sound so far.
    struct Filter {
        Lanes band{};
        Lanes low{};

        Filter next(const Lanes& samples, const Point& point);
        float held(std::size_t lane) const;
        void forgetUnless(bool goesOn, std::size_t lane);
    };

    Filter first;
    Filter second;
};

} // namespace iconsequence
