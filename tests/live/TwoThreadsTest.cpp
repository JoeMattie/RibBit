// Somebody edits and plays on one thread while the sound comes from another, as in the app.
// Run it in the presets thread-check and memory-check too: they see what a plain run cannot.

#include "tests/live/Performer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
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

/// The sound card: asks for one block after another until it is told to end.
class SoundCard {
public:
    explicit SoundCard(LiveEngine& engine) : thread([this, &engine] { run(engine); }) {}

    void end()
    {
        isEnding = true;
        thread.join();
    }

    /// So that both threads really take turns, also on a busy computer.
    void waitForNewBlock() const
    {
        const int before = blocks;
        while (blocks == before)
            std::this_thread::yield();
    }

    // Read these after end().
    std::size_t allocations = 0;
    std::size_t releases = 0;
    bool isSane = true;

private:
    void run(LiveEngine& engine)
    {
        isSoundThread = true;
        std::vector<float> left(2048);
        std::vector<float> right(2048);
        while (!isEnding) {
            const int frames = 1 + blocks * 131 % 2048;
            const std::size_t allocationsBefore = allocationsOnThisThread();
            const std::size_t releasesBefore = releasesOnThisThread();
            engine.process(left.data(), right.data(), frames);
            allocations += allocationsOnThisThread() - allocationsBefore;
            releases += releasesOnThisThread() - releasesBefore;
            for (int frame = 0; frame < frames; ++frame)
                isSane = isSane && std::abs(left[frame]) <= 1 && std::abs(right[frame]) <= 1; // Also false for NaN.
            ++blocks;
            std::this_thread::yield();
        }
    }

    std::atomic<int> blocks{0};
    std::atomic<bool> isEnding{false};
    std::thread thread;
};

bool isPossible(const Playhead& playhead, const Song& song)
{
    const auto [place, step] = playhead.position;
    if (!place)
        return step == 0;
    return *place >= 0 && *place < static_cast<int>(song.order.size()) && step >= 0 && step < 32;
}

bool settlesSoon(const LiveEngine& engine)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!engine.settled() && std::chrono::steady_clock::now() < end)
        std::this_thread::yield();
    return engine.settled();
}

std::vector<float> recordingOf(LiveEngine& engine, const Song& song)
{
    engine.play(startOfSong(song));
    std::vector<float> left(60000);
    std::vector<float> right(60000);
    engine.process(left.data(), right.data(), 60000);
    return left;
}

} // namespace

TEST_CASE("wild editing on one thread never disturbs the sound on another")
{
    songsFreedOnSoundThread = 0;
    for (unsigned seed = 1; seed <= 3; ++seed) {
        CAPTURE(seed);
        {
            LiveEngine engine;
            engine.prepare(44100, 512);
            Performer performer(engine, seed, watched);
            auto soundCard = std::make_unique<SoundCard>(engine);
            const auto endSoundCard = [&] {
                soundCard->end();
                CHECK(soundCard->isSane);
                CHECK(soundCard->allocations == 0);
            };
            const auto stopAndCheck = [&] {
                while (!performer.finish())
                    std::this_thread::yield();
                CHECK(settlesSoon(engine));
                const PlayState state = engine.playhead().state;
                // A song that has come to its end before the stop stays ended.
                CHECK((state == PlayState::stopped || state == PlayState::songEnded));
            };
            bool playheadIsPossible = true;
            bool levelsAreSane = true;
            for (int action = 0; action < 1500; ++action) {
                if (action % 400 == 399) { // The person chooses another sample rate.
                    endSoundCard();
                    engine.prepare(action == 399 ? 96000 : 44100, 512);
                    soundCard = std::make_unique<SoundCard>(engine);
                }
                if (action % 100 == 50)
                    stopAndCheck();
                if (action % 4 == 0)
                    soundCard->waitForNewBlock();
                while (!performer.act()) // The sound thread is far behind.
                    std::this_thread::yield();
                playheadIsPossible = playheadIsPossible && isPossible(engine.playhead(), performer.song());
                const Levels levels = engine.takeLevels();
                levelsAreSane = levelsAreSane && std::min(levels.left, levels.right) >= 0
                    && std::max(levels.left, levels.right) <= 1;
            }
            stopAndCheck();
            endSoundCard();
            CHECK(playheadIsPossible);
            CHECK(levelsAreSane);

            // Once all is quiet, the engine plays the last song just as a new one does. The echoes take longest.
            std::vector<float> rest(44100 * 20);
            std::vector<float> restRight(rest.size());
            engine.process(rest.data(), restRight.data(), static_cast<int>(rest.size()));
            CHECK(rest.back() == 0);
            LiveEngine fresh;
            fresh.prepare(44100, 512);
            fresh.setSong(std::make_shared<const Song>(performer.song()));
            CHECK(recordingOf(engine, performer.song()) == recordingOf(fresh, performer.song()));
        }
        CHECK(songsAlive == 0);
    }
    CHECK(songsFreedOnSoundThread == 0);
}

namespace {

/// Width moves on one thread while the other plays held notes with it.
void moveWidthWhileItPlays(const std::string& wave, int changes)
{
    CAPTURE(wave);
    songsFreedOnSoundThread = 0;
    {
        Song song = songWithFourPatterns();
        song.instruments[0].controls["waveform"] = wave;
        const auto noteOn = [](int track) { return Note{.pitch = Pitch{48 + 7 * track}}; };
        for (int track = 0; track < tracksInPattern; ++track)
            slotIn(song, 0, {track, 0}) = noteOn(track);
        const auto withWidth = [&song](double width) {
            song.instruments[0].controls["width"] = width;
            return watched(song);
        };

        LiveEngine engine;
        engine.prepare(44100, 512);
        engine.setSong(withWidth(50));
        SoundCard soundCard(engine);
        const auto surely = [](const auto& command) {
            while (!command()) // The sound thread is far behind.
                std::this_thread::yield();
        };
        for (int track = 0; track < tracksInPattern; ++track) {
            surely([&] { return engine.keyDown(track, noteOn(track)); });
            surely([&] { return engine.previewDown(track, noteOn(track)); });
        }
        constexpr int widths = 4501; // From 5 to 50 in steps of 0.01, in another order.
        for (int change = 0; change < changes; ++change) {
            if (change % 3 == 0)
                soundCard.waitForNewBlock();
            engine.setSong(withWidth(5 + change * 1009 % widths / 100.0));
            if (change % 40 == 0) {
                const int track = change / 40 % tracksInPattern;
                surely([&] { return engine.keyUp(track); });
                surely([&] { return engine.keyDown(track, noteOn(track)); });
            }
        }
        engine.takeLevels();
        for (int block = 0; block < 20; ++block)
            soundCard.waitForNewBlock();
        const Levels levels = engine.takeLevels();
        for (int track = 0; track < tracksInPattern; ++track) {
            CAPTURE(track);
            CHECK(levels.tracks[static_cast<std::size_t>(track)] > 0.01f);
            surely([&] { return engine.keyUp(track); });
            surely([&] { return engine.previewUp(track); });
        }
        CHECK(settlesSoon(engine));
        soundCard.end();
        CHECK(soundCard.isSane);
        CHECK(soundCard.allocations == 0);
        CHECK(soundCard.releases == 0);

        std::vector<float> rest(44100 * 6);
        std::vector<float> restRight(rest.size());
        engine.process(rest.data(), restRight.data(), static_cast<int>(rest.size()));
        CHECK(rest.back() == 0);
        LiveEngine fresh;
        fresh.prepare(44100, 512);
        fresh.setSong(std::make_shared<const Song>(song));
        CHECK(recordingOf(engine, song) == recordingOf(fresh, song));
    }
    CHECK(songsAlive == 0);
    CHECK(songsFreedOnSoundThread == 0);
}

} // namespace

TEST_CASE("Width moves on one thread while the other plays held notes with it")
{
    moveWidthWhileItPlays("pulse", 4501);
}

// Every change makes a table, and lets go of one that has just been played.
TEST_CASE("tables come and go on one thread while the other plays held notes with them")
{
    moveWidthWhileItPlays("organ", 300);
}
