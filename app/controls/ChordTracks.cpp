#include "ChordTracks.h"

#include <algorithm>

namespace iconsequence {

static_assert(trackCount % ChordTracks::count == 0);

std::optional<int> ChordTracks::trackFor(int cursorTrack, Press slidFrom) const
{
    const int wanted = trackOf(slidFrom).value_or(cursorTrack);
    for (int next = 0; next < count; ++next) {
        const int track = after(wanted, next);
        const auto isHeldHere = [&](const auto& key) { return key.first != slidFrom && key.second == track; };
        if (std::ranges::none_of(tracks, isHeldHere))
            return track;
    }
    return std::nullopt;
}

void ChordTracks::hold(Press press, int track)
{
    tracks.insert_or_assign(press, track);
}

void ChordTracks::letGo(Press press)
{
    tracks.erase(press);
}

std::optional<int> ChordTracks::trackOf(Press press) const
{
    const auto found = tracks.find(press);
    return found == tracks.end() ? std::nullopt : std::optional(found->second);
}

bool ChordTracks::holds(int track, Press except) const
{
    return std::ranges::any_of(tracks, [&](const auto& key) { return key.first != except && key.second == track; });
}

} // namespace iconsequence
