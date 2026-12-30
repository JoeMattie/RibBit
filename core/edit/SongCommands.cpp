#include "core/edit/SongCommands.h"

#include "core/edit/EffectGoalCommands.h"
#include "core/edit/NewPattern.h"
#include "core/edit/Refused.h"
#include "core/model/Racks.h"

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

Error noSuchPosition()
{
    return refused("There is no such position in the song.");
}

/// For a command that takes something out of the order.
Status checkSomethingPlays(const Song& song)
{
    if (song.order.empty())
        return refused("A song needs at least one pattern.");
    return Done{};
}

Error missingPattern()
{
    return refused("That pattern is no longer in the song.");
}

int placeCount(const Song& song)
{
    return static_cast<int>(song.order.size());
}

bool isPlace(const Song& song, int place)
{
    return place >= 0 && place < placeCount(song);
}

bool arePlaces(const Song& song, int place, int count)
{
    return isPlace(song, place) && count >= 1 && count <= placeCount(song) - place;
}

bool isSlot(const Song& song, OrderSlot slot)
{
    return isPlace(song, slot.place) && slot.row >= 0 && slot.row < rowCount;
}

std::optional<PatternId>& at(Song& song, OrderSlot slot)
{
    return song.order.at(slot.place).at(slot.row);
}

const std::optional<PatternId>& at(const Song& song, OrderSlot slot)
{
    return song.order.at(slot.place).at(slot.row);
}

bool hasPattern(const Song& song, OrderSlot slot)
{
    return isSlot(song, slot) && at(song, slot);
}

Error emptySlot()
{
    return refused("There is no pattern here.");
}

/// Inserts a column at a place from 0 to the length of the order.
Status insertColumn(Song& song, int place, Column column)
{
    if (place < 0 || place > placeCount(song))
        return noSuchPosition();
    column.identity = Identity();
    song.order.insert(song.order.begin() + place, std::move(column));
    return Done{};
}

Status playAgain(Song& song, int place, const std::vector<Column>& group)
{
    for (const Column& column : group) {
        for (const auto& id : column.patterns)
            if (id && !song.findPattern(*id))
                return missingPattern();
        if (const Status status = insertColumn(song, place, column); !status)
            return status;
        ++place;
    }
    return Done{};
}

Status copyAndPlay(Song& song, int place, const CopiedColumns& group)
{
    // Each new pattern is played at once, or its number would still count as free.
    std::map<PatternId, PatternId> copies;
    for (const Column& original : group.columns) {
        if (const Status status = insertColumn(song, place, {}); !status)
            return status;
        for (int row = 0; row < rowCount; ++row) {
            const auto& id = original.at(row);
            if (!id)
                continue;
            auto& slot = song.order.at(place).at(row);
            if (const auto known = copies.find(*id); known != copies.end()) {
                slot = known->second;
                continue;
            }
            const auto pattern = std::ranges::find(group.patterns, *id, &Pattern::id);
            if (const Status status = putCopy(song, slot, *pattern); !status)
                return status;
            copies.emplace(*id, *slot);
        }
        ++place;
    }
    return Done{};
}

/// Both slots have to be there.
Status copyInto(Song& song, OrderSlot from, OrderSlot to, CopyOfPattern kind)
{
    const Pattern original = *song.findPattern(*at(song, from));
    if (kind == CopyOfPattern::withNewNumber)
        return putCopy(song, at(song, to), original);
    at(song, to) = original.id;
    return Done{};
}

/// The empty slot to the right of this one, in a new column if need be.
OrderSlot makeRoomAfter(Song& song, OrderSlot slot)
{
    const OrderSlot next{slot.place + 1, slot.row};
    if (!isPlace(song, next.place) || at(song, next))
        song.order.insert(song.order.begin() + next.place, Column{});
    return next;
}

/// Whether taking this pattern away leaves nothing in its column.
bool isAlone(const Song& song, OrderSlot slot)
{
    return song.order.at(slot.place) == Column::with(*at(song, slot), slot.row);
}

/// Where a dragged pattern lands before empty columns go. The end of the song is no new place for the last column.
OrderSlot landingSlot(const Song& song, OrderSlot from, OrderSlot to)
{
    const bool isEndBehindItself = to.place == placeCount(song) && from.place + 1 == to.place && isAlone(song, from);
    return isEndBehindItself ? OrderSlot{from.place, to.row} : to;
}

void dropEmptyColumns(Song& song)
{
    std::erase_if(song.order, [](const Column& column) { return column.isEmpty(); });
}

Error emptyGroup()
{
    return refused("There is nothing to paste. Copy some positions first.");
}

bool isTrack(int track)
{
    return track >= 0 && track < trackCount;
}

Error noSuchTrack()
{
    return refused("There is no such track.");
}

Command changeTrack(std::string label, int track, std::function<void(TrackSettings&)> change)
{
    return {std::move(label), std::nullopt, [track, change = std::move(change)](Song& song) -> Status {
                if (!isTrack(track))
                    return noSuchTrack();
                change(song.tracks.at(track));
                return Done{};
            }};
}

Command changeTrackGroup(std::string label, int row, std::function<void(TrackGroupSettings&)> change)
{
    return {std::move(label), std::nullopt, [row, change = std::move(change)](Song& song) -> Status {
                if (row < 0 || row >= rowCount)
                    return refused("There are no such tracks.");
                change(song.trackGroups.at(row));
                return Done{};
            }};
}

Error noSuchEffectPlace()
{
    return refused("There is no such place for an effect.");
}

Status switchTo(bool isOn, Effect& effect)
{
    const auto change = [isOn](auto& kind) -> Status {
        if constexpr (std::is_same_v<decltype(kind), NoEffect&>) {
            return refused("There is no effect in this place.");
        } else {
            kind.isOn = isOn;
            return Done{};
        }
    };
    return std::visit(change, effect);
}

constexpr int noPlace = -1;

/// Such as 9 for the second one of Master. `index` counts from 0.
int placeInRack(Rack rack, int index)
{
    return index >= 0 && index < placesIn(rack) ? firstPlaceOf(rack) + index : noPlace;
}

} // namespace

Command renameSong(std::string name)
{
    return {"Rename song", std::nullopt, [name = std::move(name)](Song& song) -> Status {
                song.name = name;
                return Done{};
            }};
}

Command setAuthor(std::string author)
{
    return {"Author", std::nullopt, [author = std::move(author)](Song& song) -> Status {
                song.author = author;
                return Done{};
            }};
}

Command setComment(std::string comment)
{
    return {"Comment", std::nullopt, [comment = std::move(comment)](Song& song) -> Status {
                song.comment = comment;
                return Done{};
            }};
}

Command setTempo(Tempo tempo)
{
    return {"Tempo", std::nullopt, [tempo](Song& song) -> Status {
                song.tempo = tempo;
                return Done{};
            }};
}

Command setShuffle(Shuffle shuffle)
{
    return {"Shuffle", std::nullopt, [shuffle](Song& song) -> Status {
                song.shuffle = shuffle;
                return Done{};
            }};
}

Command setTrackVolume(int track, Volume volume)
{
    return changeTrack("Track volume", track, [volume](TrackSettings& settings) { settings.volume = volume; });
}

Command setMuted(int track, bool isMuted)
{
    return changeTrack(
        isMuted ? "Mute" : "Unmute", track, [isMuted](TrackSettings& settings) { settings.mute = isMuted; });
}

Command setSolo(int track, bool isSolo)
{
    return changeTrack(
        isSolo ? "Solo" : "Solo off", track, [isSolo](TrackSettings& settings) { settings.solo = isSolo; });
}

Command setMasterVolume(Volume volume)
{
    return {"Master volume", std::nullopt, [volume](Song& song) -> Status {
                song.masterVolume = volume;
                return Done{};
            }};
}

Command setTrackGroupVolume(int row, Volume volume)
{
    return changeTrackGroup(
        "Volume of four tracks", row, [volume](TrackGroupSettings& settings) { settings.volume = volume; });
}

Command setTrackGroupMuted(int row, bool isMuted)
{
    return changeTrackGroup(
        isMuted ? "Mute" : "Unmute", row, [isMuted](TrackGroupSettings& settings) { settings.mute = isMuted; });
}

Command setTrackGroupSolo(int row, bool isSolo)
{
    return changeTrackGroup(
        isSolo ? "Solo" : "Solo off", row, [isSolo](TrackGroupSettings& settings) { settings.solo = isSolo; });
}

Command setSend(int track, int place, Volume amount)
{
    return {"Send", std::nullopt, [track, place, amount](Song& song) -> Status {
                if (!isTrack(track))
                    return noSuchTrack();
                if (placeInRack(Rack::tracks, place) == noPlace)
                    return noSuchEffectPlace();
                song.tracks.at(track).sends.at(place) = amount;
                return Done{};
            }};
}

Command setEffect(int place, Effect effect)
{
    return setEffectAt(placeInRack(Rack::tracks, place), effect);
}

Command switchEffect(int place, bool isOn)
{
    return switchEffectAt(placeInRack(Rack::tracks, place), isOn);
}

Command setEffectAt(int place, Effect effect)
{
    return {"Effect", std::nullopt, [place, effect](Song& song) -> Status {
                if (!isPlaceOfEffect(place))
                    return noSuchEffectPlace();
                if (!canStandIn(effect, rackOf(place)))
                    return refused("This effect is only for Master.");
                Effect& there = effectAt(song, place);
                if (there.index() != effect.index()) {
                    song.effectPresets.value.at(place).reset(); // It was for the other kind.
                    forgetGoalsOf(song, place);
                }
                there = effect;
                return Done{};
            }};
}

Command switchEffectAt(int place, bool isOn)
{
    return {isOn ? "Effect on" : "Effect off", std::nullopt, [place, isOn](Song& song) -> Status {
                if (!isPlaceOfEffect(place))
                    return noSuchEffectPlace();
                return switchTo(isOn, effectAt(song, place));
            }};
}

Command chooseEffectPreset(int place, Effect settings, Identity preset)
{
    return {"Preset", std::nullopt, [place, settings, preset](Song& song) -> Status {
                if (!isPlaceOfEffect(place))
                    return noSuchEffectPlace();
                Effect& effect = effectAt(song, place);
                if (effect.index() != settings.index())
                    return refused("This preset is for another effect.");
                const Effect before = std::exchange(effect, settings);
                if (Sidechain* sidechain = sidechainOf(effect))
                    *sidechain = *sidechainOf(before);
                if (EffectMix* mix = stripMixOf(effect))
                    *mix = *stripMixOf(before);
                song.effectPresets.value.at(place) = preset;
                return switchTo(isSwitchedOn(before), effect);
            }};
}

Command setPumperCurve(int place, std::optional<PumperCurve> curve)
{
    return {"Pumper curve", std::nullopt, [place, curve](Song& song) -> Status {
                if (!isPlaceOfEffect(place))
                    return noSuchEffectPlace();
                auto* pumper = std::get_if<Pumper>(&effectAt(song, place));
                if (pumper == nullptr)
                    return refused("There is no pumper in this place now.");
                if (curve && !curve->isValid())
                    return refused("A pumper curve needs 2 to 8 points in order.");
                pumper->customCurve = curve;
                return Done{};
            }};
}

Command setMasterEffect(int place, Effect effect)
{
    return setEffectAt(placeInRack(Rack::master, place), effect);
}

Command switchMasterEffect(int place, bool isOn)
{
    return switchEffectAt(placeInRack(Rack::master, place), isOn);
}

Command addColumn(int place)
{
    return {"Add pattern", std::nullopt, [place](Song& song) -> Status {
                if (const Status status = insertColumn(song, place, {}); !status)
                    return status;
                for (auto& slot : song.order.at(place).patterns)
                    if (const Status status = putEmptyPattern(song, slot); !status)
                        return status;
                return Done{};
            }};
}

Command copyColumn(int place)
{
    return {"Copy pattern", std::nullopt, [place](Song& song) -> Status {
                if (!isPlace(song, place))
                    return noSuchPosition();
                return copyAndPlay(song, place + 1, copyPlaces(song, place, 1));
            }};
}

Command insertInOrder(int place, Column column)
{
    return {"Add to song", std::nullopt,
        [place, column](Song& song) -> Status { return playAgain(song, place, {column}); }};
}

Command removeFromOrder(int place, int count)
{
    return {"Remove from song", std::nullopt, [=](Song& song) -> Status {
                if (!arePlaces(song, place, count))
                    return noSuchPosition();
                const auto first = song.order.begin() + place;
                song.order.erase(first, first + count);
                return checkSomethingPlays(song);
            }};
}

Command moveInOrder(int fromPlace, int toPlace)
{
    return {"Reorder song", std::nullopt, [=](Song& song) -> Status {
                if (!isPlace(song, fromPlace) || !isPlace(song, toPlace))
                    return noSuchPosition();
                const auto from = song.order.begin() + fromPlace;
                const auto to = song.order.begin() + toPlace;
                if (from < to)
                    std::rotate(from, from + 1, to + 1);
                else
                    std::rotate(to, from, from + 1);
                return Done{};
            }};
}

Command addPatternAfter(OrderSlot slot)
{
    return {"Add pattern", std::nullopt, [slot](Song& song) -> Status {
                if (!isSlot(song, slot))
                    return noSuchPosition();
                return putEmptyPattern(song, at(song, makeRoomAfter(song, slot)));
            }};
}

Command copyPattern(OrderSlot slot)
{
    return {"Copy pattern", std::nullopt, [slot](Song& song) -> Status {
                if (!hasPattern(song, slot))
                    return emptySlot();
                const Pattern original = *song.findPattern(*at(song, slot));
                return putCopy(song, at(song, makeRoomAfter(song, slot)), original);
            }};
}

Command copyPatternTo(OrderSlot from, OrderSlot to, CopyOfPattern kind)
{
    return {"Copy pattern", std::nullopt, [=](Song& song) -> Status {
                if (!hasPattern(song, from))
                    return emptySlot();
                if (to.place == placeCount(song))
                    song.order.emplace_back();
                if (!isSlot(song, to))
                    return noSuchPosition();
                return copyInto(song, from, to, kind);
            }};
}

Command copyPatternBetween(OrderSlot from, OrderSlot to, CopyOfPattern kind)
{
    return {"Copy pattern", std::nullopt, [=](Song& song) -> Status {
                if (!hasPattern(song, from))
                    return emptySlot();
                if (const Status status = insertColumn(song, to.place, {}); !status)
                    return status;
                if (!isSlot(song, to))
                    return noSuchPosition();
                const OrderSlot original{from.place + (to.place <= from.place ? 1 : 0), from.row};
                return copyInto(song, original, to, kind);
            }};
}

Command repeatPattern(OrderSlot slot)
{
    return {"Repeat pattern", std::nullopt, [slot](Song& song) -> Status {
                if (!hasPattern(song, slot))
                    return emptySlot();
                const auto pattern = at(song, slot);
                at(song, makeRoomAfter(song, slot)) = pattern;
                return Done{};
            }};
}

Command addPatternIn(OrderSlot slot)
{
    return {"Add pattern", std::nullopt, [slot](Song& song) -> Status {
                if (!isSlot(song, slot))
                    return noSuchPosition();
                if (at(song, slot))
                    return refused("There is a pattern here already.");
                return putEmptyPattern(song, at(song, slot));
            }};
}

Command removeFromColumn(OrderSlot slot)
{
    return {"Remove from song", std::nullopt, [slot](Song& song) -> Status {
                if (!hasPattern(song, slot))
                    return emptySlot();
                at(song, slot).reset();
                dropEmptyColumns(song);
                return checkSomethingPlays(song);
            }};
}

Command movePattern(OrderSlot from, OrderSlot to)
{
    return {"Move pattern", std::nullopt, [from, to](Song& song) -> Status {
                if (!hasPattern(song, from))
                    return emptySlot();
                const OrderSlot target = landingSlot(song, from, to);
                if (target.place == placeCount(song))
                    song.order.emplace_back();
                if (!isSlot(song, target))
                    return noSuchPosition();
                std::swap(at(song, from), at(song, target));
                dropEmptyColumns(song);
                return Done{};
            }};
}

OrderSlot slotAfterMove(const Song& before, OrderSlot from, OrderSlot to)
{
    if (!hasPattern(before, from) || to.place <= from.place)
        return to;
    const bool columnGoes = isAlone(before, from) && !hasPattern(before, to);
    return {columnGoes ? to.place - 1 : to.place, to.row};
}

Command setInOrder(OrderSlot slot, PatternId pattern)
{
    return {"Choose pattern", std::nullopt, [=](Song& song) -> Status {
                if (!isSlot(song, slot))
                    return noSuchPosition();
                if (pattern < lowestPatternId || pattern > highestPatternId)
                    return refused("Pattern numbers go from 0 to " + std::to_string(mostPatterns - 1) + ".");
                if (!song.findPattern(pattern)) {
                    Pattern blank;
                    blank.id = pattern;
                    song.patterns.insert(std::ranges::upper_bound(song.patterns, pattern, {}, &Pattern::id), blank);
                }
                at(song, slot) = pattern;
                return Done{};
            }};
}

Command removePattern(PatternId pattern)
{
    return {"Remove pattern", std::nullopt, [pattern](Song& song) -> Status {
                if (std::erase_if(song.patterns, [=](const Pattern& other) { return other.id == pattern; }) == 0)
                    return missingPattern();
                for (Column& column : song.order)
                    std::ranges::replace(column.patterns, std::optional(pattern), std::nullopt);
                dropEmptyColumns(song);
                return checkSomethingPlays(song);
            }};
}

CopiedColumns copyPlaces(const Song& song, int place, int count)
{
    CopiedColumns group;
    if (!arePlaces(song, place, count))
        return group;
    group.columns.assign(song.order.begin() + place, song.order.begin() + place + count);
    for (const Pattern& pattern : song.patterns)
        if (std::ranges::any_of(group.columns, [&](const Column& column) { return column.holds(pattern.id); }))
            group.patterns.push_back(pattern);
    return group;
}

Command pasteAsCopies(CopiedColumns group, int place)
{
    return {"Paste copies", std::nullopt, [place, group = std::move(group)](Song& song) -> Status {
                return group.isEmpty() ? emptyGroup() : copyAndPlay(song, place, group);
            }};
}

Command insertGroupInOrder(int place, std::vector<Column> group)
{
    return {"Paste patterns", std::nullopt, [place, group = std::move(group)](Song& song) -> Status {
                return group.empty() ? emptyGroup() : playAgain(song, place, group);
            }};
}

} // namespace iconsequence
