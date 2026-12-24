#pragma once

#include "core/model/Song.h"
#include "tests/timing/ReferencePlayer.h"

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

    // `seen` is the song on the screen when somebody did this. The next render() may get a later one.
    void play(const Song& seen, int place, int step);
    void jumpToStep(const Song& seen, int place, int step);
    void jumpToBox(const Song& seen, int place);
    void stop();
    void loopNothing() { loops = false; }
    void loopPlace();
    void loopGroup(const Song& seen, int first, int last);
    void setRepeats(bool repeats) { repeatsSong = repeats; }
    /// The sound device changes: nothing sounds any more, and the step that played starts again.
    void carryOnAt(int sampleRate);

    /// With no frames, it only carries out what was asked before.
    void render(const Song& song, int frameCount, std::vector<Expected>& events);

    State state() const { return now; }
    int step() const { return currentStep; }
    /// The number of the pattern that plays. 0 while it is not in the song.
    PatternId pattern(const Song& song) const;
    /// Empty while the place that plays is not in the song.
    std::optional<int> place(const Song& song) const;
    bool takeRefusedJump();

private:
    using Order = std::vector<Identity>;

    /// A place in the playing order. When it is deleted, the next one that is left stands in for it.
    struct Place {
        Identity own;
        Order seenIn;
        std::optional<Identity> standIn = {};
        bool isPastTheEnd = false;
    };
    /// Reaches from the first to the last of its places that are left, with all that is between them.
    struct Group {
        int first;
        int last;
        Order seenIn;
    };
    struct Jump {
        Place place;
        Identity pattern;
        std::optional<int> step; ///< Empty for a tap on a box.
    };

    /// Plays on from the step that is playing.
    void renderOn(const Song& song, int frameCount, std::vector<Expected>& events);
    static Place placeIn(const Song& seen, int index);
    static void follow(Place& place, const Order& order);
    static void follow(Group& places, const Order& order);
    void followEdits(const Song& song);
    /// The place to look from first. After the last one when nothing stands in for it.
    int indexToLookFrom(const Place& place, const Song& song) const;
    std::vector<int> playingOrder(const Song& song, int place) const;
    bool startAtNextPlayable(const Song& song, int from);
    void startAt(const Song& song, int place, int step);
    void begin(const Song& song);
    void endStep(const Song& song);
    bool tryJump(const Song& song);
    void end(const Song& song);
    void playStep(std::vector<Expected>& events) const;
    void letGoOfEveryTrack(std::vector<Expected>& events) const;

    std::int64_t unitsPerTick;
    State now = State::stopped;
    bool loops = false;
    bool repeatsSong = true;
    std::optional<Group> group;
    bool letGoDue = false;
    bool startsStepAgain = false;
    bool refusedJump = false;
    std::optional<Jump> start;
    std::optional<Jump> jump;

    Pattern playing; ///< As the song last had it.
    Place playingPlace;
    int currentStep = 0;

    std::int64_t frame = 0;
    std::int64_t music = 0;
    std::int64_t patternStart = 0;
};

} // namespace iconsequence::reference
