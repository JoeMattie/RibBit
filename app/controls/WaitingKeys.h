#pragma once

#include "HeldNotes.h"

#include <functional>
#include <optional>
#include <vector>

namespace iconsequence {

/// Tells a melody that is played without gaps from a chord, by when its keys go down and up. This is the only place
/// that decides it.
///
/// A key that comes while others are held can be one more note of their chord, or the next note of a melody. That shows
/// when one of the others goes up, or when none does for a while. Until then, the key waits here. The same goes for
/// several keys that come together, as the next chord.
class WaitingKeys {
public:
    using Time = LiveEngine::Clock::time_point;

    /// Keys that come at most so long after each other belong together.
    static constexpr std::chrono::milliseconds longestBetweenKeys{50};
    /// The next note comes at most so long before the one that it follows goes up.
    static constexpr std::chrono::milliseconds longestOverlap{100};

    struct Key {
        Press press;
        Note note;
        bool hasTrack = true; ///< False when others held all tracks, so that it could not sound yet.
        bool isDown = true;
    };
    using Keys = std::vector<Key>;

    /// What waiting keys have turned out to be, in the order in which they came.
    struct Answer {
        Keys sameChord; ///< They belong to the keys that were held when they came.
        Keys next;      ///< They are the next note or chord. The keys before them do not belong to it.
    };

    /// A key comes. Returns whether it has to wait. If not, it belongs to the keys that are held, or is the first.
    /// With `firstWaits`, that one waits as well, until no other key can come together with it.
    bool press(const Key&, Time, bool areOthersHeld, bool firstWaits = false);
    /// Whether a key that comes at this time belongs together with the last one.
    bool isTogetherWithLast(Time) const;
    /// A key that a finger reaches by sliding is a press for the times, but it never waits.
    void pressTime(Time);
    /// One of these keys goes up, or one that they wait for.
    Answer letGo(Press, Time);
    /// Takes out a key that waits, so that a refused finger can slide without deciding the others.
    std::optional<Key> take(Press);
    /// A key comes that cannot belong to the held keys. Those that it comes together with go along with it.
    Answer takeAllBefore(Time nextKey);
    /// Takes out those that have waited long enough. They belong to the keys that were held when they came.
    Keys takeSettled(Time now);
    Keys takeAll();
    /// For a recording, where each held key has a place of its own until it goes up. Notes that one of these keys is
    /// up, and decides nothing.
    void lift(Press);
    /// Takes out the first of them and those that it came together with, once they can wait for nothing more: no older
    /// key is held, none of their own is down, or they have waited long enough. Empty before that.
    Keys takeFirst(Time now, bool areOlderHeld);
    /// Asks for a track for each key that has none.
    void giveTracks(const std::function<bool(const Key&)>& give);

    bool contains(Press) const;
    /// The one that came first, or Press::none.
    Press oldest() const { return waiting.empty() ? Press::none : waiting.front().key.press; }
    /// Whether this key still waits and has no track yet.
    bool waitsWithoutTrack(Press) const;
    /// The first one that waits with this pitch and is still down, or Press::none.
    Press keyWith(Pitch) const;
    bool isEmpty() const { return waiting.empty(); }
    /// Those that have a track, each pitch once.
    std::vector<Pitch> pitches() const;
    /// Whether a key of each of these pitches is still down.
    bool isWholeHeld() const;

private:
    struct WaitingKey {
        Key key;
        Time cameAt;
        bool isFirstOfGroup; // The others of the group came together with it.
        bool followsOthers;  // They were held when it came.
    };
    using Place = std::vector<WaitingKey>::iterator;

    Place endOfGroup(Place inGroup);
    bool isSettled(Place group, Time now);
    Keys takeUntil(Place end);

    std::vector<WaitingKey> waiting; // From the oldest on.
    std::optional<Time> lastPress;
};

} // namespace iconsequence
