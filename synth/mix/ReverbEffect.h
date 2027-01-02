#pragma once

#include "synth/mix/Duck.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/OctaveUp.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <cstddef>
#include <memory>
#include <span>

namespace iconsequence {

/// One value for each echo that goes round in a reverb. The even ones are heard on the left, the odd ones on the right.
using Sixteen = std::array<float, 16>;

/// Sixteen gains that move to new values together, as a SmoothGain does.
class SmoothSixteen {
public:
    void follow(const Sixteen& target, bool slides, int frames);
    void arrive();
    const Sixteen& next();

private:
    Sixteen current{};
    Sixteen aim{};
    Sixteen step{};
    int framesLeft = 0;
};

/// Makes the time of four of the sixteen echoes slowly longer and shorter. Without it, single tones in a long reverb
/// would ring on like metal.
class Sway {
public:
    explicit Sway(double sampleRate);

    using Block = std::array<std::array<float, 4>, 32>;
    static constexpr std::array<std::size_t, 4> echoes{3, 4, 10, 13}; ///< Two for each side.
    static int mostFrames(double sampleRate);

    /// Frames to add to the time of each of the four. They are never less than 0.
    void next(Block& more, int frames);
    void restart();
    void arrive() { shareOfWhole.arrive(); }

    /// Stands still, at whole frames. Anything in between takes a little of the high tones away, each time.
    void hold(int fadeFrames);
    void goOn(int fadeFrames);

private:
    double depth;
    double turnSine;
    double turnCosine;
    double sine = 0;
    double cosine = 1;
    bool stands = false;
    SmoothGain shareOfWhole; ///< Of the way to the nearest whole frame.
};

/// Turns pairs of the sixteen echoes into each other and back, by a little and very slowly. A held reverb would repeat
/// the same beat again and again without it. A turn takes no energy away and adds none, so the sound stays as loud and
/// as bright for as long as anybody holds it.
class SlowTurns {
public:
    explicit SlowTurns(double sampleRate);

    void begin() { depth.moveTo(1, fadeFrames); }
    void end() { depth.moveTo(0, fadeFrames); }
    void restart();

    /// Whether all angles are back at 0, so that nothing turns.
    bool isOff() const;
    void turn(Sixteen& sounds);

private:
    /// One angle for half of the pairs. The sine and the cosine move evenly between two moments that are close.
    struct Angle {
        double sway = 0; ///< Where it is in its slow round, in radians.
        double swayPerStretch = 0;
        double radians = 0;
        float sine = 0;
        float cosine = 1;
        float sineStep = 0;
        float cosineStep = 0;
    };
    void setOut();

    int fadeFrames;
    std::array<Angle, 2> angles;
    SmoothGain depth;
    int framesLeft = 0;
};

/// Lines of sound that are read at sixteen places. Place `n` reads line `n % lineCount`.
class ReadLines {
public:
    using Times = std::array<int, 16>; ///< In frames, at least 1.
    using Block = std::array<Sixteen, 32>;

    /// Allocates the memory. No time may be longer than `longestTime`, and `lineCount` is a power of two.
    ReadLines(int lineCount, int longestTime, int fadeFrames);

    /// Reads somewhere else from now on. The new places fade in over the ones before.
    void moveTo(const Times& newTimes) { wanted = newTimes; }
    void arrive();

    /// Goes before each read(). How many frames can be read before the next of them has to be written.
    int prepare();
    void read(Block& heard, int frames, const Sway::Block* sway = nullptr);
    /// The first ones of each frame, one for each line. Goes after read().
    void write(const Block& newest, int frames);

    /// The longest time that is read now.
    int reach() const;
    int framesKept() const { return kept; }
    void forget() { kept = 0; }

private:
    void readAt(const Times& places, Block& heard, int frames, const Sway::Block* sway) const;
    void readMoving(const Times& places, Block& heard, int frames, const Sway::Block& sway) const;
    float sampleBefore(int line, int frame, int time) const;

    int lineCount;
    int length; ///< A power of two.
    int fadeFrames;
    std::unique_ptr<float[]> samples; ///< One line after the other, each used in a circle.
    int writeAt = 0;
    int kept = 0; ///< What is further back in the lines does not count any more.

    // New times that come during a fade wait for the end of it.
    Times wanted{};
    Times times{};
    Times timesBefore{};
    int fadeLeft = 0;
};

/// The sound of a Reverb: sixteen echoes that go round, each into all of them, so that they soon become one sound.
/// Safe on the sound thread, apart from the constructor.
class ReverbEffect {
public:
    explicit ReverbEffect(double sampleRate);

    /// Counts for what comes next. It moves there without a click, or is there at once while nothing sounds.
    /// `stepFrames` is the length of a step now, with half speed, also while the song is stopped.
    void follow(const HeardReverb& reverb, double stepFrames);

    /// Adds the reverb, and not the sound itself. `played` is for Duck::next(), and only matters with needsPlayed().
    /// `loudest` rises to the loudest sample of the reverb, and changes nothing of it.
    void addTo(StereoBlock out, StereoBlock in, std::span<const float> played = {}, float* loudest = nullptr);

    /// Whether Duck listens. It does so also while nothing goes in and nothing sounds.
    bool needsPlayed() const { return !duck.isOff(); }

    /// Is like a new one.
    void clear();

    /// Whether nothing would come any more without a new sound, also not after a gap.
    bool isSilent() const { return rounds.framesKept() == 0; }
    /// Whether the next sound would come out as from a new one.
    bool isAtRest() const { return isSilent() && duck.isAtRest(); }

private:
    /// Takes the low and the high tones away from what comes in on one side.
    struct Cut {
        float low = 0;
        float high = 0;
        float next(float sound, float lowShare, float highShare);
    };

    double gapOf(const HeardReverb& reverb, double stepFrames) const;
    void set(const HeardReverb& reverb, double newGap);
    void hold();
    void letGo();
    void arrive();
    bool isClosed() const { return gate.isStill() && gate.now() == 0; }
    int framesAtOnce();
    void render(StereoBlock out, StereoBlock in, std::span<const float> played, float* loudest);
    void forgetSound();
    void goRound(Sixteen& sounds, const Sixteen& comingIn);

    double sampleRate;
    int fadeFrames;
    int gateFrames;
    HeardReverb settings = asHeard(Reverb{});
    double gap = 0; ///< In seconds.
    bool isHeld = false;
    int blockedFramesLeft = 0; ///< Keep fading in across zero crossings of a sound the gate kept out.

    ReadLines entrance; ///< The left and the right side.
    ReadLines rounds;   ///< One line for each echo that goes round.
    Sway sway;
    SlowTurns turns;
    OctaveUp octave;
    std::array<Cut, 2> cuts;
    Sixteen dampened{};
    int quietFrames = 0;    ///< Since the last sample that can be heard.
    int framesToTheEnd = 1; ///< With so many quiet ones, nothing is left that could be heard.

    SmoothSixteen fresh; ///< The share of each new sample in `dampened`, and of the one before.
    SmoothSixteen held;
    SmoothGain lowShare;
    SmoothGain highShare;
    SmoothGain loudness; ///< Of what comes in, so that a long reverb is as loud as a short one.
    SmoothGain gate;     ///< For what comes in. It is shut while the reverb is held.
    SmoothGain volume;
    Duck duck;
};

/// By how many decibels a tone in this reverb gets quieter in each second. For a picture of it.
double decibelsLostPerSecond(const Reverb& reverb, double hertz, double sampleRate);

} // namespace iconsequence
