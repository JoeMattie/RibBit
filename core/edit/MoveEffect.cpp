#include "core/edit/MoveEffect.h"

#include "core/edit/EffectGoalCommands.h"
#include "core/edit/NewPattern.h"
#include "core/edit/Refused.h"
#include "core/edit/RenamedChanges.h"
#include "core/model/Racks.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

/// Two places of which each gets what the other has, also when one of them is empty.
struct Exchange {
    int one;
    int other;

    /// Only FX 1 to 8 have amounts and goals.
    bool isInsideTracks() const { return rackOf(one) == Rack::tracks && rackOf(other) == Rack::tracks; }

    /// Empty for every place but the two.
    std::optional<int> partnerOf(std::optional<int> place) const
    {
        return place == one ? std::optional(other) : place == other ? std::optional(one) : std::nullopt;
    }
};

/// What the control is called after the exchange. Empty when it belongs to neither place.
std::optional<ControlName> nameAfter(ControlName name, const Exchange& exchange)
{
    if (const auto place = exchange.partnerOf(name.placeOfEffect()))
        return ControlName::ofEffect(*place, name.kind, name.setting);
    using Owner = ControlName::Owner;
    const bool isOfTrack = name.owner == Owner::track || name.owner == Owner::ownTrack;
    const auto send = isOfTrack && exchange.isInsideTracks() ? placeOfSend(name.setting) : std::nullopt;
    const auto place = exchange.partnerOf(send);
    if (!place)
        return std::nullopt;
    name.setting = nameOfSend(*place);
    return name;
}

/// The same for a pattern that stands in this row. Every other control keeps its name.
ControlName nameAfter(const ControlName& name, const Exchange& exchange, int row, bool writesOwnNames)
{
    const auto after = nameAfter(name.inRow(row), exchange);
    if (!after)
        return name;
    const bool comesToThisRow = name.ownOf(row) == name;
    return name.isOwn() || (writesOwnNames && comesToThisRow) ? after->ownOf(row) : *after;
}

template <typename Rename>
Automation withNames(Automation automation, Rename rename)
{
    for (auto& [position, note] : automation)
        note.changes = renamed(note.changes, rename);
    return automation;
}

std::vector<int> rowsWith(const Song& song, PatternId id)
{
    std::vector<int> rows;
    for (int row = 0; row < rowCount; ++row)
        if (std::ranges::any_of(song.order, [&](const Column& column) { return column.at(row) == id; }))
            rows.push_back(row);
    return rows;
}

/// Gives the pattern these automation notes, but only in this row.
Status giveCopy(Song& song, PatternId id, int row, Automation automation)
{
    Pattern copy = *song.findPattern(id);
    copy.automation = std::move(automation);
    std::optional<PatternId> slot;
    if (const Status status = putCopy(song, slot, std::move(copy)); !status)
        return status;
    for (Column& column : song.order)
        if (column.at(row) == id)
            column.at(row) = slot;
    return Done{};
}

Status exchangeNames(Song& song, PatternId id, const Exchange& exchange)
{
    const Automation before = song.findPattern(id)->automation;
    const Automation inOtherRows =
        withNames(before, [&](const ControlName& name) { return nameAfter(name, exchange).value_or(name); });
    const std::vector<int> rows = rowsWith(song, id);
    const bool writesOwnNames = song.trackLock && rows.size() == 1; // As AutomationCommands.cpp does.
    std::vector<Automation> inRows;
    for (const int row : rows)
        inRows.push_back(withNames(
            before, [&](const ControlName& name) { return nameAfter(name, exchange, row, writesOwnNames); }));

    const bool isInOtherRows = rows.empty() || std::ranges::count(inRows, inOtherRows) > 0;
    const Automation& kept = isInOtherRows ? inOtherRows : inRows.front();
    song.findPattern(id)->automation = kept;
    for (std::size_t index = 0; index < rows.size(); ++index)
        if (inRows[index] != kept)
            if (const Status status = giveCopy(song, id, rows[index], inRows[index]); !status)
                return status;
    return Done{};
}

Status exchangeNames(Song& song, const Exchange& exchange)
{
    std::vector<PatternId> withAutomation; // The copies come in between, and have the right names already.
    for (const Pattern& pattern : song.patterns)
        if (!pattern.automation.empty())
            withAutomation.push_back(pattern.id);
    for (const PatternId id : withAutomation)
        if (const Status status = exchangeNames(song, id, exchange); !status)
            return status;
    return Done{};
}

void exchangeGoals(Song& song, const Exchange& exchange)
{
    std::swap(song.effectGoals.at(exchange.one), song.effectGoals.at(exchange.other));
    std::swap(song.effectsTurnedAround.at(exchange.one), song.effectsTurnedAround.at(exchange.other));
    for (EffectGoal& goal : song.effectGoals)
        if (const auto place = exchange.partnerOf(placeOf(goal)))
            goal = ToEffect{*place};
}

void exchangeEffects(Song& song, const Exchange& exchange)
{
    const auto [one, other] = exchange;
    std::swap(effectAt(song, one), effectAt(song, other));
    std::swap(song.effectPresets.value.at(one), song.effectPresets.value.at(other));
    std::swap(song.effectIdentities.value.at(one), song.effectIdentities.value.at(other));
    if (!exchange.isInsideTracks()) {
        forgetGoalsOf(song, one);
        forgetGoalsOf(song, other);
        for (const int place : {one, other})
            if (rackOf(place) == Rack::tracks)
                if (EffectMix* mix = stripMixOf(effectAt(song, place)))
                    *mix = EffectMix{EffectMix::highest};
        return;
    }
    exchangeGoals(song, exchange);
    for (TrackSettings& track : song.tracks)
        std::swap(track.sends.at(one), track.sends.at(other));
}

} // namespace

Status checkEffectMove(const Song& song, int from, int to)
{
    if (!isPlaceOfEffect(from) || !isPlaceOfEffect(to))
        return refused("There is no such place for an effect.");
    if (std::holds_alternative<NoEffect>(effectAt(song, from)))
        return refused("There is no effect in this place.");
    if (!canStandIn(effectAt(song, from), rackOf(to)) || !canStandIn(effectAt(song, to), rackOf(from)))
        return refused("A Maximizer cannot stand in FX 1 to FX 8.");
    return Done{};
}

Command moveEffect(int from, int to)
{
    return {"Move effect", std::nullopt, [from, to](Song& song) -> Status {
                if (const Status status = checkEffectMove(song, from, to); !status || from == to)
                    return status;
                const Exchange exchange{from, to};
                exchangeEffects(song, exchange);
                return exchangeNames(song, exchange);
            }};
}

} // namespace iconsequence
