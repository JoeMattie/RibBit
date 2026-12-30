#pragma once

#include "synth/mix/Duck.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/mix/TapeWobble.h"

#include <memory>
#include <span>

namespace iconsequence {

/// The echoes of one side. With Ping-pong, what it repeats comes from the other side.
class EchoLine {
public:
    /// Allocates the memory for the longest time between two echoes.
    explicit EchoLine(double sampleRate);

    struct Settings {
        int frames; ///< From a sound to its echo.
        /// What is left of an echo in the next one. Below 1, or the echoes would never end.
        HeardValue repeats;
        /// The share of the way to each new sample. A smaller one lets fewer high tones through.
        HeardValue brightness;
        HeardValue volume;
    };
    /// Counts for what comes next, and moves there without a click.
    void follow(const Settings& settings);
    /// Ends these moves. Only where nobody can hear it.
    void arrive();

    /// `gains` is what is heard of each frame. It can be empty, and then all of it is.
    void addTo(std::span<float> out, std::span<const float> in, std::span<const float> gains = {});

    // The same in pieces, for each frame first echo() and then take().
    /// The echo that is due now, before Volume. A tape that wobbles adds `later` frames to its time.
    float echo(float later = 0);
    /// `before` is the echo that the next one is made from. `wear` is as in roundedByTape().
    void take(float sound, float before, float wear = 0);
    /// What is heard of that echo. Only after take().
    float nextVolume() { return volume.next(); }

    /// Forgets everything that would still come.
    void clear();

    /// Whether nothing would come any more without a new sound, also not after a gap.
    bool isSilent() const { return framesKept == 0; }

private:
    float soundBefore(int frames) const;
    float soundBetween(int frames, float later) const;
    bool staysSilent(float sound) const; ///< When nothing sounds and this comes in.
    void forgetSound();

    int longest; ///< Time between two echoes.
    int mostLater;
    int length;
    int fadeFrames;
    std::unique_ptr<float[]> line; ///< Used in a circle.
    int writeAt = 0;
    int framesKept = 0;  ///< What is further back in the line does not count any more.
    int quietFrames = 0; ///< Since the last sample that can be heard.

    // Another time fades in over the one before. One that comes meanwhile waits for the end of that.
    int wantedTime = 1;
    int time = 1;
    int timeBefore = 1;
    int fadeLeft = 0;
    int reach = 1; ///< Of the last echo(): how far back it looked at most.

    SmoothGain repeats;
    SmoothGain volume;
    SmoothGain brightness;
    float dampened = 0;
};

/// The sound of a Delay. Safe on the sound thread, apart from the constructor.
class DelayEffect {
public:
    explicit DelayEffect(double sampleRateToUse);

    /// Counts for what comes next. `stepFrames` is the length of a step now, with half speed, also while the song is
    /// stopped.
    void follow(const HeardDelay& delay, double stepFrames);

    /// Adds the echoes, and not the sound itself. `played` is for Duck::next(), and only matters with needsPlayed().
    void addTo(StereoBlock out, StereoBlock in, std::span<const float> played = {});

    /// Whether Duck listens. It does so also while nothing goes in and nothing sounds.
    bool needsPlayed() const { return !duck.isOff(); }

    /// The share of the echoes that Duck takes away now, from 0 to 1.
    float heldBack() const { return duck.heldBack(); }

    /// Is like a new one.
    void clear();
    bool isSilent() const { return left.isSilent() && right.isSilent(); }
    /// Whether the next sound would come out as from a new one.
    bool isAtRest() const { return isSilent() && duck.isAtRest(); }

private:
    bool areApart() const { return crossing.isStill() && crossing.now() == 0; }
    void arriveWhereSilent();
    void addPart(StereoBlock out, StereoBlock in, std::span<const float> gains);
    void addTogether(StereoBlock out, StereoBlock in, std::span<const float> gains);

    double sampleRate;
    int fadeFrames;
    int wearFrames;
    EchoLine left;
    EchoLine right;
    SmoothGain crossing; ///< How much of each echo goes over to the other side. All of it with Ping-pong.
    SmoothGain wear;     ///< Of the tape.
    TapeWobble wobble;   ///< Of both sides, because they are on one tape.
    Duck duck;
};

} // namespace iconsequence
