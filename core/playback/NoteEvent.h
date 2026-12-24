#pragma once

#include "core/model/Pattern.h"

#include <variant>

namespace iconsequence {

// The grid tells a track only these things. What a sound does in between is its own business, so one
// NoteStart may start several voices, or later a run of notes. Nothing outside the synth counts voices.

/// Starts a note, and lets go of whatever this track was playing.
///
/// When note.glide is true and a note is still held on the track, that sound slides to the new pitch
/// and velocity instead. It keeps its own instrument and glide time, and the glide note's instrument
/// is ignored. After an empty slot, or on a silent track, a glide note starts like any other note.
struct NoteStart {
    Note note;
    double framesPerStep; ///< The length of a step now, for settings that are counted in steps.
    int step = 0;         ///< The step of the pattern the note stands on, from 0. A key has step 0.
};

/// Lets go of whatever this track is playing. Its fade-out begins.
struct NoteRelease {
    bool endsPlaying = false; ///< Not an empty slot: playing ends here, and a key that is held ends with it.
};

/// Silences this track at once, with only as much fade as it takes to avoid a click.
struct NoteCut {
    bool sparesHeldNote = false; ///< Then only what is fading out is cut.
};

struct NoteEvent {
    int frame; ///< Counted from the start of the block.
    int track;
    std::variant<NoteStart, NoteRelease, NoteCut> action;
};

} // namespace iconsequence
