#pragma once

#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"

#include <algorithm>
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

    /// The next sound goes on from one that went past this so far. So it does not wait at first, and moves to another
    /// time only when there is enough of it in here. What was here before is forgotten.
    void beginInMidSound();

    /// All that is in here is this much quieter from now on.
    void turnDown(float gain);

    /// Nothing is in here any more, and it waits as long as it has to at once.
    void clear();

    int targetFrames() const { return wanted; }

    /// Whether anything waits in here now, or comes out of it together with sound that does not.
    bool isInUse() const { return std::max(leaving, coming) > 0; }

    /// Whether anything still comes without a new sound.
    bool hasMore() const { return silentFrames < std::max(leaving, coming); }

    /// The same, and it would also be silent after waitFor().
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
    int framesIn; ///< Since beginInMidSound(), as far as `samples` goes back.
    SmoothGain share; ///< Of the sound with the time that is coming.
};

} // namespace iconsequence
