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
/// is ignored. After a stop, or on a silent track, a glide note starts like any other note.
struct NoteStart {
    Note note;
    double framesPerStep; ///< The length of a step now, for settings that are counted in steps.
    int step = 0;         ///< The step of the pattern the note stands on, from 0. A key has step 0.

    /// By how much the note is late because it starts on a whole sample, in steps, or early when this is less than 0.
    /// With it, what counts steps from the note on ends on the same samples as the steps of the grid.
    double stepsLate = 0;
};

/// Lets go of whatever this track is playing. Its fade-out begins.
struct NoteRelease {};

/// Silences this track at once, with only as much fade as it takes to avoid a click.
struct NoteCut {
    bool sparesHeldNote = false; ///< Then only what is fading out is cut.
};

/// The note that this track holds plays another chord from now on, without a new start. For keys that are added to it.
struct NoteChord {
    ArpPitches pitches; ///< Counted from the pitch with which the note started.
};

/// A track has two layers of sound. No event of one touches the other, but both go through the track's channel of
/// the mixer.
enum class Layer {
    main,   ///< The song and the piano keys, which take the track from each other.
    preview ///< What is tried out in the grid while the song plays.
};

struct NoteEvent {
    int frame; ///< Counted from the start of the block.
    int track;
    std::variant<NoteStart, NoteRelease, NoteCut, NoteChord> action;
    Layer layer = Layer::main;
};

} // namespace iconsequence
