#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/voices/Voice.h"

#include <array>
#include <span>

namespace iconsequence {

/// The voices of one track. A new note lets the old one go, and the old one fades out while the new one starts.
class TrackVoices {
public:
    void prepare(double sampleRate);

    /// `instruments` is indexed from instrument number 1. A note for a missing instrument is silent.
    void start(const NoteStart& start, std::span<const InstrumentSound> instruments);
    void release();

    /// A voice whose instrument is gone, as after undoing "Add instrument", ends for good, within 5 ms.
    void addTo(StereoBlock out, std::span<const InstrumentSound> instruments);

    bool isSilent() const;

private:
    void limitFading();
    Voice& freeVoice();

    /// Notes with a long release pile up. When more than this many fade at once, the quietest is cut off.
    static constexpr int mostFading = 3;

    /// One held, the fading ones, and room for those being cut off.
    static constexpr int voiceCount = 8;
    std::array<Voice, voiceCount> voices;

    InstrumentSound plainSound; ///< Stands in for an instrument that was removed while it sounded.
};

} // namespace iconsequence
