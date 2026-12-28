#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/Choices.h"
#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Random.h"
#include "synth/voices/Arpeggio.h"
#include "synth/voices/Glide.h"
#include "synth/voices/Lfo.h"
#include "synth/voices/MovingPitch.h"
#include "synth/voices/PlayedControls.h"
#include "synth/voices/Progress.h"
#include "synth/voices/Smooth.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// Everything in a voice that moves slowly: what the notes, the sweep, the LFO, the arpeggio and the roll do by
/// themselves, and what follows the controls. It is worked out once in a tick.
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

    void start(const Note& note, const OscillatorSound& sound, RandomStream forLfo);
    void glideTo(const Note& note);
    void changeChord(const ArpPitches& chordOfNote) { arpeggio.changeChord(chordOfNote); }

    /// The one place where settings and the tempo come in, before a tick is worked out from them.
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
    double loopsOfSub() const;
    double notePitch() const { return typedPitch.pitch(); }

    double waveGain() const;
    double subGain() const;

    double cutoff() const; ///< In Hz, and never too high for the filter.
    std::span<const double> filterShares() const { return typeShares; }

    double velocity() const { return glide.loudness(); }
    Gains sideGains() const;

private:
    static constexpr std::size_t filterTypes = static_cast<std::size_t>(FilterType::count);

    template <typename Move>
    void movePitches(bool waveComesIn, bool subComesIn, Move move);
    template <typename Change>
    void moveOscillators(double typed, double tune, bool waveComesIn, Change change);
    std::size_t pitchesWanted() const;
    double semitonesOf(std::size_t oscillator) const;
    bool isChosen(std::size_t filterType) const;

    /// A wave that fades out for another one keeps its width.
    const WaveSource& wantedSource() const { return waveChoice.now() == nextWave ? nextSource : sources.now(); }

    double sweepLevel() const;
    double levelWithSub() const;

    double sampleRate = 44100;
    PlayedControls controls;
    Glide glide;
    Progress sweep; ///< At 1 it is 60 dB down.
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

    // A roll plays the chord with one oscillator, one note at a time.
    double rollNotesPerStep = 0;
    Progress roll;

    /// Its pitches take turns and move the chord and the sub along. Or they sound at once, in place of a chord.
    Arpeggio arpeggio;
};

} // namespace iconsequence
