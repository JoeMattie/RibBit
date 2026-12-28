#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/Choices.h"
#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Random.h"
#include "synth/voices/tests/Measure.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence::measure {

/// Every setting, in the order of the Control list. Choices are counted from 0.
class Values {
public:
    /// The defaults.
    Values();

    double& operator[](Control control) { return values[static_cast<std::size_t>(control)]; }
    double operator[](Control control) const { return values[static_cast<std::size_t>(control)]; }

    /// In the form of a song.
    Settings settings() const;

private:
    std::array<double, controlCount> values{};
};

/// Works out one note sample by sample, straight from the design in docs/spec/synth-proposal.md. It is
/// slow and knows no ticks, so whatever the real voice does on another sample, or in another way, shows.
///
/// It has no limit of voices. So in a run, each pitch must be over before the fourth one after it.
class Reference {
public:
    struct Sample {
        double left = 0;
        double right = 0;
    };

    Reference(const Values& settings, const Note& note, std::uint64_t seed, double rate = sampleRate);

    void set(const Values& settings);
    void glideTo(const Note& note);
    void release();

    Sample next(double framesPerStep);

private:
    /// The rules for a pitch that crosses the top frequency.
    struct Oscillator {
        double cycles = 0;
        double pitch = 0;
        double loudness = 0;
        double tune = 0;
        double arpeggio = 0;
        bool isAway = false;
        bool isPlaying = false;
    };

    Sample nextOfPitch(double framesPerStep);
    void takeSettings();
    bool takesTurns() const;
    void beginNextPitch();
    double shareIn(double ms) const;
    double wantedTune() const; ///< Tune and Fine together, in semitones.
    void moveStraight(double& value, double target, double ms) const;
    void moveControls();
    void moveLfo(double framesPerStep);
    double shape(double cycle, double middle) const;
    void moveWave();
    void moveWidth();
    void moveOscillator(Oscillator& oscillator, double pitch, double arpeggio, double highest, bool comesIn);
    double nextTone();
    std::vector<double> arpeggioPitches() const; ///< In semitones from the note, without those that are off.
    double pitchesPerStep() const; ///< 0 for "All at once".
    bool isAllAtOnce(const std::vector<double>& pitches) const;
    std::size_t wavesWanted(const std::vector<double>& pitches) const;
    static double playOscillator(const Oscillator& oscillator, const WaveSource& source, double loops);
    double playWave(const Oscillator& oscillator) const;
    double nextWaves(double typed, const std::vector<double>& pitches, double moved);
    double nextNoise(const Wave& source);
    double filtered(double in);
    double nextLevel();
    void letGoWhenTimeIsOver(double framesPerStep);

    double rate;
    double framesPerMs;
    Note note; ///< The last one.
    std::uint64_t firstSeed;
    Values newest; ///< What the next pitch of a run begins with.
    Values wanted; ///< What this one follows.
    Values played; ///< With the smooth controls on their way.

    double hertzFrom;
    double hertzTo;
    double velocityFrom;
    double velocityTo;
    double slid = 1;

    double swept = 0;
    RandomStream lfoNoise;
    double lfoCycles = 0;
    double lfoForPitch = 0;
    double lfoForOthers = 0;
    std::array<double, static_cast<std::size_t>(LfoTarget::count)> amounts{};

    int wave;
    double waveShare = 1;
    bool waveComesIn = false;
    double width; ///< In percent. The one that the wave plays, and the one that fades out under it.
    double widthBefore;
    double nextWidth;
    double shareOfWidthBefore = 0;
    int subOctave;
    double subShare = 1;
    bool subComesIn = false;
    std::span<const int> chord;
    std::optional<ArpPitches> ownPitches; ///< Of an arp note.
    std::vector<double> slideFrom;
    double arpeggiated = 0; ///< In pitches.
    std::uint64_t turn = 0;
    bool isLetGo = false; ///< The whole note, and not only this pitch.
    bool stays = false;   ///< Where it is, because its turn is over.
    std::vector<Reference> ringing; ///< The pitches before this one.
    std::array<Oscillator, ArpPitches::count> oscillators{};
    double countForLoudness = 1;
    Oscillator sub;
    Oscillator typedNote;
    RandomStream noise;
    std::uint64_t samples = 0;

    std::array<double, 3> typeShares{};
    double first = 0;
    double second = 0;

    double heldFrames = 0;
    double heldSteps = 0;
    bool isReleased = false;
    double rise = 0;
    double fall = 1;
    double fade = 1;
};

} // namespace iconsequence::measure
