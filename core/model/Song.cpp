#include "core/model/Song.h"

#include "core/support/Text.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace iconsequence {

InstrumentNumber PadAssignments::assigned(PadNumber pad) const
{
    return overrides.at(pad.value() - 1).value_or(InstrumentNumber{pad.value()});
}

void PadAssignments::set(PadNumber pad, InstrumentNumber instrument)
{
    auto& target = overrides.at(pad.value() - 1);
    if (instrument.value() == pad.value())
        target.reset();
    else
        target = instrument;
}

std::optional<InstrumentNumber> Song::padInstrument(PadNumber pad) const
{
    const auto number = trackLock ? instrumentOfTrack(pad.value() - 1) : pads.assigned(pad);
    return findInstrument(number) ? std::optional{number} : std::nullopt;
}

const Pattern* Song::findPattern(PatternId id) const
{
    const auto found = std::ranges::lower_bound(patterns, id, {}, &Pattern::id);
    return found == patterns.end() || found->id != id ? nullptr : &*found;
}

Pattern* Song::findPattern(PatternId id)
{
    return const_cast<Pattern*>(std::as_const(*this).findPattern(id));
}

const Instrument* Song::findInstrument(InstrumentNumber number) const
{
    const auto index = static_cast<std::size_t>(number.value() - InstrumentNumber::lowest);
    return index < instruments.size() ? &instruments[index] : nullptr;
}

namespace {

std::string limitReached(const std::string& what, int most, const std::string& things)
{
    return what + " can have " + std::to_string(most) + " " + things + " at most.";
}

std::optional<std::string> findProblem(const DrawnWave& wave)
{
    if (characterCount(wave.name) > DrawnWave::longestName)
        return limitReached("The name of a drawn wave", DrawnWave::longestName, "characters");
    if (wave.points.size() < DrawnWave::fewestPoints || wave.points.size() > DrawnWave::mostPoints)
        return "A drawn wave has too few or too many points.";
    if (std::ranges::any_of(wave.points, [](int point) { return std::abs(point) > DrawnWave::highest; }))
        return "A drawn wave has a point that is too high or too low.";
    return std::nullopt;
}

std::optional<std::string> findProblem(const ControlValues& settings)
{
    for (const auto& [control, value] : settings) {
        if (const auto* number = std::get_if<double>(&value); number && !std::isfinite(*number))
            return "The instrument setting \"" + control + "\" is not a number.";
        if (const auto* wave = std::get_if<DrawnWave>(&value))
            if (auto problem = findProblem(*wave))
                return problem;
    }
    return std::nullopt;
}

std::optional<std::string> findProblem(const Instrument& instrument)
{
    if (characterCount(instrument.name) > longestInstrumentName)
        return limitReached("The name of an instrument", longestInstrumentName, "characters");
    for (const ControlValues& oscillator : instrument.otherOscillators)
        if (auto problem = findProblem(oscillator))
            return problem;
    return findProblem(instrument.controls);
}

std::optional<std::string> findProblemInSavedSounds(const std::vector<Instrument>& sounds)
{
    if (sounds.size() > mostSavedSounds)
        return limitReached("A song", mostSavedSounds, "saved sounds");
    std::set<std::string_view> names;
    for (const Instrument& sound : sounds) {
        if (auto problem = findProblem(sound))
            return problem;
        if (!names.insert(sound.name).second)
            return "Two saved sounds of a song have the same name.";
    }
    return std::nullopt;
}

std::optional<std::string> findProblemInAutomation(const std::vector<Pattern>& patterns)
{
    std::size_t notes = 0;
    std::size_t changes = 0;
    for (const Pattern& pattern : patterns) {
        notes += pattern.automation.size();
        for (const auto& [position, note] : pattern.automation) {
            if (position.track < 0 || position.track >= tracksInPattern || position.step < 0 || position.step >= stepCount)
                return "An automation note stands outside its pattern.";
            if (note.changes.size() > mostChangesInNote)
                return limitReached("An automation note", mostChangesInNote, "changes");
            changes += note.changes.size();
            for (const auto& [control, value] : note.changes)
                if (const auto* number = std::get_if<double>(&value); number && !std::isfinite(*number))
                    return "The change of \"" + control + "\" in an automation note is not a number.";
        }
    }
    if (notes > mostAutomationNotes)
        return limitReached("A song", mostAutomationNotes, "automation notes");
    if (changes > mostAutomationChanges)
        return limitReached("A song", mostAutomationChanges, "changes in its automation notes");
    return std::nullopt;
}

std::optional<std::string> findProblemInEffects(const Song& song)
{
    const auto check = [](const Effect& effect) -> std::optional<std::string> {
        if (const auto* pumper = std::get_if<Pumper>(&effect))
            if (pumper->customCurve && !pumper->customCurve->isValid())
                return "A pumper curve is not valid.";
        return std::nullopt;
    };
    for (const Effect& effect : song.effects)
        if (auto problem = check(effect))
            return problem;
    for (const TrackGroupSettings& group : song.trackGroups)
        for (const Effect& effect : group.effects)
            if (auto problem = check(effect))
                return problem;
    for (const Effect& effect : song.masterEffects)
        if (auto problem = check(effect))
            return problem;
    return std::nullopt;
}

std::optional<std::string> findProblemInGoals(const Song& song)
{
    for (int place = 0; place < effectPlaceCount; ++place) {
        const auto index = static_cast<std::size_t>(place);
        if (song.effectsTurnedAround.at(index) && std::holds_alternative<NoEffect>(song.effects.at(index)))
            return "FX " + std::to_string(place + 1) + " is empty, and cannot stand on Send.";
        if (!canGoTo(song, place, song.effectGoals.at(index)))
            return "FX " + std::to_string(place + 1) + " goes where it cannot go.";
    }
    return std::nullopt;
}

void setInstrument(TrackSlots& slots, InstrumentNumber instrument)
{
    for (Slot& slot : slots)
        if (auto* note = std::get_if<Note>(&slot))
            note->instrument = instrument;
}

} // namespace

SoundOrigin Song::originOf(const Instrument& instrument) const
{
    const auto found = std::ranges::find_if(origins.value, [&](const SoundOrigin& known) {
        return known.sound == instrument.sound && known.origin == instrument.origin;
    });
    return found == origins.value.end() ? SoundOrigin{instrument.sound, instrument.origin} : *found;
}

bool haveSameIdentities(const Song& one, const Song& other)
{
    return std::ranges::equal(one.order, other.order, {}, &Column::identity, &Column::identity)
        && std::ranges::equal(one.patterns, other.patterns, {}, &Pattern::identity, &Pattern::identity)
        && std::ranges::equal(one.instruments, other.instruments, {}, &Instrument::sound, &Instrument::sound)
        && std::ranges::equal(one.instruments, other.instruments, {}, &Instrument::origin, &Instrument::origin)
        && one.effectPresets.value == other.effectPresets.value;
}

SlotGrid slotsOf(const Song& song, const Column& column)
{
    SlotGrid grid;
    for (int row = 0; row < rowCount; ++row)
        if (const auto id = column.at(row))
            if (const Pattern* pattern = song.findPattern(*id))
                grid.setRow(row, pattern->slots);
    if (song.trackLock)
        for (int track = 0; track < trackCount; ++track)
            setInstrument(grid.slots.at(track), instrumentOfTrack(track));
    return grid;
}

const Slot& slotAt(const Song& song, const Column& column, SlotPosition position)
{
    static const Slot empty;
    const auto id = column.at(rowOf(position.track));
    const Pattern* pattern = id ? song.findPattern(*id) : nullptr;
    return pattern ? pattern->at(inPattern(position)) : empty;
}

int playedStepCount(const Song& song, const Column& column)
{
    int steps = stepCount;
    for (const auto& id : column.patterns)
        if (const Pattern* pattern = id ? song.findPattern(*id) : nullptr)
            steps = std::min(steps, playedStepCount(*pattern));
    return steps;
}

Song makeNewSong()
{
    Song song;
    song.name = "New song";
    song.instruments.push_back({.name = "Instrument 1", .isDrum = false, .controls = {}});
    song.patterns.push_back({.id = patternWithNumber(0)});
    song.order.push_back(Column::with(patternWithNumber(0)));
    song.masterEffects.front() = Eq{};
    return song;
}

std::optional<std::string> findProblem(const Song& song)
{
    if (song.patterns.empty())
        return "A song needs at least one pattern.";
    if (song.order.empty())
        return "A song needs at least one pattern in its playing order.";
    if (song.instruments.empty())
        return "A song needs at least one instrument.";
    if (song.patterns.size() > mostPatterns)
        return limitReached("A song", mostPatterns, "patterns");
    if (song.order.size() > mostOrderEntries)
        return limitReached("A song", mostOrderEntries, "columns");
    if (song.instruments.size() > InstrumentNumber::highest)
        return limitReached("A song", InstrumentNumber::highest, "instruments");
    if (song.trackLock && song.instruments.size() < trackCount)
        return "In Instrument Track Lock Mode, a song needs an instrument for each of its " + std::to_string(trackCount)
            + " tracks.";

    if (characterCount(song.name) > longestSongName)
        return limitReached("The name of a song", longestSongName, "characters");
    if (characterCount(song.author) > longestAuthor)
        return limitReached("The author of a song", longestAuthor, "characters");
    if (characterCount(song.comment) > longestComment)
        return limitReached("The comment of a song", longestComment, "characters");

    std::set<Identity> identities;
    for (const Instrument& instrument : song.instruments) {
        if (auto problem = findProblem(instrument))
            return problem;
        if (!identities.insert(instrument.sound).second)
            return "A copied instrument has not got an identity of its own.";
    }
    if (auto problem = findProblemInSavedSounds(song.savedSounds))
        return problem;

    if (auto problem = findProblemInAutomation(song.patterns))
        return problem;
    if (auto problem = findProblemInGoals(song))
        return problem;
    if (auto problem = findProblemInEffects(song))
        return problem;

    std::optional<PatternId> before;
    for (const Pattern& pattern : song.patterns) {
        if (!identities.insert(pattern.identity).second)
            return "A copied pattern has not got an identity of its own.";
        if (before == pattern.id)
            return "Two patterns have the same number.";
        if (std::exchange(before, pattern.id) > pattern.id)
            return "The patterns are not in the order of their numbers.";
        if (pattern.id < lowestPatternId || pattern.id >= patternWithNumber(mostPatterns))
            return "A pattern must have a number from 0 to " + std::to_string(mostPatterns - 1) + ".";
    }
    for (const Column& column : song.order) {
        if (column.isEmpty())
            return "A place in the playing order has no pattern.";
        for (const auto& pattern : column.patterns)
            if (pattern && !song.findPattern(*pattern))
                return "The playing order names a pattern that does not exist.";
        if (!identities.insert(column.identity).second)
            return "A copied place in the playing order has not got an identity of its own.";
    }
    return std::nullopt;
}

int notesThatTrackLockChanges(const Song& song)
{
    if (song.trackLock)
        return 0;
    std::map<PatternId, std::set<int>> rows;
    for (const Column& column : song.order)
        for (int row = 0; row < rowCount; ++row)
            if (const auto& id = column.at(row))
                rows[*id].insert(row);
    int notes = 0;
    for (const auto& [id, rowsOfPattern] : rows) {
        const Pattern& pattern = *song.findPattern(id);
        for (int track = 0; track < tracksInPattern; ++track)
            for (const Slot& slot : pattern.slots.at(track))
                if (const Note* note = std::get_if<Note>(&slot))
                    notes += std::ranges::any_of(rowsOfPattern, [&](int row) {
                        return instrumentOfTrack(row * tracksInPattern + track) != note->instrument;
                    });
    }
    return notes;
}

void storeTrackInstruments(Song& song)
{
    if (!song.trackLock)
        return;
    std::set<PatternId> stored;
    for (int row = 0; row < rowCount; ++row) {
        for (const Column& column : song.order) {
            const auto& id = column.at(row);
            if (!id || !stored.insert(*id).second)
                continue;
            Pattern& pattern = *song.findPattern(*id);
            for (int track = 0; track < tracksInPattern; ++track)
                setInstrument(pattern.slots.at(track), instrumentOfTrack(row * tracksInPattern + track));
        }
    }
}

} // namespace iconsequence
