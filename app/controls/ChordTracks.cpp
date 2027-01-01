#include "ChordTracks.h"

#include <algorithm>

namespace iconsequence {

static_assert(trackCount % ChordTracks::count == 0);

std::optional<int> ChordTracks::trackFor(std::optional<Pitch> pitch, int cursorTrack, Press slidFrom,
                                         const std::function<bool(int track)>& isReserved) const
{
    const auto isSame = [&](const auto& key) { return key.first != slidFrom && key.second.pitch == pitch; };
    if (const auto same = std::ranges::find_if(tracks, isSame); same != tracks.end())
        return same->second.track;
    const int from = trackOf(slidFrom).value_or(cursorTrack);
    for (const bool canTakeOver : {false, true})
        for (int next = 0; next < count; ++next) {
            const int track = after(from, next);
            const auto isInTheWay = [&](const auto& key) {
                const auto& [press, its] = key;
                return its.track == track && press != slidFrom && !(canTakeOver && its.isLeaving);
            };
            if (!(isReserved && isReserved(track)) && std::ranges::none_of(tracks, isInTheWay))
                return track;
        }
    return std::nullopt;
}

void ChordTracks::hold(Press press, Pitch pitch, int track)
{
    std::erase_if(tracks, [track](const auto& key) { return key.second.isLeaving && key.second.track == track; });
    tracks.insert_or_assign(press, HeldTrack{pitch, track});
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
