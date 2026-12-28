#pragma once

#include "core/playback/NoteEvent.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/voices/TrackVoices.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// Turns note events into each track's sound. Safe on the sound thread.
class Synth {
public:
    /// Allocates memory, so call it away from the sound thread. For the same reason there are no copies.
    explicit Synth(double sampleRate);
    Synth(const Synth&) = delete;
    Synth& operator=(const Synth&) = delete;

    /// Replaces what is in `out` and in `earlier`. Events must be in time order and lie inside the block.
    /// `framesPerStep` is the length of a step now, also while stopped, for sounds that follow the tempo.
    /// `earlier` gets what still sounds from before leaveSong(), with the faders it had then.
    void render(std::span<const NoteEvent> events,
        std::span<const InstrumentSound> instruments,
        double framesPerStep,
        const TrackBlocks& out,
        const TrackBlocks& earlier);

    /// From the next render() on. Nothing at first.
    void setSolo(const std::optional<OscillatorSolo>& next) { solo = next; }

    /// Another song is opened. What sounds now rings on with these faders, and follows nothing any more.
    void leaveSong(const std::array<float, trackCount>& faders);

    /// True once every note has faded out.
    bool isSilent() const;

private:
    // One for each track. In lists, so that a player fits on a small stack.
    std::vector<TrackVoices> tracks;
    std::vector<TrackVoices> previews;
    std::optional<OscillatorSolo> solo;
};

} // namespace iconsequence
