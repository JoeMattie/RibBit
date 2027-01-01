#pragma once

#include "core/model/Column.h"
#include "core/model/EffectGoals.h"
#include "core/model/Effects.h"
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
inline constexpr int mostPatterns = 1000; ///< Their numbers go from 0 to one less.
inline constexpr int mostOrderEntries = 500;
/// Even when all of them are full of settings from a newer app, the largest song takes less than two thirds of what a
/// file may have. A higher number would need a higher oldestReader, because the apps of today leave out the rest.
inline constexpr int mostSavedSounds = 200;
/// Of all patterns together. They keep a song file small enough to open, and the sound thread fast enough.
inline constexpr int mostAutomationNotes = 20'000;
inline constexpr int mostAutomationChanges = 50'000;
inline constexpr int mostChangesInNote = 200;

// The longest texts, in characters. See characterCount().
inline constexpr int longestSongName = 100;
inline constexpr int longestAuthor = 100;
inline constexpr int longestComment = 1000;

struct TrackSettings {
    Volume volume{60}; ///< The limiter then has as little to do with 16 tracks as with eight at 80.
    bool mute = false; ///< The track is silent.
    bool solo = false; ///< While any track has this on, the tracks without it are silent. See silentTracks().
    Sends sends = noSends; ///< To the places of Song::effects, after the volume, MUTE and SOLO.

    friend bool operator==(const TrackSettings&, const TrackSettings&) = default;
};

/// Of the four tracks that a row of patterns plays, such as 5 to 8. They keep their own settings.
struct TrackGroupSettings {
    Volume volume{100}; ///< After the effects that the tracks go through, and before what they send and Master.
    bool mute = false;  ///< All four are silent.
    bool solo = false;  ///< As if each of the four had it on.
    /// For the four tracks together, after the effects that each goes through and before the volume.
    GroupPlaces effects{};

    friend bool operator==(const TrackGroupSettings&, const TrackGroupSettings&) = default;
};

/// Which kept sound an instrument belongs to, as the file of its song says it.
struct SoundOrigin {
    enum class Place {
        unknown, ///< Nobody has said it, as in a song from before the files had this.
        none,    ///< To none that anybody has kept. It can be a built-in one.
        own,     ///< To one of the person's own sounds.
        song     ///< To one of the savedSounds.
    };

    Identity sound{}; ///< Both are those of the instrument. When somebody gives it another sound, this is not about it.
    Identity origin{};
    Place place = Place::unknown;
    std::string name{}; ///< Of the kept sound, for the last two places.
    /// Tells which state the kept sound had when somebody chose it or saved into it. Empty when the instrument has the
    /// settings of that state itself, or when nobody knows it. See songfile/storage/SoundState.h.
    std::string state{};

    bool isKept() const { return place == Place::own || place == Place::song; }
};

/// In all racks together. Racks.h says which place is where.
inline constexpr int allEffectPlaceCount = effectPlaceCount + masterPlaceCount + rowCount * groupPlaceCount;

using PadNumber = Bounded<struct PadNumberTag, 1, trackCount>;

struct PadAssignments {
    InstrumentNumber assigned(PadNumber pad) const;
    void set(PadNumber pad, InstrumentNumber instrument);
    friend bool operator==(const PadAssignments&, const PadAssignments&) = default;

private:
    std::array<std::optional<InstrumentNumber>, trackCount> overrides{};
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
    std::array<TrackGroupSettings, rowCount> trackGroups{}; ///< That of a track is at rowOf(track).
    EffectPlaces effects = usualEffects();
    // Of the effects above. The commands are in core/edit/EffectGoalCommands.h.
    EffectGoals effectGoals{};
    /// Which stand on Send and usually do not, or the other way round. See isOnSend(). False for an empty place.
    EffectSwitches effectsTurnedAround{};
    MasterPlaces masterEffects{}; ///< For all tracks and effects together, before the master volume.
    Volume masterVolume{100};

    /// Instrument number 1 is the first. A note may name a number that has no instrument yet: it is silent.
    std::vector<Instrument> instruments;

    /// What a person puts into this song with Save as on the synth page. The sounds of the instruments are not
    /// repeated here. The commands for it are in core/edit/SavedSoundCommands.h. Nothing plays from here, so the
    /// names have to differ, but not the identities.
    std::vector<Instrument> savedSounds;

    /// Sorted by their numbers.
    std::vector<Pattern> patterns;

    /// What plays one after the other. A pattern may appear many times, or not at all.
    std::vector<Column> order;

    /// Instrument Track Lock Mode: while it is on, a note plays the instrument with the number of its track, whatever
    /// number the note holds. So ask instrumentOn(), and not the note.
    bool trackLock = false;
    PadAssignments pads{};
    std::optional<InstrumentNumber> padInstrument(PadNumber pad) const;

    /// Tells one switch of Instrument Track Lock Mode from another. It is empty until the mode is first switched.
    /// Not saved, and left out of ==.
    Uncompared<std::optional<Identity>> trackLockSwitch;

    /// Which preset somebody chose last for each effect, so that its name stays after a slider has moved. The
    /// places count as in Racks.h. Empty as long as nobody has chosen one for the effect that is there. Not saved, and
    /// left out of ==, but Undo brings it back.
    Uncompared<std::array<std::optional<Identity>, allEffectPlaceCount>> effectPresets;

    /// Tells where an effect has gone: this goes along when it moves to another place, and Undo brings it back. An
    /// effect that is put into a place takes over what stands there. Not saved, and left out of ==.
    Uncompared<std::array<Identity, allEffectPlaceCount>> effectIdentities;

    /// Only right in a song that has just been read or goes to be written. In between, kept sounds get other names, and
    /// only the app knows them. One that is missing here is unknown.
    Uncompared<std::vector<SoundOrigin>> origins;
    SoundOrigin originOf(const Instrument&) const;

    /// Tells an edit of this song from another song that is opened. Every edit and undo keeps it.
    UncomparedIdentity identity{};

    const Pattern* findPattern(PatternId id) const;
    Pattern* findPattern(PatternId id);
    const Instrument* findInstrument(InstrumentNumber number) const;

    /// Compares what is saved. See also haveSameIdentities().
    friend bool operator==(const Song&, const Song&) = default;
};

/// True when the two have the same patterns, places, sounds and chosen presets in the same order, and not only equal
/// ones. When two equal patterns change places, only this shows it. So it does when an instrument belongs to another
/// kept sound.
bool haveSameIdentities(const Song& one, const Song& other);

/// The instrument that belongs to a track, which counts from 0, while Song::trackLock is on.
constexpr InstrumentNumber instrumentOfTrack(int track)
{
    return InstrumentNumber{track + 1};
}

/// The instrument that this note plays when it stands on this track, which counts from 0.
inline InstrumentNumber instrumentOn(const Song& song, int track, const Note& note)
{
    return song.trackLock ? instrumentOfTrack(track) : note.instrument;
}

/// What the tracks of a column hold together, each note with the instrument that it plays there. An empty slot of the
/// column gives empty tracks.
SlotGrid slotsOf(const Song& song, const Column& column);

/// One slot as the pattern holds it. Its note plays instrumentOn(). The position must be in the grid.
const Slot& slotAt(const Song& song, const Column& column, SlotPosition position);

/// How many steps of a column play before the first pattern break in any of its rows, from 0 to 32.
int playedStepCount(const Song& song, const Column& column);

/// One empty pattern, which stands alone in the first row, and one instrument with default settings. The first place
/// of Master has an EQ, so that its screen shows the whole song. It changes no sample until somebody moves a band.
Song makeNewSong();

/// Says in plain English what is wrong with a song, or nothing when it is sound.
/// Editor runs it after every change and the song file reader runs it after every load, so other
/// code can rely on what it checks.
std::optional<std::string> findProblem(const Song& song);

/// How many notes would play another instrument if Instrument Track Lock Mode went on. A note counts once, also when its
/// pattern stands in several rows. Nothing would change while the mode is on already.
int notesThatTrackLockChanges(const Song& song);

/// While Song::trackLock is on, writes into the notes the instruments that they play. So an older app that does not know
/// the mode plays them right too. A pattern in several rows gets those of the topmost one, and a pattern that stands
/// nowhere keeps its own. Editor runs it after every change. findProblem() must find nothing in the song.
void storeTrackInstruments(Song& song);

} // namespace iconsequence
