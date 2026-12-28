#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/OscillatorSolo.h"
#include "synth/voices/OscillatorVoice.h"
#include "synth/voices/PlayedNote.h"

#include <array>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// The sound of one note, or of one pitch of its arpeggio, with all its oscillators, from its start until the last of
/// them has died away. They all start together. Each has an envelope of its own, so one can end long before the others.
///
/// It has the same functions as OscillatorVoice, and passes them on.
class Voice {
public:
    void prepare(double newSampleRate);

    /// All oscillators get the same noise, so that a copy of the first one is exact.
    void start(const Note& note, const InstrumentSound& sound, std::uint64_t seed, double stepsLate = 0);

    /// The same for a note that may be on its way already.
    void start(const PlayedNote& note, InstrumentNumber instrument, const InstrumentSound& sound, std::uint64_t seed,
        double stepsLate);

    /// An oscillator whose Length is over does not come back.
    void glideTo(const Note& note, double stepsLate = 0);

    void changeChord(const ArpPitches& pitches);

    void release();
    void cutOff();

    /// One that was switched off ends within 5 ms, and one that was switched on waits for the next note.
    void follow(const InstrumentSound* inSlot, double framesPerStep);

    /// Without one, or with one of another sound, all oscillators are heard.
    void hearOnly(const std::optional<OscillatorSolo>& solo);

    void leaveSong(float faderOfTrack);
    bool hasLeftSong() const { return parts.front().hasLeftSong(); }

    void addTo(StereoBlock out);

    bool isActive() const;
    bool isHeld() const; ///< Whether any oscillator is.
    bool isFading() const { return isActive() && !isHeld() && !isCut(); }
    bool isCut() const; ///< Whether all that still sound are.

    double loudness() const; ///< Of the loudest oscillator.
    float lastOutput() const;

    InstrumentNumber instrument() const { return playing; }

private:
    InstrumentNumber playing{1};
    std::array<OscillatorVoice, mostOscillators> parts;
};

} // namespace iconsequence
