// Several commands may reach the sound thread between two blocks. They must act in the order they were
// sent, as if each had been alone, and change nothing else.

#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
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
    std::function<bool(LiveEngine&)> send; ///< False when the queue is full.
    std::optional<PlayOptions> options = {};
};

/// Makes songs and commands that are the same on every computer.
class Dice {
public:
    explicit Dice(unsigned seed) : numbers(seed) {}

    int below(int limit) { return static_cast<int>(numbers() % static_cast<unsigned>(limit)); }

    Note note()
    {
        return {.pitch = Pitch{36 + below(85)},
            .velocity = Velocity{below(2) == 0 ? 30 : 120},
            .glide = below(3) == 0};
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
        switch (below(7)) {
        case 0: return play(position());
        case 1: return stop();
        case 2: return jumpTo(position());
        case 3: return keyDown(track, note());
        case 4: return keyUp(track);
        case 5: return jumpToPlace(below(4));
        default: return setOptions(options());
        }
    }

    Request commandOrSong()
    {
        if (below(7) > 0)
            return command();
        return setSong(song(Tempo{40 + below(241)}));
    }

    static Request play(const PlayPosition& from)
    {
        return {"play", [from](LiveEngine& engine) { return engine.play(from); }};
    }

    static Request stop()
    {
        return {"stop", [](LiveEngine& engine) { return engine.stop(); }};
    }

    static Request jumpTo(const PlayPosition& to)
    {
        return {"jumpTo", [to](LiveEngine& engine) { return engine.jumpTo(to); }};
    }

    static Request jumpToPlace(int place)
    {
        return {"jumpToPlace", [place](LiveEngine& engine) { return engine.jumpToPlace(place); }};
    }

    PlayOptions options()
    {
        PlayOptions options{below(2) == 0, below(2) == 0};
        const int first = below(4);
        if (below(2) == 0)
            options.group = PlaceRange{first, first + below(4 - first)};
        return options;
    }

    static Request keyDown(int track, const Note& note)
    {
        return {note.glide ? "glide" : "keyDown", [=](LiveEngine& engine) { return engine.keyDown(track, note); }};
    }

    static Request keyUp(int track)
    {
        return {"keyUp", [track](LiveEngine& engine) { return engine.keyUp(track); }};
    }

    static Request setOptions(PlayOptions options)
    {
        return {"setOptions", [options](LiveEngine& engine) { return engine.setOptions(options); }, options};
    }

    static Request setSong(const Song& song)
    {
        return {"setSong", [next = std::make_shared<const Song>(song)](LiveEngine& engine) {
                    engine.setSong(next);
                    return true;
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

TEST_CASE("play cuts off a key that went down and up just before it")
{
    Player player;
    player.engine.setSong(std::make_shared<const Song>(makeNewSong()));
    player.engine.keyDown(0, Note{});
    player.engine.keyUp(0);
    player.engine.play({emptyPattern, 0, 0});
    player.play(240); // 5 ms.
    CHECK(player.loudestOf(4800) == 0.0f);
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

TEST_CASE("a command that changes nothing leaves the notes after it alone")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = Note{};
    for (const int sinceNote : {1, 100, 256, 511, 512, 513, 3000}) {
        CAPTURE(sinceNote);
        Player plain;
        Player disturbed;
        for (Player* player : {&plain, &disturbed}) {
            player->engine.setSong(std::make_shared<const Song>(song));
            player->engine.play({emptyPattern, 0, 0});
            player->play(6000);
            player->play(sinceNote);
        }
        disturbed.engine.setOptions({});
        plain.play(512);
        disturbed.play(512);
        CHECK(plain.left == disturbed.left);
    }
}

TEST_CASE("a glide slides from a key that is held, and starts a new note after one that was let go")
{
    const Note low{.pitch = Pitch{48}};
    const Note high{.pitch = Pitch{72}};
    const Note highGlide{.pitch = Pitch{72}, .glide = true};
    const auto soundOf = [&](int framesHeld, const std::vector<Request>& requests) {
        Player player;
        player.engine.setSong(std::make_shared<const Song>(makeNewSong()));
        player.engine.keyDown(0, low);
        if (framesHeld > 0)
            player.play(framesHeld);
        for (const Request& request : requests)
            request.send(player.engine);
        player.play(3000);
        return player.left;
    };
    for (const int framesHeld : {0, 1, 1024}) {
        CAPTURE(framesHeld);
        if (framesHeld > 0) // Nothing has sounded before that, so there is nothing to slide from.
            CHECK(soundOf(framesHeld, {Dice::keyDown(0, highGlide)}) != soundOf(framesHeld, {Dice::keyDown(0, high)}));
        CHECK(soundOf(framesHeld, {Dice::keyUp(0), Dice::keyDown(0, highGlide)})
            == soundOf(framesHeld, {Dice::keyUp(0), Dice::keyDown(0, high)}));
    }
}

TEST_CASE("the song does not glide from a short tap that was let go")
{
    const auto soundOf = [](bool glide) {
        Song song = makeNewSong();
        song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{72}, .glide = glide};
        Player player;
        player.engine.setSong(std::make_shared<const Song>(song));
        player.engine.keyDown(0, Note{.pitch = Pitch{48}});
        player.engine.keyUp(0);
        player.engine.play({emptyPattern, 0, 0});
        player.play(3000);
        return player.left;
    };
    CHECK(soundOf(true) == soundOf(false));
}

TEST_CASE("a short tap sounds for 10 ms, in blocks of any size")
{
    std::vector<int> lastSounds;
    for (const int blockSize : {1, 64, 480, 512, 4000}) {
        Player player;
        player.engine.setSong(std::make_shared<const Song>(makeNewSong()));
        player.engine.keyDown(0, Note{});
        player.engine.keyUp(0);
        int lastSound = 0;
        for (int start = 0; start < 4000; start += blockSize) {
            player.play(blockSize);
            for (int frame = 0; frame < blockSize; ++frame)
                if (player.left[static_cast<std::size_t>(frame)] != 0.0f)
                    lastSound = start + frame;
        }
        lastSounds.push_back(lastSound);
    }
    CHECK(lastSounds[0] > 480);
    CHECK(lastSounds == std::vector<int>(5, lastSounds[0]));
}

TEST_CASE("a full queue is carried out without allocating")
{
    std::vector<float> left(512);
    std::vector<float> right(512);
    Song loud = makeNewSong();
    for (int track = 0; track < trackCount; ++track)
        loud.patterns[0].at({track, 0}) = Note{};

    // Seed 0 sends what makes the most notes: a tap on a track, and the whole step again and again.
    for (unsigned seed = 0; seed <= 20; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        LiveEngine engine;
        engine.setSong(std::make_shared<const Song>(seed == 0 ? loud : dice.song(Tempo{280})));
        engine.setOptions({});
        engine.prepare(sampleRate, 512);
        for (int round = 0; round < 3; ++round) {
            CAPTURE(round);
            int sent = round == 0 ? 1 : 0; // The options above wait too.
            const auto next = [&] {
                if (seed > 0)
                    return dice.command();
                return sent % 3 == 0 ? Dice::keyDown(0, Note{})
                    : sent % 3 == 1  ? Dice::keyUp(0)
                                     : Dice::play({emptyPattern, 0, 0});
            };
            while (next().send(engine))
                ++sent;
            CHECK(sent == 1024);
            if (round == 2) // The song goes on in a new player, which must have as much room.
                engine.prepare(44100, 512);

            const std::size_t before = allocationsOnThisThread();
            engine.process(left.data(), right.data(), 512);
            CHECK(allocationsOnThisThread() == before);
            CHECK(engine.settled());
        }
    }
}

TEST_CASE("commands that change nothing leave every sample as it was")
{
    for (unsigned seed = 1; seed <= 20; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        const Song song = dice.song(Tempo{40 + dice.below(241)});
        PlayOptions options;
        Player plain;
        Player disturbed;
        for (Player* player : {&plain, &disturbed})
            Dice::setSong(song).send(player->engine);

        for (int block = 0; block < 60; ++block) {
            CAPTURE(block);
            const bool isStopped = plain.engine.settled() && plain.engine.playhead().state != PlayState::playing;
            const bool changesSomething = block == 0 || dice.below(6) == 0;
            if (changesSomething) {
                const Request request = block == 0 ? Dice::play(dice.position()) : dice.command();
                options = request.options.value_or(options);
                request.send(plain.engine);
                request.send(disturbed.engine);
            }
            for (int count = dice.below(3); count > 0; --count) {
                std::vector<Request> harmless{
                    Dice::setOptions(options), Dice::setSong(song), Dice::keyUp(7)}; // Track 7 never gets a key.
                if (isStopped && !changesSomething) {
                    harmless.push_back(Dice::stop());
                    harmless.push_back(Dice::jumpTo(dice.position()));
                    harmless.push_back(Dice::jumpToPlace(dice.below(4)));
                }
                const int chosen = dice.below(static_cast<int>(harmless.size()));
                harmless[static_cast<std::size_t>(chosen)].send(disturbed.engine);
            }
            const int frames = 1 + dice.below(dice.below(2) == 0 ? 600 : 6000);
            plain.play(frames);
            disturbed.play(frames);
            REQUIRE(plain.left == disturbed.left);
            REQUIRE(plain.right == disturbed.right);
            REQUIRE(isSame(plain.engine.playhead(), disturbed.engine.playhead()));
        }
    }
}

// A glide on a track where no key is held must sound like the same note without a glide. The test keeps
// its own account of the keys and compares every sample.
TEST_CASE("keys that go up and down in the same callback glide only from a key that is held")
{
    for (unsigned seed = 1; seed <= 20; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        std::array<bool, 2> isHeld{};
        Player asSent;
        Player asMeant;
        for (Player* player : {&asSent, &asMeant})
            Dice::setSong(makeNewSong()).send(player->engine);

        for (int round = 0; round < 12; ++round) {
            std::string names;
            for (int count = 1 + dice.below(6); count > 0; --count) {
                const int track = dice.below(2);
                bool& held = isHeld[static_cast<std::size_t>(track)];
                Note note = dice.note();
                Request sent = Dice::keyUp(track);
                Request meant = sent;
                if (dice.below(2) == 0) {
                    sent = Dice::keyDown(track, note);
                    note.glide = note.glide && held;
                    meant = Dice::keyDown(track, note);
                    held = true;
                } else {
                    held = false;
                }
                names += sent.name + std::to_string(track) + " ";
                sent.send(asSent.engine);
                meant.send(asMeant.engine);
            }
            CAPTURE(round);
            CAPTURE(names);
            for (const int frames : {1 + dice.below(700), 1 + dice.below(3000)}) {
                asSent.play(frames);
                asMeant.play(frames);
                REQUIRE(asSent.left == asMeant.left);
            }
        }
    }
}

TEST_CASE("an empty callback between commands changes nothing")
{
    for (unsigned seed = 1; seed <= 20; ++seed) {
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
    for (unsigned seed = 1; seed <= 20; ++seed) {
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
