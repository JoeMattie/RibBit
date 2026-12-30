#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/LufsMeter.h"
#include "synth/mix/PeaksBetween.h"
#include "synth/mix/RecentPeak.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/mix/WatchedPlaces.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace iconsequence {

/// The sound of a Maximizer. It turns the sound up by Loudness, and looks a little ahead, so that it can turn it down
/// smoothly before a peak gets above Ceiling. Then it holds the sound there for 20 ms before it lets go, or it would
/// follow each swing of a bass and make it rough. That is enough for a bass of 25 Hz.
///
/// Peaks between two samples count too. No sample is ever above Ceiling, and a peak between two is so by hardly 0.2 dB,
/// or by up to 0.6 dB in a noise of very high tones.
///
/// All sound comes out delayFrames() late, also what goes past it. Where Loudness is 0 dB and no peak gets above
/// Ceiling, it gives back the exact samples. Safe on the sound thread, apart from the constructor.
class MaximizerEffect {
public:
    /// 3 ms in whole samples. At a very low rate it is longer, because the peaks between samples need so many.
    static int delayFrames(double sampleRate);

    explicit MaximizerEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click, and is there at once while nothing sounds in it.
    /// While it is off, the sound goes past it, and it takes on its settings all the same. So once it is switched on,
    /// it is as if it had never been off. On the way to On or Off, the sound can get above Ceiling.
    void follow(const HeardMaximizer& maximizer);

    /// Changes the sound where it is. `shown` is for the screen, and gets how much is held back. Loudness does not
    /// count there. `lufs` gets the 3-second short-term K-weighted loudness in LUFS (or lufsSilent below -70 LUFS).
    void letThrough(StereoBlock sound, Squash* shown = nullptr, float* lufs = nullptr);

    /// Latest 3-second short-term K-weighted loudness in LUFS, or lufsSilent when below -70 LUFS.
    float shortTermLufs() const noexcept { return lufsMeter.lufs(); }

    /// Forgets how much it holds back, and has its settings at once, as a new one does. Only while it is silent, or it
    /// would click.
    void startAfresh();

    /// Forgets all sound too, and sound goes past it until the next follow().
    void clear();

    /// All that waits here is this much quieter from now on, and Ceiling as much lower, for what comes will be quieter
    /// too.
    void turnDown(float gain);

    /// Whether nothing would come any more without a new sound. True as soon as the last sample is out, so that an
    /// export does not get longer.
    bool isSilent() const { return silentFrames == waiting.size(); }
    /// The same, and it has forgotten that sound, holds nothing back any more, and its LUFS meter has drained.
    /// isSilent() stays free of the LUFS meter, so exports do not get a 3-second tail.
    bool isAtRest() const
    {
        return isSilent() && peak.isNothing() && sum == 0 && lufsMeter.isSilent() && compareMix.isStill();
    }

private:
    /// The part of the sound that is held back. These are whole numbers, so that adding them up for hours loses
    /// nothing.
    using Share = std::int64_t;
    static constexpr Share all = Share{1} << 30;

    struct Waiting {
        float left = 0;
        float right = 0;
        float loudness = 1; ///< The two that counted when it came. No longer in decibels.
        float ceiling = 1;
    };

    void set(const HeardMaximizer& wanted);
    void moveInside(float target);
    void moveCompare(float target);
    void turnDownSound(float gain);
    void letThroughAtOnce(StereoBlock sound, Squash* shown, float* lufs);
    void holdBack(float level);
    double gain() const;
    double targetMatchGain() const noexcept;

    double sampleRate;
    int moveFrames;
    HeardMaximizer settings = asHeard(Maximizer{});
    SmoothGain inside; ///< 0 when the sound goes past it, and 1 when all of it goes through.
    SmoothGain compareMix; ///< 0 for normal limiting, 1 for loudness-matched dry input.
    SmoothGain loudness;
    SmoothGain ceiling;
    double releaseRest = 0; ///< The share of the way that is left after one frame.
    double powerAlpha = 0;
    double matchAlpha = 0;
    double dryPower = 0;
    double wetPower = 0;
    double matchGain = 1;
    ShortTermLufs lufsMeter;

    PeaksBetween betweenLeft;
    PeaksBetween betweenRight;
    std::vector<Waiting> waiting; ///< Used in a circle, as `recent` is.
    std::size_t oldestWaiting = 0;
    std::size_t silentFrames; ///< Since the last sample that was not 0, up to all that wait.

    RecentPeak peak;    ///< Against Ceiling, which is 1.
    float measured = 0; ///< The peak that `needed` belongs to.
    Share needed = 0;   ///< At least this much has to be held back.
    Share held = 0;     ///< It rises at once, and falls with Release.
    std::vector<Share> recent;
    std::size_t oldestRecent = 0;
    Share sum = 0; ///< Of `recent`. The sound gets their average.
};

} // namespace iconsequence
