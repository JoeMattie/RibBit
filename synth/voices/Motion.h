#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/Choices.h"
#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Random.h"
#include "synth/voices/Arpeggio.h"
#include "synth/voices/LastResult.h"
#include "synth/voices/Lfo.h"
#include "synth/voices/MovingPitch.h"
#include "synth/voices/PlayedControls.h"
#include "synth/voices/PlayedNote.h"
#include "synth/voices/Progress.h"
#include "synth/voices/Smooth.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// Everything in a voice that moves slowly: what the notes, the sweep and the LFO do by themselves, and what follows
/// the controls. It is worked out once in a tick.
///
/// A voice keeps a copy from the start of its tick. When something new comes in the middle, the voice goes
/// back to that copy and moves on only as far as has been heard. So every change counts from its own sample.
class Motion {
public:
    /// How many pitches one oscillator of a sound can play at once.
    static constexpr std::size_t mostTogether = std::max(mostChordNotes, Arpeggio::mostPitches);

    struct Gains {
        double left;
        double right;
    };

    void prepare(double newSampleRate);

    void start(const PlayedNote& noteToPlay, const OscillatorSound& sound, RandomStream forLfo);
    void glideTo(const Note& next) { note.glideTo(next); }
    void changeChord(const ArpPitches& chordOfNote) { note.changeChord(chordOfNote); }

    /// Whether this is one pitch of a note whose pitches take turns. It keeps the envelope with which it began, because
    /// another one counts from the next pitch on.
    bool isPitchOfRun() const { return note.arpeggio().takesTurns(); }
    void stayOnPitch() { note.stayOnPitch(); }

    /// The one place where settings and the tempo come in, before a tick is worked out from them. It has to come again
    /// after a glide note, and when one of them has changed.
    void aimAt(const OscillatorSound& sound, double framesPerStep);

    /// Ends the tick where something jumps, turns or ends, so that it does so on its exact sample.
    int framesInNextTick() const;

    void moveOn(int frames);

    const PlayedControls& playedControls() const { return controls; }

    const Wave& wave() const { return *waveChoice.now(); }

    /// What the oscillators of the chord or the arpeggio play now, and what fades out under it when Width has changed.
    const WaveSource& source() const { return sources.now(); }
    const WaveSource& sourceBefore() const { return sources.before(); }
    double shareOfSourceBefore() const { return sources.shareOfBefore(); }

    /// Every pitch that sounds together with others has one. There can be more or fewer of them in the next tick.
    std::span<const MovingPitch> oscillators() const { return std::span(pitches).first(oscillatorCount); }
    /// Where in its wave an oscillator starts. They are apart, so that they make no loud peak.
    double startCycle(std::size_t oscillator) const;
    const MovingPitch& subOscillator() const { return subPitch; }
    double loopsOfSub() const { return subLoops; }
    double notePitch() const { return typedPitch.pitch(); }

    double waveGain() const { return gainOfWave; }
    double subGain() const { return gainOfSub; }

    double cutoff() const; ///< In Hz, and never too high for the filter.
    std::span<const double> filterShares() const { return typeShares; }

    double velocity() const { return note.glide().loudness(); }
    Gains sideGains() const { return gainsOfSides; }

private:
    static constexpr std::size_t filterTypes = static_cast<std::size_t>(FilterType::count);

    template <typename Move>
    void movePitches(bool waveComesIn, bool subComesIn, Move move);
    template <typename Change>
    void moveOscillators(double typed, double tune, bool waveComesIn, Change change);
    std::size_t pitchesWanted() const;
    double semitonesOf(std::size_t oscillator) const;
    bool isChosen(std::size_t filterType) const;
    void moveSweep(int frames);
    void workOutGains();

    /// A wave that fades out for another one keeps its width.
    const WaveSource& wantedSource() const { return waveChoice.now() == nextWave ? nextSource : sources.now(); }

    double sampleRate = 44100;
    PlayedControls controls;
    PlayedNote note; ///< One pitch of it moves the chord and the sub along. All at once takes the place of a chord.
    Progress sweep; ///< At 1 it is 60 dB down.
    double sweepLevel = 0; ///< 0 also when it moves nothing.
    Lfo lfo;

    FadedChoice<const Wave*> waveChoice;
    const Wave* nextWave = nullptr;
    CrossFade<WaveSource> sources; ///< Of the wave that plays now.
    WaveSource nextSource;         ///< Of the next wave.
    FadedChoice<int> subOctave;
    std::array<double, filterTypes> typeShares{}; ///< How much of each filter type is heard.

    std::span<const int> chord; ///< In semitones above the typed note.
    std::size_t oscillatorCount = 1;
    std::array<MovingPitch, mostTogether> pitches;
    double countForGain = 1; ///< Follows the number of pitches without a jump.
    MovingPitch subPitch;
    MovingPitch typedPitch; ///< Noise follows this one, however high it gets.
    double subLoops = 1;

    double gainOfWave = 0;
    double gainOfSub = 0;
    Gains gainsOfSides{};

    // What takes long to work out, and changes seldom.
    MovingPitch::Shares sharesOfTick{};
    int framesOfShares = 0;
    LastResult ratioOfNote;
    LastResult ratioOfTurn;
    std::array<LastResult, mostTogether> ratiosOfPitches;
    LastResult loopsInOctave;
    LastResult gainWithSub;
    LastResult gainOfEach;
    LastResult leftShare;
    LastResult rightShare;
};

} // namespace iconsequence
