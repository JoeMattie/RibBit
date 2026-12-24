#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/voices/Voice.h"

#include <array>
#include <span>

namespace iconsequence {

/// The voices of one track. A new note lets the old one go, and the old one fades out while the new one starts.
class TrackVoices {
public:
    /// `track` counts from 0. With NoteStart::step it tells slots apart, so a sound with a random part,
    /// such as noise, can start the same way each time a slot plays.
    void prepare(double sampleRate, int track);

    /// `instruments` is indexed from instrument number 1. A note for a missing instrument is silent.
    void start(const NoteStart& start, std::span<const InstrumentSound> instruments);
    void release();

    /// Silences the track within 5 ms.
    void cutOff();

    /// The same, but the note that is held goes on.
    void cutOffFading();

    /// `framesPerStep` is the length of a step now. It changes with the tempo, also while a note sounds.
    /// A voice whose instrument is gone, as after undoing "Add instrument", ends for good, within 5 ms.
    void addTo(StereoBlock out, std::span<const InstrumentSound> instruments, double framesPerStep);

    bool isSilent() const;

private:
    void limitFading();
    Voice& freeVoice();

    /// Notes with a long release pile up. When more than this many fade at once, the quietest is cut off.
    static constexpr int mostFading = 3;

    /// One held, the fading ones, and room for those being cut off.
    static constexpr int voiceCount = 8;
    std::array<Voice, voiceCount> voices;
};

} // namespace iconsequence
