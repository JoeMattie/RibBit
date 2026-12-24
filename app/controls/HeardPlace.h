#pragma once

#include "core/model/Song.h"
#include "synth/engine/LiveEngine.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

/// Empty when the order has no such place.
std::optional<Identity> identityAt(const std::vector<SongPlace>& order, std::optional<int> place);

/// The place in the playing order that is heard. It stays the same place when an edit gives it another number.
///
/// What is heard is a moment old, so after an edit the place still comes in under its old number for a while.
/// Another place can play the same pattern and have that number by then. The two are told apart by the commands that
/// the playhead shows, because a command never comes before the edits that were made before it.
class HeardPlace {
public:
    HeardPlace() = default; ///< Nothing is heard yet.
    HeardPlace(const PlayPosition& heard, const std::vector<SongPlace>& order);

    /// Call it after every edit of the playing order, and then send the engine any command. Until that one shows,
    /// the place may come in under its old number.
    void moveTo(const std::vector<SongPlace>& order, std::uint64_t commandsSent);

    /// Whether this is still the same place.
    bool isStillAt(const Playhead& heard) const;

    /// Whether an edit has taken the place out of the order, while it plays on to its end.
    bool isGone() const;

    /// Whether the place has this pattern and number after the last edit.
    bool isNowAt(const PlayPosition&) const;

    /// What is heard, with the number that the place has after the last edit. Another place stays as it is.
    PlayPosition withNumberNow(const Playhead& heard) const;

private:
    struct Number {
        std::optional<int> index;
        std::uint64_t command = 0; // A playhead that shows this one has no older number.
    };

    PatternId pattern{};
    std::optional<Identity> identity; // Empty when the order did not have it.
    std::vector<Number> numbers;      // The one it was first heard under, then what each edit has made of it.
};

} // namespace iconsequence
