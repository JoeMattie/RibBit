#pragma once

#include "core/model/Instrument.h"
#include "core/model/Pattern.h"
#include "core/model/Values.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace iconsequence {

inline constexpr int mostPatterns = 999;
inline constexpr int mostOrderEntries = 999;

struct TrackSettings {
    Volume volume{80};

    friend bool operator==(const TrackSettings&, const TrackSettings&) = default;
};

/// Everything that is saved in a project file and covered by undo.
///
/// Change a song through Editor in core/edit, never directly, or undo will miss the change.
struct Song {
    std::string name;
    Tempo tempo{120};
    Shuffle shuffle{0};
    std::array<TrackSettings, trackCount> tracks{};

    /// Instrument number 1 is the first. A note may name a number that has no instrument yet: it is silent.
    std::vector<Instrument> instruments;

    std::vector<Pattern> patterns;

    /// The patterns in the order they play. A pattern may appear many times, or not at all.
    std::vector<PatternId> order;

    /// The id the next new pattern gets.
    PatternId nextPatternId{1};

    const Pattern* findPattern(PatternId id) const;
    Pattern* findPattern(PatternId id);
    const Instrument* findInstrument(InstrumentNumber number) const;

    friend bool operator==(const Song&, const Song&) = default;
};

/// One empty pattern, played once, and one instrument with default settings.
Song makeNewSong();

/// Says in plain English what is wrong with a song, or nothing when it is sound.
/// Editor runs it after every change and the song file reader runs it after every load, so other
/// code can rely on what it checks.
std::optional<std::string> findProblem(const Song& song);

} // namespace iconsequence
