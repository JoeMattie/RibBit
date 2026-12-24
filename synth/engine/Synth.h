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
    void render(std::span<const NoteEvent> events, std::span<const InstrumentSound> instruments, const TrackBlocks& out);

    /// True once every note has faded out.
    bool isSilent() const;

private:
    void renderTracks(int start, int frameCount, std::span<const InstrumentSound> instruments, const TrackBlocks& out);

    std::array<TrackVoices, trackCount> tracks;
};

} // namespace iconsequence
