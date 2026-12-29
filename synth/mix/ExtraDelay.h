#pragma once

#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"

#include <cstddef>
#include <vector>

namespace iconsequence {

/// Brings a sound so much later that it comes together with another one that is late by itself, as after a Maximizer.
/// Without a time to wait, it gives back the exact samples. Safe on the sound thread, apart from the constructor.
class ExtraDelay {
public:
    /// It never waits for more frames than `longest`.
    ExtraDelay(double sampleRate, int longest);

    /// How long it waits from now on. It gets there without a click, and at once while nothing sounds in it.
    void waitFor(int frames);

    /// Changes the sound where it is.
    void letThrough(StereoBlock sound);

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const { return silentFrames == static_cast<int>(samples.size()); }

private:
    struct Sample {
        float left = 0;
        float right = 0;
    };

    void jumpWhileSilent();
    void take(Sample sample);
    Sample nextOut();
    Sample ago(int frames) const;

    int moveFrames;
    std::vector<Sample> samples; ///< The last ones that came, used in a circle.
    std::size_t newest = 0;
    int silentFrames; ///< Since the last sample that was not 0, as far as `samples` goes back.
    int wanted = 0;
    int leaving = 0; ///< The time that it had before. The same as `coming` when it is not on its way.
    int coming = 0;
    SmoothGain share; ///< Of the sound with the time that is coming.
};

} // namespace iconsequence
