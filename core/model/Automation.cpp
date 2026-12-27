#include "core/model/Automation.h"

#include "core/model/Pattern.h"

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

constexpr std::array<OwnerWord, 5> ownerWords{{
    {Owner::instrument, "instrument.", InstrumentNumber::highest},
    {Owner::track, "track.", trackCount},
    {Owner::master, "master.", 0},
    {Owner::ownInstrument, "own_instrument.", tracksInPattern},
    {Owner::ownTrack, "own_track.", tracksInPattern},
}};

} // namespace

std::optional<ControlName> ControlName::from(std::string_view text)
{
    const auto starts = [&](const OwnerWord& word) { return text.starts_with(word.start); };
    const auto word = std::ranges::find_if(ownerWords, starts);
    if (word == ownerWords.end())
        return std::nullopt;
    std::string_view rest = text.substr(word->start.size());
    ControlName name{.owner = word->owner};
    if (word->highest > 0) {
        const auto [end, problem] = std::from_chars(rest.data(), rest.data() + rest.size(), name.number);
        rest.remove_prefix(static_cast<std::size_t>(end - rest.data()));
        if (problem != std::errc{} || name.number < 1 || name.number > word->highest || !rest.starts_with('.'))
            return std::nullopt;
        rest.remove_prefix(1);
    }
    if (rest.empty() || rest.find('.') != std::string_view::npos)
        return std::nullopt;
    name.setting = rest;
    return name.text() == text ? std::optional(name) : std::nullopt; // Such as track.03.volume.
}

std::string ControlName::text() const
{
    const OwnerWord& word = *std::ranges::find(ownerWords, owner, &OwnerWord::owner);
    return std::string(word.start) + (word.highest > 0 ? std::to_string(number) + '.' : "") + setting;
}

ControlName ControlName::inRow(int row) const
{
    if (owner != Owner::ownInstrument && owner != Owner::ownTrack)
        return *this;
    // In Instrument Track Lock Mode, an instrument has the number of its track.
    return {owner == Owner::ownInstrument ? Owner::instrument : Owner::track, row * tracksInPattern + number, setting};
}

ControlName ControlName::ownOf(int row) const
{
    const int inPattern = number - row * tracksInPattern;
    if ((owner != Owner::instrument && owner != Owner::track) || inPattern < 1 || inPattern > tracksInPattern)
        return *this;
    return {owner == Owner::instrument ? Owner::ownInstrument : Owner::ownTrack, inPattern, setting};
}

} // namespace iconsequence
