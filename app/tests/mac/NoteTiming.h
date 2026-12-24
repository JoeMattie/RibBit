#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace iconsequence {

// How well the notes in a recording keep to a beat.
struct NoteTiming {
    int found = 0;
    int expected = 0;
    double worstError = 0; // Frames.

    bool isGood() const { return found > 0 && found == expected && worstError <= 1; }
};

// The recording is `frameCount` frames of a beat that was already going when it began and still is when
// it ends, with a note every `apart` frames. `starts` are the frames where notes were found.
inline NoteTiming timeNotes(std::span<const std::int64_t> starts, std::int64_t frameCount, double apart)
{
    const auto notesIn = [&](double frames) { return std::max(0, static_cast<int>(std::floor(frames / apart))); };
    if (starts.empty())
        return {.expected = notesIn(static_cast<double>(frameCount))};

    const auto first = static_cast<double>(starts.front());
    const auto last = static_cast<double>(frameCount - 1);
    NoteTiming timing{.found = static_cast<int>(starts.size()),
                      .expected = notesIn(first) + 1 + notesIn(last - first)};
    for (int note = 0; note < timing.found; ++note) {
        const auto start = static_cast<double>(starts[static_cast<std::size_t>(note)]);
        timing.worstError = std::max(timing.worstError, std::abs(start - (first + apart * note)));
    }
    return timing;
}

} // namespace iconsequence
