#include "export/render/HeardSong.h"

#include "core/model/EffectControls.h"
#include "core/model/Racks.h"
#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

/// `track` counts from 0.
using NoteTest = std::function<bool(std::size_t track, const Note& note)>;

bool hasNote(const SlotGrid& grid, const NoteTest& isMeant)
{
    const auto played = static_cast<std::size_t>(playedStepCount(grid));
    for (std::size_t track = 0; track < grid.slots.size(); ++track)
        for (std::size_t step = 0; step < played; ++step)
            if (const auto* note = std::get_if<Note>(&grid.slots[track][step]); note && isMeant(track, *note))
                return true;
    return false;
}

/// Whether a note like this plays in these positions.
bool hasNote(const Song& song, const PositionRange& range, const NoteTest& isMeant)
{
    for (int position = range.first; position <= range.last; ++position)
        if (hasNote(slotsOf(song, song.order.at(static_cast<std::size_t>(position))), isMeant))
            return true;
    return false;
}

using LeftOutInRow = std::array<bool, tracksInPattern>;

LeftOutInRow leftOutInRow(const std::array<bool, trackCount>& idle, int row)
{
    LeftOutInRow leftOut{};
    std::copy_n(idle.begin() + row * tracksInPattern, tracksInPattern, leftOut.begin());
    return leftOut;
}

Pattern withoutTracks(Pattern pattern, const LeftOutInRow& leftOut, PatternId newId)
{
    pattern.id = newId;
    pattern.identity = Identity();
    for (std::size_t track = 0; track < leftOut.size(); ++track)
        if (leftOut[track])
            std::ranges::replace_if(
                pattern.slots[track], [](const Slot& slot) { return !std::holds_alternative<PatternBreak>(slot); },
                Slot{Empty{}});
    return pattern;
}

/// What decides which tracks are heard.
struct Faders {
    std::array<TrackSettings, trackCount> tracks;
    std::array<TrackGroupSettings, rowCount> groups;

    std::array<bool, trackCount> silent() const { return silentTracks(tracks, groups); }
};

/// The tracks as open as they ever are: a MUTE, SOLO or volume that automation notes change somewhere silences nothing
/// here, and a send that they change is at its highest.
Faders mostOpenFaders(const Song& song)
{
    Faders faders{song.tracks, song.trackGroups};
    bool isSoloMoved = false; // Of any track, because the others hang on it.
    const auto open = [&](auto& strip, const std::string& setting) {
        if (setting == "solo")
            isSoloMoved = true;
        else if (setting == "mute")
            strip.mute = false;
        else if (setting == "volume")
            strip.volume = Volume{Volume::highest};
    };
    std::set<std::pair<PatternId, int>> seen;
    const auto look = [&](const std::string& control, int row) {
        const auto name = ControlName::from(control);
        if (!name)
            return;
        const ControlName inRow = name->inRow(row);
        const auto index = static_cast<std::size_t>(inRow.number - 1);
        if (inRow.owner == ControlName::Owner::trackGroup)
            open(faders.groups[index], inRow.setting);
        if (inRow.owner != ControlName::Owner::track)
            return;
        open(faders.tracks[index], inRow.setting);
        if (const auto place = placeOfSend(inRow.setting))
            faders.tracks[index].sends[static_cast<std::size_t>(*place)] = Volume{Volume::highest};
    };
    for (const Column& column : song.order)
        for (int row = 0; row < rowCount; ++row)
            if (const auto& id = column.at(row); id && seen.emplace(*id, row).second)
                for (const auto& [position, note] : song.findPattern(*id)->automation)
                    for (const auto& [control, value] : note.changes)
                        look(control, row);
    if (isSoloMoved) {
        for (TrackSettings& track : faders.tracks)
            track.solo = false;
        for (TrackGroupSettings& group : faders.groups)
            group.solo = false;
    }
    return faders;
}

/// Whether automation notes change this control, which belongs to no track. An own name counts in every row.
bool moves(const Song& song, const std::string& control)
{
    return std::ranges::any_of(song.patterns, [&](const Pattern& pattern) {
        return std::ranges::any_of(
            pattern.automation, [&](const auto& entry) { return entry.second.changes.contains(control); });
    });
}

/// The tracks that MUTE, SOLO or their own volume of 0 silences from the first step to the last. Nothing of them goes
/// through any effect.
std::array<bool, trackCount> silentOnTheirOwn(const Faders& faders)
{
    auto silent = faders.silent();
    for (std::size_t track = 0; track < silent.size(); ++track)
        silent[track] = silent[track] || faders.tracks[track].volume.value() == 0;
    return silent;
}

/// Also those of a group that is at 0 all the time.
std::array<bool, trackCount> neverHeardTracks(const Faders& faders)
{
    auto unheard = silentOnTheirOwn(faders);
    for (std::size_t track = 0; track < unheard.size(); ++track)
        unheard[track] = unheard[track] || faders.groups[track / tracksInPattern].volume.value() == 0;
    return unheard;
}

/// Whether MUTE or their own volume of 0 silences these four tracks from the first step to the last.
bool isSilentGroup(int group, const Faders& faders)
{
    const TrackGroupSettings& settings = faders.groups[static_cast<std::size_t>(group)];
    return settings.mute || settings.volume.value() == 0;
}

/// Whether anything of this track goes through the effect here, also after others that go into it.
bool sendsInto(std::size_t track, int place, const Song& song, const Faders& faders)
{
    for (int first = 0; first < effectPlaceCount; ++first)
        if (faders.tracks[track].sends[static_cast<std::size_t>(first)].value() > 0
            && goesInto(song.effectGoals, first, place))
            return true;
    return false;
}

/// Whether anything that this track sends comes to these four tracks in the end.
bool sendsToGroup(std::size_t track, int group, const Song& song, const Faders& faders)
{
    for (int place = 0; place < effectPlaceCount; ++place)
        if (faders.tracks[track].sends[static_cast<std::size_t>(place)].value() > 0
            && groupAtTheEnd(song.effectGoals, place) == group)
            return true;
    return false;
}

/// Whether nothing of what the effect here makes is ever heard, because it goes to four silent tracks.
bool goesToSilentGroup(const Song& song, int place, const Faders& faders)
{
    if (rackOf(place) != Rack::tracks)
        return false;
    const auto group = groupAtTheEnd(song.effectGoals, place);
    return group && isSilentGroup(*group, faders);
}

/// What automation notes make of this setting of an effect. A pattern can have its own name for one of four tracks, in
/// whichever row that is.
std::vector<ControlValue> valuesInNotes(const Song& song, int place, const EffectControl& control)
{
    const ControlName name = ControlName::ofEffect(place, control.kind, control.setting);
    std::vector<std::string> names{name.text()};
    if (name.group > 0)
        names.push_back(name.ownOf(name.group - 1).text());
    std::vector<ControlValue> values;
    for (const Pattern& pattern : song.patterns)
        for (const auto& [position, note] : pattern.automation)
            for (const std::string& each : names)
                if (const auto change = note.changes.find(each); change != note.changes.end())
                    values.push_back(change->second);
    return values;
}

/// What this setting of the effect in this place is at some time in the song.
std::set<int> valuesAtSomeTime(const Song& song, int place, std::string_view setting, int inSong)
{
    std::set<int> found{inSong};
    for (const EffectControl& control : effectControls())
        if (control.setting == setting && control.valueIn(effectAt(song, place)))
            for (const ControlValue& stored : valuesInNotes(song, place, control))
                if (const auto value = control.from(stored))
                    found.insert(*value);
    return found;
}

/// Whether the effect in this place goes by how loud all is that goes through it, as long as it has no Sidechain.
bool hearsWhatGoesThrough(const Song& song, int place)
{
    const Effect& effect = effectAt(song, place);
    const auto* filter = std::get_if<TrackFilter>(&effect);
    return std::holds_alternative<Compressor>(effect)
        || (filter != nullptr && valuesAtSomeTime(song, place, "follow", filter->follow.value()) != std::set{0});
}

/// For each place, the Sidechains that the effect there has at some time in the song. 0 is for what goes through it.
/// Empty for an effect that listens to nothing.
using Sidechains = std::array<std::set<int>, allEffectPlaceCount>;

Sidechains sidechainsIn(const Song& song)
{
    Sidechains all;
    for (int place = 0; place < allEffectPlaceCount; ++place) {
        const Effect& effect = effectAt(song, place);
        auto& found = all[static_cast<std::size_t>(place)];
        if (const auto* eq = std::get_if<Eq>(&effect)) {
            for (std::size_t band = 0; band < eq->bands.size(); ++band) {
                const std::string prefix = "band." + std::to_string(band + 1) + ".";
                const EqBand& current = eq->bands[band];
                if (!current.threshold
                    && valuesAtSomeTime(song, place, prefix + "threshold", eqThresholdOff) == std::set{eqThresholdOff})
                    continue;
                const auto types = valuesAtSomeTime(song, place, prefix + "type", static_cast<int>(current.type));
                if (std::ranges::any_of(types, [](int type) { return hasThreshold(static_cast<EqBand::Type>(type)); })) {
                    found.insert(0);
                    break;
                }
            }
            continue;
        }
        const Sidechain* inSong = sidechainOf(effect);
        const bool hearsAll = hearsWhatGoesThrough(song, place);
        if (inSong == nullptr || (std::holds_alternative<TrackFilter>(effect) && !hearsAll)) // One without Follow.
            continue;
        found = valuesAtSomeTime(song, place, "sidechain", inSong->value());
        if (!hearsAll)
            found.erase(0);
    }
    return all;
}

/// Whether an effect listens to this track, which is never heard itself, and changes how one that is heard sounds. With
/// a Sidechain, it hears that track also when it is silent. Without one, it can hear what goes through, also from a
/// group at 0.
bool changesOthers(std::size_t track, const Song& song, const Sidechains& sidechains, const Faders& faders)
{
    const bool isSilent = silentOnTheirOwn(faders)[track];
    const auto unheard = neverHeardTracks(faders);
    for (int place = 0; place < allEffectPlaceCount; ++place) {
        const Rack rack = rackOf(place);
        const std::optional<int> group = rowOfGroup(rack);
        if ((group && isSilentGroup(*group, faders)) || goesToSilentGroup(song, place, faders))
            continue;
        const auto goesThrough = [&](std::size_t each) {
            if (rack == Rack::tracks)
                return sendsInto(each, place, song, faders);
            if (rack == Rack::master)
                return !unheard[each];
            return rowOf(static_cast<int>(each)) == *group || sendsToGroup(each, *group, song, faders);
        };
        const auto hearsIt = [&](int sidechain) {
            return sidechain > 0 ? track == static_cast<std::size_t>(sidechain - 1) : !isSilent && goesThrough(track);
        };
        if (std::ranges::none_of(sidechains[static_cast<std::size_t>(place)], hearsIt))
            continue;
        for (std::size_t other = 0; other < unheard.size(); ++other)
            if (!unheard[other] && goesThrough(other))
                return true;
    }
    return false;
}

/// The tracks whose notes change nothing in the sound.
std::array<bool, trackCount> idleTracks(const Song& song)
{
    const Faders faders = mostOpenFaders(song);
    const Sidechains sidechains = sidechainsIn(song);
    auto idle = neverHeardTracks(faders);
    for (std::size_t track = 0; track < idle.size(); ++track)
        idle[track] = idle[track] && !changesOthers(track, song, sidechains, faders);
    return idle;
}

PositionRange allOf(const Song& song)
{
    return {0, static_cast<int>(song.order.size()) - 1};
}

/// Whether the note is on a track that is not silent and has an instrument.
auto playsSound(const Song& song, const std::array<bool, trackCount>& silent)
{
    return [&song, silent](std::size_t track, const Note& note) {
        return !silent[track] && static_cast<std::size_t>(note.instrument.value()) <= song.instruments.size();
    };
}

/// Whether this effect does anything at some time in the song.
bool isHeard(const Song& song, int place)
{
    const Effect& effect = effectAt(song, place);
    // A switch that is off has the value 0, too. A volume in decibels goes below 0 and silences nothing.
    return std::ranges::all_of(effectControls(), [&](const EffectControl& control) {
        const bool silencesAt0 = control.setting == "on" || (control.setting == "volume" && control.lowest == 0);
        const auto value = control.valueIn(effect);
        if (!silencesAt0 || !value || *value > 0)
            return true;
        return !valuesInNotes(song, place, control).empty();
    });
}

/// Whether the sound would be another one without this effect, also while it is off. On Send that is so when it goes to
/// four tracks or into another effect, when another one goes into it, and when all others have to wait for it.
bool isPartOfWays(const Song& song, int place)
{
    if (rackOf(place) != Rack::tracks || !isOnSend(song, place))
        return false;
    const auto index = static_cast<std::size_t>(place);
    return song.effectsTurnedAround[index] || song.effectGoals[index] != EffectGoal{ToMaster{}}
        || std::ranges::any_of(song.effectGoals, [&](const EffectGoal& goal) { return placeOf(goal) == place; });
}

/// Takes the effect away, so that it adds no silence at the end, or switches it off.
void silence(Song& song, int place)
{
    Effect& effect = effectAt(song, place);
    if (!isPartOfWays(song, place)) {
        effect = NoEffect{};
        if (rackOf(place) == Rack::tracks)
            song.effectsTurnedAround[static_cast<std::size_t>(place)] = false;
        return;
    }
    std::visit(
        []<typename Kind>([[maybe_unused]] Kind& kind) {
            if constexpr (!std::is_same_v<Kind, NoEffect>)
                kind.isOn = false;
        },
        effect);
}

Error because(std::string why)
{
    return {ErrorKind::refused, std::move(why)};
}

} // namespace

std::array<bool, trackCount> alwaysSilentTracks(const Song& song)
{
    return mostOpenFaders(song).silent();
}

LeftOutTracks leftOutTracks(const Song& song)
{
    const Faders faders = mostOpenFaders(song);
    const auto silent = faders.silent();
    LeftOutTracks leftOut;
    for (std::size_t track = 0; track < silent.size(); ++track) {
        const auto isOnIt = [track](std::size_t noteTrack, const Note&) { return noteTrack == track; };
        const bool isMuted = faders.tracks[track].mute || faders.groups[track / tracksInPattern].mute;
        if (silent[track] && hasNote(song, allOf(song), isOnIt))
            (isMuted ? leftOut.muted : leftOut.throughSolo).push_back(static_cast<int>(track));
    }
    return leftOut;
}

Song withoutSilentTracks(Song song)
{
    for (int place = 0; place < allEffectPlaceCount; ++place)
        if (!isHeard(song, place) || goesToSilentGroup(song, place, mostOpenFaders(song)))
            silence(song, place);

    // A pattern that stands in two rows can be silent in only one of them. So there is one of it for each way in which
    // its tracks are left out.
    const auto idle = idleTracks(song);
    std::map<std::pair<PatternId, LeftOutInRow>, PatternId> madeFrom;
    std::vector<Pattern> patterns;
    std::vector<Column> order = song.order;
    for (Column& column : order) {
        for (int row = 0; row < rowCount; ++row) {
            auto& id = column.at(row);
            if (!id)
                continue;
            const LeftOutInRow leftOut = leftOutInRow(idle, row);
            const auto [made, isNew] =
                madeFrom.try_emplace({*id, leftOut}, patternWithNumber(static_cast<int>(patterns.size())));
            if (isNew)
                patterns.push_back(withoutTracks(*song.findPattern(*id), leftOut, made->second));
            id = made->second;
        }
    }
    Song shorter = song;
    shorter.patterns = std::move(patterns);
    shorter.order = std::move(order);
    // One pattern in two rows can become two, and so can its automation notes. When that is too much for a song, it stays
    // as it is, and sounds the same. Only the end may come later.
    return findProblem(shorter) ? song : shorter;
}

std::optional<Error> whyNoNotesToExport(const Song& song, std::optional<PositionRange> positions)
{
    if (auto problem = findProblem(song))
        return because(*std::move(problem));
    const PositionRange all = allOf(song);
    const PositionRange range = positions.value_or(all);
    if (range.first < 0 || range.first > range.last || range.last > all.last)
        return because("There is no such position in the song.");

    // Each test asks for more than the one before.
    const auto silent = alwaysSilentTracks(song);
    if (!hasNote(song, range, [](std::size_t, const Note&) { return true; }))
        return because("There are no notes to export.");
    if (!hasNote(song, range, [&](std::size_t track, const Note&) { return !silent[track]; }))
        return because("All tracks with notes are muted, or silent because of SOLO.");
    if (!hasNote(song, range, playsSound(song, silent)))
        return because("The notes have no instrument, so nothing can be heard.");
    return std::nullopt;
}

std::optional<Error> whyNothingToExport(const Song& song, std::optional<PositionRange> positions)
{
    if (auto why = whyNoNotesToExport(song, positions))
        return why;
    if (song.masterVolume.value() == 0 && !moves(song, "master.volume"))
        return because("Master is at 0 in the Mixer, so nothing can be heard.");
    if (!hasNote(song, positions.value_or(allOf(song)), playsSound(song, neverHeardTracks(mostOpenFaders(song)))))
        return because("All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO.");
    return std::nullopt;
}

} // namespace iconsequence
