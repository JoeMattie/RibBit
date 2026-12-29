// The effects of Master in the song that plays: whose sound they change, and that a delay there always has its memory.

#include "synth/engine/tests/TwoSongsRig.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <thread>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::twosongs;

namespace {

const ChainPlaces filterAndDelay{TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{3000}}, NoEffect{},
                                 Delay{.left = EchoSteps{1}, .right = EchoSteps{2}, .volume = Volume{100}}};

Song withMaster(Song song, const ChainPlaces& effects)
{
    song.masterEffects = effects;
    return song;
}

/// What the engine makes of the song in view when that is played from its start.
Sound played(LiveEngine& engine)
{
    engine.play({0, 0});
    Sound sound;
    sound.hear(engine, 4 * blocksInStep);
    return sound;
}

float difference(const std::vector<float>& one, const std::vector<float>& other)
{
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

} // namespace

TEST_CASE("the effects of Master change the sound of their own song, and nothing of the other one")
{
    const Song first = withMaster(songWithNotes(40), filterAndDelay);
    const Song second = songWithNotes(60);
    Rig firstAlone(first), firstPlain(songWithNotes(40)), secondAlone(second), both(first);
    for (Rig* rig : {&firstAlone, &firstPlain, &both})
        rig->engine.play({0, 0});
    both.openSecond(second);
    for (Rig* rig : {&secondAlone, &both})
        rig->engine.keyDown(3, Note{});
    for (Rig* rig : {&firstAlone, &firstPlain, &secondAlone, &both})
        rig->sound.hear(rig->engine, 4 * blocksInStep);
    REQUIRE(firstAlone.sound != firstPlain.sound);
    CHECK(both.sound == sumOf(firstAlone.sound, secondAlone.sound));
}

TEST_CASE("a delay on Master has its memory, whatever comes first")
{
    const Song dry = songWithNotes(50);
    const Song song = withMaster(dry, filterAndDelay);
    Rig usual(song);
    const Sound expected = played(usual.engine);
    Rig withoutDelay(withMaster(dry, {filterAndDelay[0]}));
    REQUIRE(expected != played(withoutDelay.engine));

    LiveEngine engine;
    SUBCASE("the song comes before the sound device")
    {
        engine.setSong(shared(song));
        engine.prepare(sampleRate, blockFrames);
    }
    SUBCASE("another sample rate was there before")
    {
        engine.prepare(44100, blockFrames);
        engine.setSong(shared(song));
        engine.prepare(sampleRate, blockFrames);
    }
    SUBCASE("a person puts it in later")
    {
        engine.prepare(sampleRate, blockFrames);
        engine.setSong(shared(dry));
        engine.setSong(shared(song));
    }
    SUBCASE("it is in the second song")
    {
        engine.prepare(sampleRate, blockFrames);
        engine.setSong(shared(dry));
        engine.changeSongs();
        engine.setSong(shared(song));
    }
    SUBCASE("it is in the second song, which was there before the sound device")
    {
        engine.setSong(shared(dry));
        engine.changeSongs();
        engine.setSong(shared(song));
        engine.prepare(sampleRate, blockFrames);
    }
    CHECK(played(engine) == expected);
}

TEST_CASE("the last note of a song that is left keeps the effects of its Master")
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"release", 2000.0}};
    slotIn(song, 0, {0, 0}) = Note{};
    song.masterVolume = Volume{20};
    song.masterEffects = {Compressor{.threshold = CompressorThreshold{-36}},
                          TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{2000}}};
    const auto lastNote = [](const Song& leaving, bool isLeft) {
        Rig rig(leaving);
        rig.engine.play({0, 0});
        rig.sound.hear(rig.engine, blocksInStep);
        rig.engine.stop();
        if (isLeft)
            rig.engine.setSong(shared(songWithFourPatterns()));
        Sound sound;
        sound.hear(rig.engine, 4 * blocksInStep);
        return sound.left;
    };
    const std::vector<float> stays = lastNote(song, false);
    const float loudest = loudestSample(stays);
    REQUIRE(loudest > 0.001f);
    REQUIRE(difference(stays, lastNote(withMaster(song, {}), false)) > 0.5f * loudest);
    CHECK(difference(stays, lastNote(song, true)) < 0.01f * loudest);
}

TEST_CASE("a pumper on Master goes by the song exactly as one that the only track goes through")
{
    Pumper pumper{.steps = PumperSteps{3}, .depth = PumperDepth{100}, .shift = PumperShift{-15}};
    SUBCASE("with Sync") {}
    SUBCASE("without Sync") { pumper.sync = false; }
    Song dry = songWithFourPatterns();
    dry.effects.fill(NoEffect{});
    dry.instruments[0].controls = {{"sustain", 100.0}, {"release", 300.0}};
    for (int each = 0; each < stepCount; ++each)
        slotIn(dry, 0, {0, each}) = Note{};
    dry.masterVolume = Volume{30};
    dry.tempo = Tempo{97}; // So the steps begin somewhere in a block.
    dry.shuffle = Shuffle{37};
    dry.tracks[0].sends[1] = Volume{100};
    Song ofTrack = dry;
    ofTrack.effects[1] = pumper;

    const auto course = [&](const Song& song) {
        Rig rig(song);
        Sound& sound = rig.sound;
        rig.engine.play({0, 0});
        sound.hear(rig.engine, 5 * blocksInStep);
        rig.engine.stop();
        sound.hear(rig.engine, 3);
        rig.engine.keyDown(0, Note{});
        sound.hear(rig.engine, 2 * blocksInStep);
        rig.engine.keyUp(0);
        rig.engine.play({0, 5});
        sound.hear(rig.engine, blocksInStep + 5);
        rig.engine.setSong(shared(dry));
        sound.hear(rig.engine, 2 * blocksInStep);
        return sound;
    };
    const Sound expected = course(ofTrack);
    REQUIRE(expected != course(dry));
    CHECK(course(withMaster(dry, {NoEffect{}, NoEffect{}, pumper})) == expected);
}

TEST_CASE("the effects of Master leave the metronome alone")
{
    const auto clicks = [](const ChainPlaces& effects) {
        Rig rig(withMaster(songWithFourPatterns(), effects));
        rig.engine.setMetronome(true);
        return played(rig.engine);
    };
    const Sound plain = clicks({});
    REQUIRE(plain.loudest() > 0.01f);
    CHECK(clicks(filterAndDelay) == plain);
}

TEST_CASE("each Play out of silence sounds the same with effects on Master")
{
    ChainPlaces effects = filterAndDelay;
    effects[3] = Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}};
    Rig rig(withMaster(songWithNotes(50), effects));
    const Sound first = played(rig.engine);
    rig.engine.stop();
    rig.sound.hear(rig.engine, 100 * blocksInStep);
    CHECK(played(rig.engine) == first);
}

TEST_CASE("effects can come to Master and go while another thread plays")
{
    const Song dry = songWithNotes(50);
    Rig rig(dry);
    rig.engine.play({0, 0});
    std::atomic<bool> isOver{false};
    std::atomic<int> blocks{0};
    bool hasAllocated = false;
    std::thread sound([&] {
        std::vector<float> left(blockFrames), right(blockFrames);
        const std::size_t before = allocationsOnThisThread();
        for (; !isOver; ++blocks)
            rig.engine.process(left.data(), right.data(), blockFrames);
        hasAllocated = allocationsOnThisThread() != before;
    });
    for (std::size_t round = 0; round < 12; ++round) {
        ChainPlaces effects;
        effects[round % 4] = Delay{};
        effects[(round + 1) % 4] = Reverb{};
        rig.engine.setSong(shared(withMaster(dry, effects)));
        for (const int before = blocks; blocks < before + 3;)
            std::this_thread::yield();
    }
    isOver = true;
    sound.join();
    CHECK_FALSE(hasAllocated);
}
