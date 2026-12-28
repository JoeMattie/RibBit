#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/voices/HeldNote.h"
#include "synth/voices/Leftovers.h"
#include "synth/voices/OscillatorSolo.h"
#include "synth/voices/Voice.h"

#include <array>
#include <optional>
#include <span>

namespace iconsequence {

/// The voices of one track. A new note lets the old one go, and the old one fades out while the new one starts. So does
/// each new pitch of a note whose arpeggio takes turns.
class TrackVoices {
public:
    /// `trackNumber` counts from 0. With NoteStart::step, it gives each slot of the grid its own noise.
    void prepare(double newSampleRate, int trackNumber);

    /// `instruments` is indexed from instrument number 1. A note for a missing instrument is silent.
    void start(const NoteStart& start, std::span<const InstrumentSound> instruments);
    void release();

    /// The held note plays these pitches from now on. Does nothing when none is held. When they take turns and nothing
    /// sounds any more, the first one starts at once.
    void changeChord(const ArpPitches& pitches);

    /// Silences the track within 5 ms.
    void cutOff();

    /// The same, but the note that is held goes on.
    void cutOffFading();

    /// `framesPerStep` is the length of a step now. It changes with the tempo, also while a note sounds.
    /// A voice whose instrument is gone, as after undoing "Add instrument", ends for good, within 5 ms.
    void addTo(StereoBlock out,
        std::span<const InstrumentSound> instruments,
        double framesPerStep,
        const std::optional<OscillatorSolo>& solo = {});

    /// Another song is opened. What sounds now rings on as it is, with the track's fader of now, and no glide
    /// note takes it over. From here on it comes from addEarlierSongTo(). Everything else works as before.
    void leaveSong(float fader);

    /// Adds what still sounds from songs that were open before. The faders are already in it.
    void addEarlierSongTo(StereoBlock out);

    /// Whether everything has ended. A sound that is only quiet for a moment has not.
    bool isSilent() const;

    int activeVoices() const;

private:
    /// False when nothing is held that could go on with this note.
    bool glideTo(const NoteStart& start, std::span<const InstrumentSound> instruments);

    void releaseVoices();
    void startVoice(double framesPerStep);
    void limitFading();
    Voice& freeVoice(double framesPerStep);

    /// Plays the voices that belong to the song, or those of songs before it, and starts each pitch on its sample.
    template <typename Follow>
    void addVoicesTo(StereoBlock out, bool ofEarlierSong, double framesPerStep, Follow follow);
    void startPitchWhenDue(double framesPerStep);

    /// Notes with a long release pile up. More than this many would be hard to tell apart, so the quietest
    /// is cut off to make room for a new one.
    static constexpr int mostWholeVoices = 4;

    /// One more, so that the one that is cut off can end without a click.
    static constexpr int voiceCount = 5;

    std::array<Voice, voiceCount> voices;
    HeldNote held;
    int track = 0;
    Leftovers leftovers; ///< Notes can come faster than voices can end.
    Leftovers earlierLeftovers;
};

} // namespace iconsequence
