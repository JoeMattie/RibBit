#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/instruments/ControlTable.h"
#include "synth/voices/PlayedNote.h"
#include "synth/voices/Voice.h"

#include <cstdint>
#include <optional>

namespace iconsequence {

/// The note that a track holds: from its start until the next one, a stop, or a key that goes up. A voice may end long
/// before, but the note goes on.
///
/// When its pitches take turns, each of them is a voice of its own, and this says when the next one begins. It counts
/// from the start of the note, also when a glide note comes, and in steps of the same length, whatever Shuffle does to
/// the notes. The settings of now count at once, and the sound of the note stays when another one comes into the slot.
class HeldNote {
public:
    /// The seed is for the first pitch. Each later one gets another.
    void start(const NoteStart& start, const InstrumentSound& ofSlot, std::uint64_t firstSeed);

    /// Holds no wave table any more, so that those can be let go.
    void end() { sound.reset(); }

    void glideTo(const Note& note);
    void changeChord(const ArpPitches& chord);

    /// What is in the slot of its instrument now, and the length of a step. Without a sound there, it ends.
    void follow(const InstrumentSound* inSlot, double framesPerStep);

    /// From here on it follows nothing any more, and its next pitches get this fader.
    void leaveSong(float faderOfTrack);
    bool hasLeftSong() const { return fader.has_value(); }

    InstrumentNumber instrument() const { return number; }
    double framesPerStep() const { return stepLength; }

    /// All that has changed since counts from here on.
    void takeInChanges();

    bool takesTurns() const { return sound && note.arpeggio().takesTurns(); }

    /// Only while they take turns. 0 when it is time for it.
    std::int64_t framesUntilNextPitch() const;
    void nextTurn() { note.nextTurn(); }

    void moveOn(int frames) { framesSinceChange += frames; }

    /// Starts the pitch whose turn it is.
    void startOn(Voice& voice) const;

private:
    double turnsNow() const;
    PlayedNote noteNow() const;
    void beginChange();

    std::optional<InstrumentSound> sound; ///< Only while it is held.
    InstrumentNumber number{1};
    std::uint64_t seed = 0;
    double stepsLate = 0;
    std::optional<float> fader; ///< Only after it has left its song.

    // All this counts from the last change. So nothing depends on the lengths of the blocks since.
    PlayedNote note;
    double turns = 0; ///< How many pitches were over, and how much of the one after them.
    std::int64_t framesSinceChange = 0;

    double stepLength = 0; ///< In samples.
    double pitchesPerStep = 0;
    bool isAimed = false; ///< Whether `note` knows the settings and the tempo.
};

} // namespace iconsequence
