#include "ArpKeys.h"

#include <algorithm>

namespace iconsequence {

namespace {

/// What is beyond the five lowest is left out.
ArpPitches chordAbove(Pitch from, const std::vector<Pitch>& fromLowest)
{
    ArpPitches chord;
    for (std::size_t place = 0; place < std::min(fromLowest.size(), ArpPitches::count); ++place)
        chord.set(place, fromLowest[place].value() - from.value());
    return chord;
}

} // namespace

Note noteOfKeys(Note note, std::vector<Pitch> keys)
{
    std::ranges::sort(keys, {}, &Pitch::value);
    keys.erase(std::ranges::unique(keys).begin(), keys.end());
    note.pitch = keys.front();
    note.arp = keys.size() > 1 ? std::optional(chordAbove(note.pitch, keys)) : std::nullopt;
    return note;
}

void ArpKeys::add(Press press, const Note& note, bool isDown)
{
    if (isEmpty())
        first = note;
    keys.insert_or_assign(press, Key{note.pitch, isDown});
}

void ArpKeys::takeOut(Press press)
{
    const auto its = keys.extract(press);
    if (its.empty())
        return;
    const auto isSame = [&](const auto& one) { return one.second.pitch == its.mapped().pitch; };
    if (std::ranges::none_of(keys, [&](const auto& one) { return one.second.isDown && isSame(one); }))
        std::erase_if(keys, isSame);
}

void ArpKeys::letGo(Press press)
{
    if (const auto its = keys.find(press); its != keys.end())
        its->second.isDown = false;
}

std::vector<Press> ArpKeys::presses() const
{
    std::vector<Press> down;
    for (const auto& [press, key] : keys)
        if (key.isDown)
            down.push_back(press);
    return down;
}

std::vector<Pitch> ArpKeys::pitches() const
{
    std::vector<Pitch> all;
    for (const auto& [press, key] : keys)
        all.push_back(key.pitch);
    std::ranges::sort(all, {}, &Pitch::value);
    all.erase(std::ranges::unique(all).begin(), all.end());
    return all;
}

Note ArpKeys::sounding() const
{
    Note note = first;
    if (const auto all = pitches(); all != std::vector{first.pitch})
        note.arp = chordAbove(first.pitch, all);
    return note;
}

} // namespace iconsequence
