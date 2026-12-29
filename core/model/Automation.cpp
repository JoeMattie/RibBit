#include "core/model/Automation.h"

#include "core/model/Effects.h"
#include "core/model/Pattern.h"
#include "core/model/Racks.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>

namespace iconsequence {

namespace {

using Owner = ControlName::Owner;

struct OwnerWord {
    Owner owner;
    std::string_view start;
    int highest; ///< 0 when there is only one, without a number.
};

/// "master." comes after "master.effect.", which starts with it.
constexpr std::array<OwnerWord, 9> ownerWords{{
    {Owner::instrument, "instrument.", InstrumentNumber::highest},
    {Owner::track, "track.", trackCount},
    {Owner::masterEffect, "master.effect.", chainPlaceCount},
    {Owner::master, "master.", 0},
    {Owner::ownInstrument, "own_instrument.", tracksInPattern},
    {Owner::ownTrack, "own_track.", tracksInPattern},
    {Owner::effect, "effect.", effectPlaceCount},
    {Owner::trackGroup, "group.", rowCount},
    {Owner::ownTrackGroup, "own_group.", 0},
}};

/// The first two make other notes, and the last one only keeps older chords as they were.
constexpr std::array<std::string_view, 3> settingsWithoutName{"chord", "roll", "wave_start"};

constexpr std::string_view oscillatorStart = "oscillator.";

/// Takes a number and the dot behind it away from the start of the text.
std::optional<int> takeNumber(std::string_view& text, int lowest, int highest)
{
    int number = 0;
    const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), number);
    const std::string_view rest = text.substr(static_cast<std::size_t>(end - text.data()));
    if (problem != std::errc{} || number < lowest || number > highest || !rest.starts_with('.'))
        return std::nullopt;
    text = rest.substr(1);
    return number;
}

/// Such as "a..b" or nothing at all.
bool hasEmptyPart(std::string_view text)
{
    return text.empty() || text.starts_with('.') || text.ends_with('.') || text.find("..") != std::string_view::npos;
}

} // namespace

std::optional<ControlName> ControlName::from(std::string_view text)
{
    const auto word = std::ranges::find_if(ownerWords, [&](const auto& each) { return text.starts_with(each.start); });
    if (word == ownerWords.end())
        return std::nullopt;
    std::string_view rest = text.substr(word->start.size());
    ControlName name{.owner = word->owner};
    if (word->highest > 0) {
        const auto number = takeNumber(rest, 1, word->highest);
        if (!number)
            return std::nullopt;
        name.number = *number;
    }
    const bool isOfInstrument = name.owner == Owner::instrument || name.owner == Owner::ownInstrument;
    if (isOfInstrument && rest.starts_with(oscillatorStart)) {
        rest.remove_prefix(oscillatorStart.size());
        const auto oscillator = takeNumber(rest, 2, static_cast<int>(mostOscillators));
        if (!oscillator)
            return std::nullopt;
        name.oscillator = *oscillator;
    }
    if (name.isOfEffect()) {
        const std::size_t dot = rest.find('.');
        if (dot == 0 || dot == std::string_view::npos)
            return std::nullopt;
        name.kind = rest.substr(0, dot);
        rest.remove_prefix(dot + 1);
    }
    const bool canHaveParts = name.isOfEffect(); // As a band of an EQ.
    if (hasEmptyPart(rest) || (!canHaveParts && rest.find('.') != std::string_view::npos))
        return std::nullopt;
    name.setting = rest;
    if (isOfInstrument && std::ranges::count(settingsWithoutName, rest) > 0)
        return std::nullopt;
    return name.text() == text ? std::optional(name) : std::nullopt; // Such as track.03.volume.
}

std::string ControlName::text() const
{
    const OwnerWord& word = *std::ranges::find(ownerWords, owner, &OwnerWord::owner);
    std::string start(word.start);
    if (word.highest > 0)
        start += std::to_string(number) + '.';
    if (oscillator > 1)
        start += std::string(oscillatorStart) + std::to_string(oscillator) + '.';
    if (isOfEffect())
        start += kind + '.';
    return start + setting;
}

ControlName ControlName::ofEffect(int place, std::string_view kind, std::string_view setting)
{
    return {.owner = rackOf(place) == Rack::master ? Owner::masterEffect : Owner::effect,
        .number = numberInRack(place),
        .setting = std::string(setting),
        .kind = std::string(kind)};
}

std::optional<int> ControlName::placeOfEffect() const
{
    if (!isOfEffect())
        return std::nullopt;
    return firstPlaceOf(owner == Owner::masterEffect ? Rack::master : Rack::tracks) + number - 1;
}

ControlName ControlName::inRow(int row) const
{
    if (!isOwn())
        return *this;
    if (owner == Owner::ownTrackGroup)
        return {.owner = Owner::trackGroup, .number = row + 1, .setting = setting};
    // In Instrument Track Lock Mode, an instrument has the number of its track.
    return {owner == Owner::ownInstrument ? Owner::instrument : Owner::track, row * tracksInPattern + number, setting,
            oscillator};
}

ControlName ControlName::ownOf(int row) const
{
    if (owner == Owner::trackGroup && number == row + 1)
        return {.owner = Owner::ownTrackGroup, .setting = setting};
    const int inPattern = number - row * tracksInPattern;
    if ((owner != Owner::instrument && owner != Owner::track) || inPattern < 1 || inPattern > tracksInPattern)
        return *this;
    return {owner == Owner::instrument ? Owner::ownInstrument : Owner::ownTrack, inPattern, setting, oscillator};
}

bool ControlName::isOwn() const
{
    return owner == Owner::ownInstrument || owner == Owner::ownTrack || owner == Owner::ownTrackGroup;
}

std::string nameOfSend(int place)
{
    return "send_" + std::to_string(place + 1);
}

std::optional<int> placeOfSend(std::string_view setting)
{
    for (int place = 0; place < effectPlaceCount; ++place)
        if (setting == nameOfSend(place))
            return place;
    return std::nullopt;
}

} // namespace iconsequence
