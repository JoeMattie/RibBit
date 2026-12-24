#pragma once

#include "core/model/Identity.h"
#include "core/model/Instrument.h"
#include "core/model/Pattern.h"
#include "core/model/Values.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace iconsequence {

// The same for editing and for song files.
inline constexpr int mostPatterns = 100; ///< Their numbers go from 0 to one less.
inline constexpr int mostOrderEntries = 500;
/// Even when all of them are full of settings from a newer app, the largest song takes less than two thirds of what a
/// file may have. A higher number would need a higher oldestReader, because the apps of today leave out the rest.
inline constexpr int mostSavedSounds = 200;

// The longest texts, in characters. See characterCount().
inline constexpr int longestSongName = 100;
inline constexpr int longestAuthor = 100;
inline constexpr int longestComment = 1000;

struct TrackSettings {
    Volume volume{80};
    bool mute = false; ///< The track is silent.
    bool solo = false; ///< While any track has this on, the tracks without it are silent.

    friend bool operator==(const TrackSettings&, const TrackSettings&) = default;
};

/// One place in the playing order. It turns into its pattern, and a pattern into a new place, by itself.
struct SongPlace {
    SongPlace(PatternId patternToPlay) : pattern(patternToPlay) {}
    operator PatternId() const { return pattern; }

    PatternId pattern;
    /// Stays the same when the place moves or gets another pattern.
    Identity identity{};

    /// Compares what is saved, so not the identity.
    friend bool operator==(const SongPlace& one, const SongPlace& other) { return one.pattern == other.pattern; }
    friend bool operator==(const SongPlace& one, PatternId other) { return one.pattern == other; }
};

/// Everything that is saved in a project file and covered by undo.
///
/// Change a song through Editor in core/edit, never directly, or undo will miss the change.
struct Song {
    std::string name;
    std::string author;
    std::string comment; ///< May have several lines.
    Tempo tempo{120};
    Shuffle shuffle{0};
    std::array<TrackSettings, trackCount> tracks{};
    Volume masterVolume{100};

    /// Instrument number 1 is the first. A note may name a number that has no instrument yet: it is silent.
    std::vector<Instrument> instruments;

    /// What a person puts into this song with Save as on the synth page. The sounds of the instruments are not
    /// repeated here. This is room for a later feature: the app carries the list along, but does not show or
    /// change it yet. Nothing plays from here, so the names have to differ, but not the identities.
    std::vector<Instrument> savedSounds;

    std::vector<Pattern> patterns;

    /// The patterns in the order they play. A pattern may appear many times, or not at all.
    std::vector<SongPlace> order;

    /// Tells an edit of this song from another song that is opened. Every edit and undo keeps it.
    UncomparedIdentity identity{};

    const Pattern* findPattern(PatternId id) const;
    Pattern* findPattern(PatternId id);
    const Instrument* findInstrument(InstrumentNumber number) const;

    /// Compares what is saved. See also haveSameIdentities().
    friend bool operator==(const Song&, const Song&) = default;
};

/// True when the two have the same patterns, places and sounds in the same order, and not only equal ones.
/// When two equal patterns change places, only this shows it.
bool haveSameIdentities(const Song& one, const Song& other);

/// The playing order as pattern ids only, to compare or to list.
std::vector<PatternId> patternsInOrder(const Song& song);

/// One empty pattern, played once, and one instrument with default settings.
Song makeNewSong();

/// Says in plain English what is wrong with a song, or nothing when it is sound.
/// Editor runs it after every change and the song file reader runs it after every load, so other
/// code can rely on what it checks.
std::optional<std::string> findProblem(const Song& song);

} // namespace iconsequence
