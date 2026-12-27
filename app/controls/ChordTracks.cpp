#include "ChordTracks.h"

#include <algorithm>

namespace iconsequence {

static_assert(trackCount % ChordTracks::count == 0);

std::optional<int> ChordTracks::trackFor(int cursorTrack, Press slidFrom) const
{
    return firstFree(trackOf(slidFrom).value_or(cursorTrack), slidFrom, [](int) { return false; });
}

std::optional<int> ChordTracks::firstFree(int from, Press slidFrom,
                                          const std::function<bool(int track)>& isReserved) const
{
    for (const bool canTakeOver : {false, true})
        for (int next = 0; next < count; ++next) {
            const int track = after(from, next);
            const auto isInTheWay = [&](const auto& key) {
                const auto& [press, its] = key;
                return its.track == track && press != slidFrom && !(canTakeOver && its.isLeaving);
            };
            if (!isReserved(track) && std::ranges::none_of(tracks, isInTheWay))
                return track;
        }
    return std::nullopt;
}

void ChordTracks::hold(Press press, int track)
{
    tracks.insert_or_assign(press, HeldTrack{track});
}

bool ChordTracks::letGo(Press press)
{
    const auto key = tracks.extract(press);
    return !key.empty() && !key.mapped().isLeaving;
}

void ChordTracks::othersLeave(const std::function<bool(Press)>& stays)
{
    for (auto& [press, its] : tracks)
        if (!stays(press))
            its.isLeaving = true;
}

std::optional<int> ChordTracks::trackOf(Press press) const
{
    const auto found = tracks.find(press);
    return found != tracks.end() ? std::optional(found->second.track) : std::nullopt;
}

} // namespace iconsequence
