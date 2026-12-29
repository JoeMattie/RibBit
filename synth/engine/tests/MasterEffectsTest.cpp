// The effects of Master in the song that plays: whose sound they change, and that a delay there always has its memory.

#include "synth/engine/tests/TwoSongsRig.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::twosongs;

namespace {

const MasterPlaces filterAndDelay{TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{3000}}, NoEffect{},
                                 Delay{.left = EchoSteps{1}, .right = EchoSteps{2}, .volume = Volume{100}}};

Song withMaster(Song song, const MasterPlaces& effects)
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

TEST_CASE("notes for Master change their own song and nothing of the other one, whichever of them plays")
{
    const auto song = [](int pitch, int step, const ControlChanges& changes, Volume volume = Volume{10}) {
        Song made = withMaster(songWithNotes(pitch, volume), filterAndDelay);
        made.patterns[0].automation[{3, step}].changes = changes;
        return made;
    };
    // Only one of them plays at a time. So they take turns, and a key of the other one sounds beside it.
    const auto takingTurns = [](const Song& first, const Song& second) {
        Rig rig(first);
        const auto hear = [&](int steps) { rig.sound.hear(rig.engine, steps * blocksInStep); };
        rig.engine.play({0, 0});
        hear(2);
        rig.openSecond(second);
        rig.engine.keyDown(3, Note{});
        hear(3);
        rig.engine.play({0, 0});
        hear(5);
        rig.engine.changeSongs();
        rig.engine.keyDown(3, Note{});
        hear(3);
        rig.engine.play({0, 0});
        hear(6);
        return rig.sound;
    };
    const ControlChanges lower{{"master.effect.1.filter.cutoff", 400.0}, {"master.effect.3.delay.volume", 20.0}};
    const ControlChanges off{{"master.effect.1.filter.on", std::string("off")}};
    const Song first = song(40, 1, lower), second = song(60, 8, off);
    const Song firstUnheard = song(40, 1, {}, Volume{0}), secondUnheard = song(60, 8, {}, Volume{0});
    const Sound onlyFirst = takingTurns(first, secondUnheard), onlySecond = takingTurns(firstUnheard, second);
    REQUIRE(onlyFirst != takingTurns(song(40, 1, {}), secondUnheard));
    REQUIRE(onlySecond != takingTurns(firstUnheard, song(60, 8, {})));
    CHECK(takingTurns(first, second) == sumOf(onlyFirst, onlySecond));
}

TEST_CASE("the last note of a song that is left keeps the effects of its Master")
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"release", 2000.0}};
    slotIn(song, 0, {0, 0}) = Note{};
    song.masterVolume = Volume{20};
    song.masterEffects = {Compressor{.threshold = CompressorThreshold{-36}},
                          TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{2000}}};
    SUBCASE("a compressor and a filter") {}
    SUBCASE("a tube drive")
    {
        song.masterEffects = {
            TubeDrive{.drive = TubeDriveAmount{80}, .volume = TubeDriveVolume{TubeDriveVolume::lowest}}};
    }
    SUBCASE("an amp")
    {
        song.masterEffects = {Amp{.gain = AmpGain{80}, .volume = AmpVolume{AmpVolume::lowest}}};
    }
    SUBCASE("a crusher") { song.masterEffects = {Crusher{.volume = CrusherVolume{CrusherVolume::lowest}}}; }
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

TEST_CASE("an effect on Master goes by the song exactly as one that the only track goes through")
{
    Pumper pumper{.steps = PumperSteps{3}, .depth = PumperDepth{100}, .shift = PumperShift{-15}};
    Tremolo tremolo{.steps = TremoloSteps{3}, .depth = TremoloDepth{100}};
    Effect effect;
    SUBCASE("a pumper with Sync") { effect = pumper; }
    SUBCASE("a pumper without Sync")
    {
        pumper.sync = false;
        effect = pumper;
    }
    SUBCASE("a tremolo with Sync") { effect = tremolo; }
    SUBCASE("a tremolo without Sync")
    {
        tremolo.sync = false;
        effect = tremolo;
    }
    SUBCASE("a filter with Wobble") { effect = TrackFilter{.wobble = Wobble{60}, .steps = WobbleSteps{3}}; }
    SUBCASE("a filter with a long sweep") { effect = TrackFilter{.wobble = Wobble{60}, .steps = WobbleSteps{64}}; }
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
    ofTrack.effects[1] = effect;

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
    CHECK(course(withMaster(dry, {NoEffect{}, NoEffect{}, effect})) == expected);
}

TEST_CASE("the effects of Master leave the metronome alone")
{
    const auto clicks = [](const MasterPlaces& effects) {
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
    MasterPlaces effects = filterAndDelay;
    SUBCASE("a compressor")
    {
        effects[3] = Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}};
    }
    SUBCASE("a tube drive") { effects[3] = TubeDrive{.drive = TubeDriveAmount{80}}; }
    SUBCASE("an amp") { effects[3] = Amp{.gain = AmpGain{80}}; }
    SUBCASE("a gate") { effects[3] = Gate{.threshold = GateThreshold{-40}, .attack = GateAttack{100}}; }
    SUBCASE("a tremolo") { effects[3] = Tremolo{.steps = TremoloSteps{3}}; }
    SUBCASE("a fuzz") { effects[3] = Fuzz{.drive = FuzzDrive{80}}; }
    SUBCASE("a crusher") { effects[3] = Crusher{}; }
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
        MasterPlaces effects;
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

namespace {

constexpr Maximizer calm{.loudness = MaximizerLoudness{0}}; // It only brings a quiet song later.
constexpr int late = 144; // 3 ms.

/// The master volume comes after the maximizers, so it does not count.
Song quietBeforeMaster(int lowestPitch)
{
    Song song = songWithNotes(lowestPitch, Volume{60});
    for (TrackSettings& track : song.tracks)
        track.volume = Volume{10};
    return song;
}

std::vector<float> comingLate(std::vector<float> sound, int frames)
{
    sound.insert(sound.begin(), static_cast<std::size_t>(frames), 0);
    sound.resize(sound.size() - static_cast<std::size_t>(frames));
    return sound;
}

} // namespace

TEST_CASE("two songs stay together, however late the maximizers of each one make it")
{
    const Song first = quietBeforeMaster(40), second = quietBeforeMaster(60);
    Rig firstAlone(first), secondAlone(second);
    MasterPlaces ofFirst{}, ofSecond{};
    int frames = late;
    SUBCASE("one in the song that plays") { ofFirst[0] = calm; }
    SUBCASE("one in the other song") { ofSecond[3] = calm; }
    SUBCASE("one in each") { ofFirst[1] = ofSecond[1] = calm; }
    SUBCASE("two and one")
    {
        ofFirst[0] = ofSecond[0] = ofSecond[1] = calm;
        frames = 2 * late;
    }
    Rig both(withMaster(first, ofFirst));
    for (Rig* rig : {&firstAlone, &both}) {
        rig->engine.setMetronome(true);
        rig->engine.play({0, 0});
    }
    both.openSecond(withMaster(second, ofSecond));
    for (Rig* rig : {&secondAlone, &both})
        rig->engine.keyDown(3, Note{});
    for (Rig* rig : {&firstAlone, &secondAlone, &both})
        rig->sound.hear(rig->engine, 4 * blocksInStep);
    REQUIRE(secondAlone.sound.loudest() > 0.001f);
    CHECK((both.sound.left == comingLate(sumOf(firstAlone.sound, secondAlone.sound).left, frames)));
    CHECK(both.engine.delayFrames() == firstAlone.engine.delayFrames() + frames);
}

TEST_CASE("the click comes with the song that plays while its sound is kept, however late the other open song is")
{
    const Song playing = quietBeforeMaster(40);
    MasterPlaces ofPlaying{}, ofOther{};
    int frames = late;
    SUBCASE("a maximizer in the song that plays") { ofPlaying[0] = calm; }
    SUBCASE("one in the other song") { ofOther[3] = calm; }
    SUBCASE("one and two")
    {
        ofPlaying[0] = ofOther[0] = ofOther[1] = calm;
        frames = 2 * late;
    }
    Rig alone(playing), kept(withMaster(playing, ofPlaying));
    kept.engine.keepSound(static_cast<std::size_t>(sampleRate));
    kept.engine.prepare(sampleRate, blockFrames);
    for (Rig* rig : {&alone, &kept}) {
        rig->engine.setMetronome(true);
        rig->engine.play({0, 0});
    }
    kept.openSecond(withMaster(quietBeforeMaster(60), ofOther));
    for (Rig* rig : {&alone, &kept})
        rig->sound.hear(rig->engine, 4 * blocksInStep);
    REQUIRE(alone.sound.loudest() > 0.1f);
    CHECK((kept.sound.left == comingLate(alone.sound.left, frames)));
}

TEST_CASE("a song sounds the same up to its end after Stop with a tube drive before or after a maximizer, only later")
{
    const TubeDrive drive{.drive = TubeDriveAmount{80}};
    const auto withStop = [](const MasterPlaces& effects) {
        Rig rig(withMaster(quietBeforeMaster(50), effects));
        Sound sound = played(rig.engine);
        rig.engine.stop();
        sound.hear(rig.engine, 100 * blocksInStep);
        return sound;
    };
    const Sound plain = withStop({}), driven = withStop({drive});
    REQUIRE(driven != plain);
    REQUIRE(std::all_of(
        driven.left.end() - 100 * blockFrames, driven.left.end(), [](float sample) { return sample == 0; }));
    CHECK((withStop({drive, calm}).left == comingLate(driven.left, late)));
    CHECK((withStop({calm, drive}).left == comingLate(driven.left, late)));
}

TEST_CASE("nothing clicks when a maximizer comes or goes in one song while both sound, and then both are together")
{
    const Song first = quietBeforeMaster(40), second = quietBeforeMaster(60);
    Rig plainFirst(first), plainSecond(second), both(first);
    for (Rig* rig : {&plainFirst, &both})
        rig->engine.play({0, 0});
    both.openSecond(second);
    for (Rig* rig : {&plainSecond, &both})
        rig->engine.keyDown(3, Note{});
    const auto hear = [&](int blocks) {
        for (Rig* rig : {&plainFirst, &plainSecond, &both})
            rig->sound.hear(rig->engine, blocks);
    };
    hear(20);
    both.engine.setSong(shared(withMaster(second, {calm})));
    hear(20);
    CHECK(both.engine.delayFrames() == plainFirst.engine.delayFrames() + late);
    both.engine.setSong(shared(second));
    hear(20);
    CHECK(both.engine.delayFrames() == plainFirst.engine.delayFrames());

    const std::vector<float> expected = sumOf(plainFirst.sound, plainSecond.sound).left;
    const std::vector<float> expectedLate = comingLate(expected, late);
    const auto isSame = [&](const std::vector<float>& wanted, int fromBlock, int toBlock) {
        return std::equal(both.sound.left.begin() + fromBlock * blockFrames,
            both.sound.left.begin() + toBlock * blockFrames,
            wanted.begin() + fromBlock * blockFrames);
    };
    CHECK(isSame(expected, 0, 20));
    CHECK(isSame(expectedLate, 24, 40)); // It moves for 23 ms at most.
    CHECK(isSame(expected, 44, 60));
    const auto steepest = [](const std::vector<float>& sound) {
        float most = 0;
        for (std::size_t frame = 1; frame < sound.size(); ++frame)
            most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
        return most;
    };
    CHECK(steepest(both.sound.left) < 1.1f * steepest(expected));
}

TEST_CASE("a song with a maximizer rests like any other once its sound has gone")
{
    Rig rig(withMaster(songWithFourPatterns(), {Maximizer{}, Delay{}, Maximizer{}}));
    rig.engine.keyDown(3, Note{});
    rig.sound.hear(rig.engine, 20);
    REQUIRE(rig.sound.loudest() > 0.001f);
    rig.engine.keyUp(3);
    Sound sound;
    sound.hear(rig.engine, 1000);
    CHECK(std::all_of(
        sound.left.end() - 400 * blockFrames, sound.left.end(), [](float sample) { return sample == 0; }));
    rig.engine.keyDown(3, Note{});
    std::vector<float> left(blockFrames), right(blockFrames);
    const std::size_t before = allocationsOnThisThread();
    for (int block = 0; block < 20; ++block)
        rig.engine.process(left.data(), right.data(), blockFrames);
    CHECK(allocationsOnThisThread() == before);
    CHECK(loudestSample(left) > 0.001f);
}
