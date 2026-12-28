// Notes that are tried out while the song plays. They sound beside the song on their track and change nothing there.

#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int framesInStep = 6000; // At 120 beats per minute.
constexpr int track = 2;
constexpr InstrumentNumber silentSound{2};

/// Long and short notes, glides and stops. Instrument 2 makes no sound.
Song busySong()
{
    Song song = songWithFourPatterns();
    song.instruments.resize(2);
    song.instruments[0].controls = {{"release", 700.0}, {"glide_time", 2.0}};
    song.instruments[1].controls = {{"volume", 0.0}, {"release", 900.0}};
    for (int each = 0; each < trackCount; ++each) {
        slotIn(song, 0, {each, 0}) = Note{.pitch = Pitch{40 + each}, .velocity = Velocity{40}};
        slotIn(song, 0, {each, 6 + each % 12}) =
            Note{.pitch = Pitch{52 + each}, .velocity = Velocity{40}, .glide = true};
        slotIn(song, 0, {each, 20}) = Stop{};
        slotIn(song, 0, {each, 22}) = Note{.pitch = Pitch{45}, .velocity = Velocity{40}, .glide = true};
    }
    return song;
}

Song withoutNotesOn(int each, Song song)
{
    for (int step = 0; step < stepCount; ++step)
        slotIn(song, 0, {each, step}) = Empty{};
    return song;
}

struct Rig {
    explicit Rig(const Song& song)
    {
        engine.prepare(sampleRate, 480);
        engine.setSong(std::make_shared<const Song>(song));
        engine.play(startOfSong(song));
    }

    std::vector<float> hear(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left.size());
        engine.process(left.data(), right.data(), frames);
        return left;
    }

    /// The loudest sample of that track, once what was let go before has faded.
    float levelLater()
    {
        hear(framesInStep);
        engine.takeLevels();
        hear(framesInStep);
        return engine.takeLevels().tracks[track];
    }

    LiveEngine engine;
};

} // namespace

TEST_CASE("previews change no sample of the song, whenever they start and end")
{
    std::mt19937 dice(7);
    const auto pick = [&dice](int count) { return static_cast<int>(dice() % static_cast<unsigned>(count)); };
    Rig untouched(busySong()), rig(busySong());
    bool isSame = true;
    for (int block = 0; block < 1500; ++block) {
        for (int actions = pick(3); actions > 0; --actions) {
            if (pick(2) == 0)
                rig.engine.previewDown(
                    pick(trackCount), Note{.pitch = Pitch{40 + pick(60)}, .instrument = silentSound});
            else
                rig.engine.previewUp(pick(trackCount));
        }
        const int frames = 1 + pick(700);
        isSame = rig.hear(frames) == untouched.hear(frames) && isSame;
    }
    CHECK(isSame);
}

TEST_CASE("a preview adds its sound to its track, and nothing of it is left after it has faded")
{
    Song withoutNotes = busySong();
    for (int each = 0; each < trackCount; ++each)
        withoutNotes = withoutNotesOn(each, withoutNotes);
    Rig untouched(busySong()), alone(withoutNotes), rig(busySong());
    const auto check = [&](int frames) {
        const auto song = untouched.hear(frames), preview = alone.hear(frames), both = rig.hear(frames);
        float furthest = 0;
        for (std::size_t frame = 0; frame < both.size(); ++frame)
            furthest = std::max(furthest, std::abs(both[frame] - song[frame] - preview[frame]));
        CHECK(furthest < 0.00001f);
        return std::ranges::max(preview);
    };
    check(2 * framesInStep);
    for (Rig* each : {&alone, &rig})
        each->engine.previewDown(track, Note{.pitch = Pitch{67}, .velocity = Velocity{40}});
    CHECK(check(3 * framesInStep) > 0.001f);
    for (Rig* each : {&alone, &rig})
        each->engine.previewUp(track);
    check(12 * framesInStep); // Longer than its fade-out.
    const auto song = untouched.hear(40 * framesInStep);
    const bool isSame = rig.hear(40 * framesInStep) == song;
    CHECK(isSame);
}

TEST_CASE("MUTE, SOLO and the fader of its track count for a preview")
{
    struct Case {
        std::string name;
        std::function<void(Song&)> change;
        double share; ///< Of the level at the start.
    };
    for (const auto& [name, change, share] : {
             Case{"nothing", [](Song&) {}, 1},
             Case{"MUTE", [](Song& song) { song.tracks[track].mute = true; }, 0},
             Case{"SOLO on another track", [](Song& song) { song.tracks[track + 1].solo = true; }, 0},
             Case{"SOLO on its track", [](Song& song) { song.tracks[track].solo = true; }, 1},
             Case{"half the volume", [](Song& song) { song.tracks[track].volume = Volume{40}; }, 0.5},
             Case{"no volume", [](Song& song) { song.tracks[track].volume = Volume{0}; }, 0},
         }) {
        CAPTURE(name);
        Song song = makeNewSong();
        song.tracks[track].volume = Volume{80};
        Rig rig(song);
        rig.engine.previewDown(track, Note{});
        const float before = rig.levelLater();
        REQUIRE(before > 0.01f);
        change(song);
        rig.engine.setSong(std::make_shared<const Song>(song));
        CHECK(std::abs(rig.levelLater() - share * before) <= 0.01 * share * before);
    }
}

TEST_CASE("stop lets a preview go, play cuts it off, and letting it go afterwards does nothing")
{
    constexpr int longerThanACut = 1000, longerThanTheRelease = 20 * framesInStep;
    Song song = makeNewSong();
    song.instruments[0].controls = {{"release", 900.0}};
    for (const bool playsAgain : {false, true}) {
        CAPTURE(playsAgain);
        Rig rig(song);
        rig.engine.previewDown(track, Note{});
        REQUIRE(rig.levelLater() > 0.01f);
        if (playsAgain)
            rig.engine.play(startOfSong(song));
        else
            rig.engine.stop();
        rig.hear(longerThanACut);
        rig.engine.takeLevels();
        rig.hear(framesInStep);
        const bool stillFades = rig.engine.takeLevels().tracks[track] > 0;
        CHECK(stillFades == !playsAgain);
        rig.hear(longerThanTheRelease);
        CHECK(rig.levelLater() == 0);
        rig.engine.keyDown(track, Note{});
        rig.engine.previewUp(track);
        CHECK(rig.levelLater() > 0.01f);
    }
}

TEST_CASE("when the song ends by itself, a preview sounds on until it is let go or its Length is over")
{
    constexpr int songFrames = stepCount * framesInStep, framesOfLength = 4 * framesInStep;
    for (const bool hasLength : {false, true}) {
        CAPTURE(hasLength);
        Song song = makeNewSong();
        if (hasLength)
            song.instruments[0].controls = {{"length_ms", 1000.0 * framesOfLength / sampleRate}};
        Rig rig(song);
        rig.engine.setOptions({.repeatSong = false});
        rig.hear(songFrames - framesInStep);
        rig.engine.previewDown(track, Note{});
        rig.hear(framesInStep + 1);
        REQUIRE(rig.engine.playhead().state == PlayState::songEnded);
        CHECK(rig.levelLater() > 0.01f);
        if (hasLength)
            rig.hear(framesOfLength);
        else
            rig.engine.previewUp(track);
        CHECK(rig.levelLater() == 0);
    }
}

TEST_CASE("a preview that goes down and up between two blocks is heard for a moment")
{
    Rig rig(makeNewSong());
    rig.engine.previewDown(track, Note{});
    rig.engine.previewUp(track);
    rig.hear(framesInStep);
    CHECK(rig.engine.takeLevels().tracks[track] > 0.01f);
    CHECK(rig.levelLater() == 0);
}

TEST_CASE("a preview and a key on the same track do not end each other")
{
    for (const bool keyEndsFirst : {false, true}) {
        CAPTURE(keyEndsFirst);
        Rig rig(makeNewSong());
        const auto letGo = [&](bool key) { key ? rig.engine.keyUp(track) : rig.engine.previewUp(track); };
        rig.engine.keyDown(track, Note{.pitch = Pitch{48}});
        rig.engine.previewDown(track, Note{.pitch = Pitch{67}});
        rig.levelLater();
        letGo(keyEndsFirst);
        CHECK(rig.levelLater() > 0.01f);
        letGo(!keyEndsFirst);
        CHECK(rig.levelLater() == 0);
    }
}

TEST_CASE("a preview rings on unchanged when another song is opened")
{
    Song song = makeNewSong();
    song.instruments[0].controls = {{"release", 900.0}};
    Rig closed(song), left(song);
    for (Rig* rig : {&closed, &left}) {
        rig->engine.previewDown(track, Note{});
        rig->hear(framesInStep);
        rig->engine.stop();
    }
    left.engine.setSong(std::make_shared<const Song>(makeNewSong()));
    const auto expected = closed.hear(framesInStep), heard = left.hear(framesInStep);
    CHECK(std::ranges::max(expected) > 0.01f);
    float furthest = 0;
    for (std::size_t frame = 0; frame < heard.size(); ++frame)
        furthest = std::max(furthest, std::abs(heard[frame] - expected[frame]));
    CHECK(furthest < 0.00001f);
}

TEST_CASE("the sound thread asks for no memory when its queue is full of previews")
{
    const Song song = busySong();
    const std::vector<std::function<bool(LiveEngine&, int)>> commands{
        [&](LiveEngine& engine, int) { return engine.play(startOfSong(song)); },
        [](LiveEngine& engine, int number) { return engine.previewDown(number % trackCount, Note{}); },
        [](LiveEngine& engine, int number) { return engine.previewUp(number % trackCount); },
        [](LiveEngine& engine, int number) { return engine.keyDown(number % trackCount, Note{}); },
        [](LiveEngine& engine, int) { return engine.stop(); },
    };
    std::vector<float> left(512), right(512);
    for (std::size_t kinds = 1; kinds <= commands.size(); ++kinds) {
        CAPTURE(kinds);
        Rig rig(song);
        for (int round = 0; round < 3; ++round) {
            for (std::size_t number = 0; commands[number % kinds](rig.engine, static_cast<int>(number)); ++number) {
            }
            const std::size_t before = allocationsOnThisThread();
            rig.engine.process(left.data(), right.data(), 512);
            const std::size_t allocations = allocationsOnThisThread() - before;
            CHECK(allocations == 0);
        }
    }
}

TEST_CASE("previews come from another thread than the sound")
{
    Rig rig(withoutNotesOn(track, busySong())); // So that only previews sound on that track.
    std::atomic<bool> isDone{false};
    std::thread sound([&] {
        std::vector<float> left(128), right(128);
        while (!isDone)
            rig.engine.process(left.data(), right.data(), 128);
    });
    for (int number = 0; number < 2000; ++number) {
        while (!rig.engine.hasRoomFor(2))
            std::this_thread::yield();
        rig.engine.previewDown(number % trackCount, Note{});
        rig.engine.previewUp((number + 3) % trackCount);
    }
    while (!rig.engine.settled())
        std::this_thread::yield();
    isDone = true;
    sound.join();
    CHECK(rig.engine.takeLevels().tracks[track] > 0);
}
