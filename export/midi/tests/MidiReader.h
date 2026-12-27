#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence::test {

struct ReadNote {
    int pitch;
    int velocity;
    std::int64_t start;
    std::int64_t end;
};

struct ReadTrack {
    std::string name;
    std::optional<int> channel; ///< From 1, as programs show it.
    std::vector<ReadNote> notes; ///< In the order in which they start.
    std::vector<int> tempos;     ///< Microseconds for a beat.
    std::vector<std::string> timeSignatures;
    std::vector<std::pair<std::int64_t, std::string>> markers;
    std::int64_t end = 0;
};

struct ReadMidi {
    int format = 0;
    int ticksPerBeat = 0;
    std::vector<ReadTrack> tracks;
};

/// Reads a MIDI file. The test fails if the file is not complete: one end marker for each track, as its last event, one
/// end for each note, one channel for each track, and no note that starts while the same pitch sounds.
ReadMidi readMidi(std::span<const std::byte> bytes);

/// Such as "60 0-225, 64 200-800", and with the velocity "60 v100 0-225".
std::string inShort(const std::vector<ReadNote>& notes);
std::string withVelocity(const std::vector<ReadNote>& notes);

} // namespace iconsequence::test
