#include "core/edit/OwnStop.h"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

/// A slot of a pattern, wherever that plays.
using PatternSlot = std::pair<PatternId, SlotPosition>;

const Column& columnAt(const Song& song, const PlayPosition& at)
{
    return song.order[static_cast<std::size_t>(at.place.value())];
}

const Slot& slotOn(const Song& song, int track, const PlayPosition& at)
{
    return slotAt(song, columnAt(song, at), {track, at.step});
}

std::optional<PatternSlot> nameOf(const Song& song, int track, const PlayPosition& at)
{
    const auto pattern = columnAt(song, at).at(rowOf(track));
    return pattern ? std::optional(PatternSlot{*pattern, inPattern({track, at.step})}) : std::nullopt;
}

/// The first slot after this one that holds something. It can be the same one again.
std::optional<PlayPosition> nextInUse(const Song& song, int track, const PlayPosition& from, const PlayOptions& options)
{
    auto at = std::optional(from);
    for (std::size_t steps = song.order.size() * stepCount; steps > 0; --steps) {
        at = nextStep(song, *at, options);
        if (!at || !std::holds_alternative<Empty>(slotOn(song, track, *at)))
            return at;
    }
    return std::nullopt;
}

/// Goes back through the song, in the order that it plays now and in that of the whole song.
class WayBack {
public:
    WayBack(const Song& songNow, const PlayOptions& options) : song(songNow), placesBefore(song.order.size())
    {
        for (int place = 0; place < static_cast<int>(song.order.size()); ++place)
            for (const PlayOptions& each : {options, PlayOptions{}})
                if (const auto next = nextPlayableAfter(song, place, each); next && canPlay(song, {place, 0}))
                    placesBefore[static_cast<std::size_t>(next->place.value())].insert(place);
    }

    /// Adds the notes to which a stop here belongs.
    void collectNotes(int track, const PlayPosition& stop, std::vector<PatternSlot>& notes) const
    {
        std::set<std::pair<int, int>> seen;
        std::vector<PlayPosition> toLookBehind{stop};
        while (!toLookBehind.empty()) {
            const PlayPosition at = toLookBehind.back();
            toLookBehind.pop_back();
            for (const PlayPosition& before : stepsBefore(at)) {
                if (!seen.emplace(before.place.value(), before.step).second)
                    continue;
                const Slot& slot = slotOn(song, track, before);
                if (std::holds_alternative<Empty>(slot))
                    toLookBehind.push_back(before);
                else if (std::holds_alternative<Note>(slot))
                    notes.push_back(nameOf(song, track, before).value());
            }
        }
    }

private:
    std::vector<PlayPosition> stepsBefore(const PlayPosition& at) const
    {
        if (at.step > 0)
            return {{at.place, at.step - 1}};
        std::vector<PlayPosition> lastSteps;
        for (const int place : placesBefore[static_cast<std::size_t>(at.place.value())])
            lastSteps.push_back({place, playedStepCount(song, song.order[static_cast<std::size_t>(place)]) - 1});
        return lastSteps;
    }

    const Song& song;
    std::vector<std::set<int>> placesBefore; ///< For each place, those from which the song goes on to it.
};

} // namespace

std::optional<PlayPosition> ownStopOf(
    const Song& song, int track, const PlayPosition& note, const PlayOptions& options)
{
    const auto stop = nextInUse(song, track, note, options);
    if (!stop || !std::holds_alternative<Stop>(slotOn(song, track, *stop)))
        return std::nullopt;

    const auto stopName = nameOf(song, track, *stop).value();
    const WayBack wayBack(song, options);
    std::vector<PatternSlot> notes;
    for (int place = 0; place < static_cast<int>(song.order.size()); ++place)
        for (int row = 0; row < rowCount; ++row) {
            const PlayPosition at{place, stop->step};
            const int trackThere = row * tracksInPattern + track % tracksInPattern;
            if (canPlay(song, at) && nameOf(song, trackThere, at) == stopName)
                wayBack.collectNotes(trackThere, at, notes);
        }
    const auto noteName = nameOf(song, track, note);
    const bool isOfThisNoteOnly = std::ranges::all_of(notes, [&](const auto& name) { return name == noteName; });
    return isOfThisNoteOnly ? stop : std::nullopt;
}

} // namespace iconsequence
