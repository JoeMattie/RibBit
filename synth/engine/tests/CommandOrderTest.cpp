// Several commands may reach the sound thread between two blocks. They must act in the order they were
// sent, as if each had been alone.

#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;

/// The engine, driven by hand instead of by a sound card.
struct Player {
    Player() { engine.prepare(sampleRate, 512); }

    void play(int frames)
    {
        left.resize(static_cast<std::size_t>(frames));
        right.resize(static_cast<std::size_t>(frames));
        engine.process(left.data(), right.data(), frames);
    }

    float loudestOf(int frames)
    {
        play(frames);
        float loudest = 0;
        for (const float sample : left)
            loudest = std::max(loudest, std::abs(sample));
        return loudest;
    }

    LiveEngine engine;
    std::vector<float> left;
    std::vector<float> right;
};

struct Request {
    std::string name;
    std::function<void(LiveEngine&)> send;
};

/// Makes songs and commands that are the same on every computer.
class Dice {
public:
    explicit Dice(unsigned seed) : numbers(seed) {}

    int below(int limit) { return static_cast<int>(numbers() % static_cast<unsigned>(limit)); }

    Note note()
    {
        return {.pitch = Pitch{36 + below(85)}, .velocity = Velocity{below(2) == 0 ? 30 : 120}};
    }

    /// Four patterns with few notes. One is empty, and the others may have a break on any step.
    Song song(Tempo tempo)
    {
        Song song = makeNewSong();
        song.tempo = tempo;
        song.patterns.clear();
        song.order.clear();
        for (int number = 1; number <= 4; ++number) {
            Pattern pattern;
            pattern.id = PatternId{static_cast<std::uint32_t>(number)};
            for (int track = 0; track < trackCount && number > 1; ++track)
                for (int step = 0; step < stepCount; ++step)
                    if (const int kind = below(8); kind < 2)
                        pattern.at({track, step}) = kind == 0 ? Slot{note()} : Slot{Stop{}};
            if (number > 1 && below(3) > 0)
                pattern.at({below(trackCount), below(stepCount)}) = PatternBreak{};
            song.patterns.push_back(pattern);
            song.order.push_back(pattern.id);
        }
        song.nextPatternId = PatternId{5};
        REQUIRE_FALSE(findProblem(song));
        return song;
    }

    PlayPosition position()
    {
        const int index = below(4);
        return {PatternId{static_cast<std::uint32_t>(index + 1)}, index, below(stepCount)};
    }

    Request command()
    {
        const int track = below(3); // Few tracks, so that commands meet on the same one.
        switch (below(6)) {
        case 0:
            return {"play", [at = position()](LiveEngine& engine) { engine.play(at); }};
        case 1:
            return {"stop", [](LiveEngine& engine) { engine.stop(); }};
        case 2:
            return {"jumpTo", [at = position()](LiveEngine& engine) { engine.jumpTo(at); }};
        case 3:
            return {"keyDown", [track, note = note()](LiveEngine& engine) { engine.keyDown(track, note); }};
        case 4:
            return {"keyUp", [track](LiveEngine& engine) { engine.keyUp(track); }};
        default:
            return {"setOptions", [options = PlayOptions{below(2) == 0, below(2) == 0}](LiveEngine& engine) {
                        engine.setOptions(options);
                    }};
        }
    }

    Request commandOrSong()
    {
        if (below(7) > 0)
            return command();
        return {"setSong", [next = std::make_shared<const Song>(song(Tempo{40 + below(241)}))](LiveEngine& engine) {
                    engine.setSong(next);
                }};
    }

private:
    std::mt19937 numbers;
};

std::string namesOf(const std::vector<Request>& commands)
{
    std::string names;
    for (const Request& command : commands)
        names += command.name + " ";
    return names;
}

bool isSame(const Playhead& one, const Playhead& other)
{
    return one.state == other.state && one.position == other.position;
}

constexpr PatternId emptyPattern{1};

} // namespace

TEST_CASE("a key pressed after stop sounds, and stop silences a key pressed before it")
{
    Player player;
    player.engine.setSong(std::make_shared<const Song>(makeNewSong()));
    player.engine.play({emptyPattern, 0, 0});
    player.play(480);

    player.engine.stop();
    player.engine.keyDown(0, Note{});
    CHECK(player.loudestOf(512) > 0.01f);
    CHECK(player.loudestOf(4800) > 0.01f);

    player.engine.play({emptyPattern, 0, 0});
    player.play(480);
    player.engine.keyDown(0, Note{});
    player.engine.stop();
    player.play(4800); // The fade-out.
    CHECK(player.loudestOf(480) == 0.0f);
}

TEST_CASE("play is not settled before the playhead shows it, also after an empty callback")
{
    Player player;
    player.engine.setSong(std::make_shared<const Song>(makeNewSong()));
    player.engine.play({emptyPattern, 0, 7});
    player.play(0);
    CHECK_FALSE(player.engine.settled());
    CHECK(player.engine.playhead().state == PlayState::stopped);
    player.play(1);
    CHECK(player.engine.settled());
    CHECK(player.engine.playhead().state == PlayState::playing);
    CHECK(player.engine.playhead().position == PlayPosition{emptyPattern, 0, 7});
}

TEST_CASE("an empty callback between commands changes nothing")
{
    for (unsigned seed = 1; seed <= 60; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        const auto song = std::make_shared<const Song>(dice.song(Tempo{120}));
        Player together;
        Player apart;
        together.engine.setSong(song);
        apart.engine.setSong(song);

        for (int round = 0; round < 4; ++round) {
            std::vector<Request> commands;
            for (int count = 1 + dice.below(8); count > 0; --count)
                commands.push_back(dice.commandOrSong());
            const std::string names = namesOf(commands);
            CAPTURE(round);
            CAPTURE(names);
            for (const Request& command : commands) {
                command.send(together.engine);
                command.send(apart.engine);
                apart.play(0);
            }
            for (const int frames : {1, 700, 9000}) {
                together.play(frames);
                apart.play(frames);
                REQUIRE(together.left == apart.left);
                REQUIRE(together.right == apart.right);
                REQUIRE(isSame(together.engine.playhead(), apart.engine.playhead()));
                REQUIRE(together.engine.settled());
                REQUIRE(apart.engine.settled());
            }
        }
    }
}

// The other test compares two ways of waiting. This one says what the result must be: the same as when
// every command had a callback to itself. That callback has one sample, so the two runs are a few
// samples apart, and only what sounds in the middle of a step can be compared.
TEST_CASE("commands that wait together act in the order they were sent")
{
    constexpr int roundFrames = 20000; // A step is 18000 samples, so the middle of a round is never at its edge.
    for (unsigned seed = 1; seed <= 60; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        const auto song = std::make_shared<const Song>(dice.song(Tempo{40}));
        Player together;
        Player inOrder;
        together.engine.setSong(song);
        inOrder.engine.setSong(song);

        for (int round = 0; round < 4; ++round) {
            std::vector<Request> commands;
            for (int count = 1 + dice.below(8); count > 0; --count)
                commands.push_back(dice.command());
            const std::string names = namesOf(commands);
            CAPTURE(round);
            CAPTURE(names);
            for (const Request& command : commands) {
                command.send(together.engine);
                command.send(inOrder.engine);
                inOrder.play(1);
            }
            for (Player* player : {&together, &inOrder}) {
                player->play(4000); // Notes that were let go fade out.
                player->engine.takeLevels();
                player->play(2000);
            }
            REQUIRE(isSame(together.engine.playhead(), inOrder.engine.playhead()));
            const Levels levels = together.engine.takeLevels();
            const Levels expected = inOrder.engine.takeLevels();
            for (std::size_t track = 0; track < levels.tracks.size(); ++track) {
                CAPTURE(track);
                REQUIRE(levels.tracks[track] == doctest::Approx(expected.tracks[track]).epsilon(0.05));
            }
            for (Player* player : {&together, &inOrder})
                player->play(roundFrames - 6000);
        }
    }
}
