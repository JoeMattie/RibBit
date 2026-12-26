#include "ChordTracks.h"

#include <algorithm>

namespace iconsequence {

static_assert(trackCount % ChordTracks::count == 0);

std::optional<int> ChordTracks::trackFor(int cursorTrack, Press slidFrom) const
{
    const auto before = tracks.find(slidFrom);
    const int wanted = before == tracks.end() ? cursorTrack : before->second;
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

bool ChordTracks::holds(int track, Press except) const
{
    return std::ranges::any_of(tracks, [&](const auto& key) { return key.first != except && key.second == track; });
}

} // namespace iconsequence
