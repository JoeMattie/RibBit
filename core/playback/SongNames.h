#pragma once

#include "core/model/Song.h"
#include "core/playback/PlayOrder.h"

#include <optional>
#include <vector>

namespace iconsequence {

// Numbers in the playing order shift with every edit, and a pattern's number may be used again. So
// whatever the person chose on screen travels by name. An edit in between can move it, but it can never
// make it mean something else: what is still in the song is found, and what is gone is not.

/// A step as it was seen: the place, the pattern that stood there, and the step.
struct StepName {
    std::optional<Identity> place; ///< Empty for a pattern on its own, outside the playing order.
    Identity pattern;
    int step = 0;
};

/// The two ends of a group.
struct GroupName {
    Identity first;
    Identity last;

    friend bool operator==(const GroupName&, const GroupName&) = default;
};

// Names are given in the song that was seen. What is not in it gets a name that is never found.
StepName nameStep(const Song& seen, const PlayPosition& position);
Identity namePlace(const Song& seen, int orderIndex);
GroupName nameGroup(const Song& seen, const PlaceRange& group);

// And looked up in the song of the moment. These are safe on the sound thread.
std::optional<PlayPosition> findStep(const Song& song, const StepName& name);
std::optional<int> findPlace(const std::vector<SongPlace>& order, Identity place);

/// With one end gone, the other one alone. Empty when both are.
std::optional<PlaceRange> findGroup(const Song& song, const GroupName& name);

} // namespace iconsequence
