// The screen may send songs and commands at any moment of a callback. These tests try every moment.

#include "synth/engine/Inbox.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 beats a minute and 48,000 samples a second.
constexpr int oldTrack = 0;
constexpr int newTrack = 1;

/// A note on every step of one track, so that the track tells which song is heard.
PlayableSong songOnTrack(int track)
{
    auto song = std::make_shared<Song>(songWithFourPatterns());
    for (int step = 0; step < stepCount; ++step)
        slotIn(*song, 0, {track, step}) = Note{};
    return PlayableSong(std::move(song));
}

const PlayPosition start{0, 0};

/// The sound thread's side, with places in a callback where the screen's thread can come in between.
struct Callback {
    static constexpr int gaps = 5; ///< Before, between and after the four parts below.

    /// One callback, as long as a step, so that a step starts in every one.
    Levels run(const std::function<void(int gap)>& atGap = [](int) {})
    {
        atGap(0);
        inbox.countCommands();
        atGap(1);
        const PlayableSong* song = inbox.newestSong();
        atGap(2);
        while (const auto command = inbox.nextCommand())
            player.add(*command);
        atGap(3);
        const Levels levels = player.render(*song, {left, right});
        atGap(4);
        return levels;
    }

    Inbox inbox;
    SongPlayer player{48000};
    std::vector<float> left = std::vector<float>(stepFrames);
    std::vector<float> right = std::vector<float>(stepFrames);
};

using Action = std::function<void(Inbox&)>;

const Action openNewSong = [](Inbox& inbox) { inbox.send(songOnTrack(newTrack)); };
const Action stop = [](Inbox& inbox) { inbox.send(StopPlaying{}); };
const Action play = [](Inbox& inbox) { inbox.send(PlayFromStep{start}); };

/// Every way to spread the actions over the gaps of one callback without changing their order.
std::vector<std::vector<int>> allMoments(std::size_t actionCount)
{
    std::vector<std::vector<int>> found{{}};
    for (std::size_t action = 0; action < actionCount; ++action) {
        std::vector<std::vector<int>> longer;
        for (const std::vector<int>& moments : found)
            for (int gap = moments.empty() ? 0 : moments.back(); gap < Callback::gaps; ++gap) {
                longer.push_back(moments);
                longer.back().push_back(gap);
            }
        found = std::move(longer);
    }
    return found;
}

/// Runs a callback for each of these ways, on the old song. `before` prepares it, and `check` gets the
/// levels of the callback and of the two after it.
void tryAllMoments(const std::vector<Action>& actions, const std::function<void(Callback&)>& before,
    const std::function<void(Callback&, const std::vector<Levels>&)>& check)
{
    for (const std::vector<int>& moments : allMoments(actions.size())) {
        CAPTURE(moments);
        Callback callback;
        callback.inbox.send(songOnTrack(oldTrack));
        before(callback);
        std::vector<Levels> levels;
        levels.push_back(callback.run([&](int gap) {
            for (std::size_t action = 0; action < actions.size(); ++action)
                if (moments[action] == gap)
                    actions[action](callback.inbox);
        }));
        levels.push_back(callback.run());
        levels.push_back(callback.run());
        CHECK(callback.inbox.commandsTaken() == callback.inbox.commandsSent());
        check(callback, levels);
    }
}

void startOldSong(Callback& callback)
{
    play(callback.inbox);
    REQUIRE(callback.run().tracks[oldTrack] > 0.01f);
}

} // namespace

TEST_CASE("a song that is opened after a stop is never heard")
{
    tryAllMoments({stop, openNewSong}, startOldSong, [](Callback& callback, const std::vector<Levels>& levels) {
        for (const Levels& level : levels)
            CHECK(level.tracks[newTrack] == 0.0f);
        CHECK(callback.player.state() == PlayState::stopped);
    });
}

TEST_CASE("play after a new song never starts the old one")
{
    const auto prepare = [](Callback& callback) { callback.run(); };
    tryAllMoments({openNewSong, play}, prepare, [](Callback& callback, const std::vector<Levels>& levels) {
        for (const Levels& level : levels)
            CHECK(level.tracks[oldTrack] == 0.0f);
        CHECK(levels[1].tracks[newTrack] > 0.01f);
        CHECK(callback.player.state() == PlayState::playing);
    });
}

TEST_CASE("a play that still waits when another song is opened never starts that song")
{
    const auto prepare = [](Callback& callback) { callback.run(); };
    tryAllMoments({play, stop, openNewSong}, prepare, [](Callback& callback, const std::vector<Levels>& levels) {
        for (const Levels& level : levels)
            CHECK(level.tracks[newTrack] == 0.0f);
        CHECK(callback.player.state() == PlayState::stopped);
    });
}

TEST_CASE("stop, another song and play go on with the new song from its start")
{
    tryAllMoments({stop, openNewSong, play}, startOldSong, [](Callback& callback, const std::vector<Levels>& levels) {
        CHECK(levels[1].tracks[newTrack] > 0.01f);
        CHECK(levels[2].tracks[oldTrack] == 0.0f);
        CHECK(callback.player.state() == PlayState::playing);
        CHECK(callback.player.position().step <= 2);
    });
}

TEST_CASE("a full queue before a new song is taken whole")
{
    Callback callback;
    callback.inbox.send(songOnTrack(oldTrack));
    callback.run([&](int gap) {
        if (gap != 1) // After the commands were counted.
            return;
        while (callback.inbox.send(PlayFromStep{start})) {
        }
        openNewSong(callback.inbox);
    });
    CHECK(callback.inbox.commandsTaken() == SongPlayer::mostWaiting);
    CHECK(callback.player.state() == PlayState::playing);
}
