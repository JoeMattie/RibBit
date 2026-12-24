#pragma once

#include "tests/timing/ReferencePlayer.h"

#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <vector>

namespace iconsequence {

/// One sound, from the note that starts it to the moment it is let go.
struct HeardNote {
    struct Bend {
        std::int64_t frame;
        Note to;

        friend bool operator==(const Bend&, const Bend&) = default;
    };

    int track = 0;
    std::int64_t start = 0;
    Note note;
    std::vector<Bend> bends = {};       ///< The glide notes that it slides to.
    std::optional<std::int64_t> end = {}; ///< Empty while it still sounds.

    friend bool operator==(const HeardNote&, const HeardNote&) = default;
};

std::ostream& operator<<(std::ostream& out, const HeardNote& note);

/// What a synth makes of the events that a sequencer sends, by the contract in core/playback/NoteEvent.h.
/// The notes come track by track, and in time order within a track.
std::vector<HeardNote> heardFrom(std::span<const reference::Expected> events);

/// What a person must hear, by "How long notes last" in docs/spec/feature-spec.md. It looks along the slots
/// that played, one track at a time: a note lasts one step, and one more for each mark or glide note that
/// comes right after it in playing order.
std::vector<HeardNote> heardBySpec(std::span<const reference::PlayedStep> steps);

} // namespace iconsequence
