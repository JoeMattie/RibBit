#pragma once

#include "core/model/Pattern.h"

#include <variant>

namespace iconsequence {

/// Starts a note, and lets go of whatever this track was playing. When note.glide is true and the
/// track is still sounding, the sound slides to the new pitch instead of starting again.
/// One NoteStart may start several voices, so nothing outside the synth may count voices.
struct NoteStart {
    Note note;
    double framesPerStep; ///< The length of a step now, for settings that are counted in steps.
};

/// Lets go of whatever this track is playing. Its fade-out begins.
struct NoteRelease {};

struct NoteEvent {
    int frame; ///< Counted from the start of the block.
    int track;
    std::variant<NoteStart, NoteRelease> action;
};

} // namespace iconsequence
