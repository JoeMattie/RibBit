#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/voices/Voice.h"

#include <array>
#include <span>

namespace iconsequence {

/// The voices of one track. A new note lets the old one go, and the old one fades out while the new one starts.
class TrackVoices {
public:
    /// `trackNumber` counts from 0. With the step, it gives each slot of the grid its own noise.
    void prepare(double newSampleRate, int trackNumber);

    /// `instruments` is indexed from instrument number 1. A note for a missing instrument is silent.
    void start(const NoteStart& start, std::span<const InstrumentSound> instruments);
    void release();

    /// Ends everything within 5 ms, without a click.
    void cutOff();

    /// `framesPerStep` is the length of a step now. It changes with the tempo, also while a note sounds.
    /// A voice whose instrument is gone, as after undoing "Add instrument", ends for good, within 5 ms.
    void addTo(StereoBlock out, std::span<const InstrumentSound> instruments, double framesPerStep);

    /// Whether everything has ended. A sound that is only quiet for a moment has not.
    bool isSilent() const;

    int activeVoices() const;

private:
    void makeRoom();
    Voice& freeVoice();
    void addRemainder(StereoBlock out);

    /// Notes with a long release pile up. More than this many would be hard to tell apart, so the quietest
    /// is cut off to make room for a new one.
    static constexpr int mostWholeVoices = 4;

    /// One more, so that the one that is cut off can end without a click.
    static constexpr int voiceCount = 5;

    std::array<Voice, voiceCount> voices;
    int track = 0;

    // Notes can come faster than voices can end. Then a voice starts again at once, and what it played
    // last dies away here.
    StereoSample remainder;
    float remainderFactor = 0;
};

} // namespace iconsequence
