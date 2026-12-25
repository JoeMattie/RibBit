#pragma once

#include "core/model/Song.h"
#include "tests/timing/ReferencePlayer.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence::reference {

/// Plays a song whose playing order changes on the way, by the rules in docs/spec/feature-spec.md under
/// "What plays next", "Playing" and "Jumping by tapping the grid". It works in whole numbers, like Player.
///
/// It takes the identities of places and patterns from the song, but follows them in its own way.
class ArrangementPlayer {
public:
    enum class State { stopped, playing, songEnded, nothingToPlay };

    explicit ArrangementPlayer(int sampleRate) : unitsPerTick(std::int64_t{sampleRate} * 60) {}

    // `seen` is the song on the screen when somebody did this. Call render() after each one, with no frames
    // if need be. It may get a later song. A place that is gone by then is refused. Otherwise it does not matter
    // which patterns the place has by then.
    void play(const Song& seen, int place, int step);
    void jumpToStep(const Song& seen, int place, int step);
    void jumpToBox(const Song& seen, int place);
    void stop();
    void loopNothing() { loops = false; }
    void loopPlace();
    void loopGroup(const Song& seen, int first, int last);
    /// A group loses a place with the edit that deletes it, and does not get it back with undo. So call this
    /// for every edit when several come between two calls of render(). When all places are gone, undo still
    /// saves the group until render() has seen that.
    void followGroup(const Song& edited);
    bool hasGroup() const { return group && !groupIsGone; }
    void setRepeats(bool repeats) { repeatsSong = repeats; }
    /// The sound device changes: nothing sounds any more, and the step that played starts again.
    void carryOnAt(int sampleRate);

    /// With no frames, it only carries out what was asked before.
    void render(const Song& song, int frameCount, std::vector<Expected>& events);

    State state() const { return now; }
    int step() const { return currentStep; }
    /// Empty while the place that plays is not in the song.
    std::optional<int> place(const Song& song) const;
    /// True once after a jump or a start that could not happen.
    bool takeRefusal();

private:
    using Order = std::vector<Identity>;

    /// A place in the playing order. When it is deleted, the next one that is left stands in for it.
    struct Place {
        Identity own;
        Order seenIn;
        std::optional<Identity> standIn = {};
        bool isPastTheEnd = false;

        bool isGone() const { return standIn || isPastTheEnd; }
    };
    /// Reaches from the first to the last of its places that are left, with all that is between them.
    struct Group {
        int first;
        int last;
        Order seenIn;
    };
    struct Jump {
        Place place;
        std::optional<int> step; ///< Empty for a tap on a box.
        bool isNew = true;
        bool isLost = false; ///< What is gone when the first block comes stays refused, also after undo.
    };

    /// Plays on from the step that is playing.
    void renderOn(const Song& song, int frameCount, std::vector<Expected>& events);
    static Place placeIn(const Song& seen, int index);
    static void follow(Place& place, const Order& order);
    static void follow(Group& places, const Order& order);
    void followEdits(const Song& song);
    /// Each row keeps the pattern it began with, as the song last had it. Only a row without one takes up what comes
    /// into its slot, but not a pattern that was moved there from another row and still plays in that one. A row is
    /// without one again when the writing that its pattern came with is undone and the column is still there.
    void followPatterns(const Song& song);
    Tracks playingTracks() const;
    /// The place to look from first. After the last one when nothing stands in for it.
    int indexToLookFrom(const Place& place, const Song& song) const;
    std::vector<int> playingOrder(const Song& song, int place) const;
    bool startAtNextPlayable(const Song& song, int from);
    void startAt(const Song& song, int place, int step);
    /// False when nothing changes.
    bool begin(const Song& song);
    bool canHappen(const Jump& wanted, const Song& song) const;
    void carryOut(const Jump& wanted, const Song& song);
    void endStep(const Song& song);
    void end(const Song& song);
    void playStep(std::vector<Expected>& events) const;
    void letGoOfEveryTrack(std::vector<Expected>& events) const;

    std::int64_t unitsPerTick;
    State now = State::stopped;
    bool loops = false;
    bool repeatsSong = true;
    std::optional<Group> group;
    bool groupIsGone = false; ///< Then `group` is what it was before.
    bool letGoDue = false;
    bool startsStepAgain = false;
    bool refusedJump = false;
    bool refusedStart = false;
    std::optional<Jump> start;
    std::optional<Jump> jump;

    std::array<std::optional<Pattern>, rowCount> playing;
    Place playingPlace;
    int currentStep = 0;

    std::int64_t frame = 0;
    std::int64_t music = 0;
    std::int64_t patternStart = 0;
};

} // namespace iconsequence::reference
