#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/voices/TrackVoices.h"

#include <array>
#include <span>

namespace iconsequence {

/// Turns note events into each track's sound. Safe on the sound thread.
class Synth {
public:
    explicit Synth(double sampleRate);

    /// Replaces what is in `out`. Events must be in time order and lie inside the block.
    /// `framesPerStep` is the length of a step now, also while stopped, for sounds that follow the tempo.
    void render(std::span<const NoteEvent> events,
        std::span<const InstrumentSound> instruments,
        double framesPerStep,
        const TrackBlocks& out);

    /// True once every note has faded out.
    bool isSilent() const;

private:
    std::array<TrackVoices, trackCount> tracks;
};

} // namespace iconsequence
