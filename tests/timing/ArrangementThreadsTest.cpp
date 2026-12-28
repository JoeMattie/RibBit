// Somebody rearranges the song on one thread while the sound comes from another, as in the app.
// Run it in the presets thread-check and memory-check too: they see what a plain run cannot.

#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"
#include "tests/timing/RandomArranger.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

thread_local bool isSoundThread = false;
std::atomic<int> songsFreedOnSoundThread{0};
std::atomic<int> songsAlive{0};

/// A song that notices which thread frees it. Freeing memory can make the sound thread wait.
std::shared_ptr<const Song> watched(Song song)
{
    ++songsAlive;
    return {new Song(std::move(song)), [](const Song* freed) {
                --songsAlive;
                if (isSoundThread)
                    ++songsFreedOnSoundThread;
                delete freed;
            }};
}

/// Asks for one block after another until it is told to end, as a sound card does.
class SoundCard {
public:
    explicit SoundCard(LiveEngine& engine) : thread([this, &engine] { run(engine); }) {}
    ~SoundCard()
    {
        isEnding = true;
        thread.join();
        CHECK(allocations == 0);
        CHECK(isSane);
    }

    /// So that both threads really take turns, also on a busy computer.
    void waitForNewBlock() const
    {
        const int before = blocks;
        while (blocks == before)
            std::this_thread::yield();
    }

private:
    void run(LiveEngine& engine)
    {
        isSoundThread = true;
        std::vector<float> left(2048);
        std::vector<float> right(2048);
        while (!isEnding) {
            const int frames = 1 + blocks * 131 % 2048;
            const std::size_t before = allocationsOnThisThread();
            engine.process(left.data(), right.data(), frames);
            allocations += allocationsOnThisThread() - before;
            for (int frame = 0; frame < frames; ++frame)
                isSane = isSane && std::abs(left[frame]) <= 1 && std::abs(right[frame]) <= 1; // Also false for NaN.
            ++blocks;
            std::this_thread::yield();
        }
    }

    std::size_t allocations = 0;
    bool isSane = true;
    std::atomic<int> blocks{0};
    std::atomic<bool> isEnding{false};
    std::thread thread;
};

/// Sends what one random person does to the engine.
class Screen {
public:
    Screen(LiveEngine& engineToUse, unsigned seed) : engine(engineToUse), person(std::in_place, seed) { sendSong(); }

    const Song& song() const { return person->song(); }

    void doSomething()
    {
        if (person->oneIn(3))
            return carryOut(person->act());
        person->edit();
        sendSong();
    }

    /// The old song and its identities are gone for good.
    void openAnotherSong(unsigned seed)
    {
        send([&] { return engine.stop(); });
        person.emplace(seed);
        sendSong();
    }

    template <typename Command>
    void send(const Command& command)
    {
        while (!command()) // The sound thread is far behind.
            std::this_thread::yield();
    }

private:
    void sendSong() { engine.setSong(watched(person->song())); }

    void carryOut(const Act& act)
    {
        const PlayPosition position = placeInSong(song(), act.place, act.step);
        send([&] {
            switch (act.kind) {
            case Act::Kind::play: return engine.play(position);
            case Act::Kind::stop: return engine.stop();
            case Act::Kind::jumpToStep: return engine.jumpTo(position);
            case Act::Kind::tapBox: return engine.jumpToPlace(act.place);
            case Act::Kind::loopGroup:
                return engine.setOptions({.loopPattern = true, .group = PlaceRange{act.place, act.lastPlace}});
            case Act::Kind::loopPlace: return engine.setOptions({.loopPattern = true});
            default: return engine.setOptions({});
            }
        });
    }

    LiveEngine& engine;
    std::optional<RandomArranger> person;
};

bool settlesSoon(const LiveEngine& engine)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!engine.settled() && std::chrono::steady_clock::now() < end)
        std::this_thread::yield();
    return engine.settled();
}

/// Once nobody touches anything, a song that plays shows a place, and the column that is there.
bool showsWhatPlays(const Playhead& playhead, const Song& song)
{
    const auto [place, step] = playhead.position;
    return playhead.state == PlayState::playing && step >= 0 && step < stepCount && place && *place >= 0
        && *place < static_cast<int>(song.order.size()) && song.order[*place].identity.tag() == playhead.column;
}

} // namespace

TEST_CASE("rearranging the song on one thread never disturbs the sound on another")
{
    songsFreedOnSoundThread = 0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
        CAPTURE(seed);
        {
            LiveEngine engine;
            Screen screen(engine, seed);
            for (const double sampleRate : {44100.0, 96000.0, 8000.0}) {
                engine.prepare(sampleRate, 512);
                SoundCard soundCard(engine);
                for (int action = 0; action < 600; ++action) {
                    screen.doSomething();
                    if (action % 200 == 199)
                        screen.openAnotherSong(seed * 1000 + static_cast<unsigned>(action));
                    if (action % 4 == 0)
                        soundCard.waitForNewBlock();
                }
                screen.send([&] { return engine.setOptions({}); });
                screen.send([&] { return engine.play(startOfSong(screen.song())); });
                CHECK(settlesSoon(engine));
                soundCard.waitForNewBlock();
                soundCard.waitForNewBlock();
                CHECK(showsWhatPlays(engine.playhead(), screen.song()));
                screen.send([&] { return engine.stop(); });
                CHECK(settlesSoon(engine));
                CHECK(engine.playhead().state != PlayState::playing);
            }
            // The sound card is gone, so the exact position in a plain song is known.
            Song plain = songWithFourPatterns();
            addTo(plain);
            const PlayPosition last = placeInSong(plain, 1, 7);
            engine.setSong(watched(plain));
            CHECK(engine.play(last));
            float sound = 0;
            engine.process(&sound, &sound, 1);
            CHECK(engine.playhead().state == PlayState::playing);
            CHECK(engine.playhead().position == last);
        }
        CHECK(songsAlive == 0);
    }
    CHECK(songsFreedOnSoundThread == 0);
}
