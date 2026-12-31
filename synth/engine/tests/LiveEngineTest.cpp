#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/model/Racks.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

/// The engine with one second of sound memory, driven by hand instead of by a sound card.
struct Rig {
    explicit Rig(const Editor& editor)
    {
        engine.prepare(48000.0, 480);
        engine.setSong(editor.snapshot());
    }

    float loudestOf(int frames)
    {
        engine.process(left.data(), right.data(), frames);
        float loudest = 0;
        for (int frame = 0; frame < frames; ++frame)
            loudest = std::max(loudest, std::abs(left[frame]));
        return loudest;
    }

    LiveEngine engine;
    std::vector<float> left = std::vector<float>(48000);
    std::vector<float> right = std::vector<float>(48000);
};

constexpr PatternId firstPattern{1};

bool haveSameSamples(const std::vector<float>& one, const std::vector<float>& other)
{
    return one == other;
}

} // namespace

TEST_CASE("the playhead follows play and stop")
{
    const Editor editor;
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(6000 * 3 + 1); // Three steps of 6000 samples, and into the fourth.
    CHECK(rig.engine.playhead().state == PlayState::playing);
    CHECK(rig.engine.playhead().position == PlayPosition{0, 3});

    rig.engine.stop();
    rig.loudestOf(480);
    CHECK(rig.engine.playhead().state == PlayState::stopped);
    CHECK(rig.engine.playhead().position.step == 3);
}

TEST_CASE("an edit made while playing is heard")
{
    Editor editor;
    Rig rig(editor);
    rig.engine.play({0, 0});
    CHECK(rig.loudestOf(3000) == 0.0f);
    REQUIRE(editor.apply(setSlot(0, {2, 1}, Note{})).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(rig.loudestOf(3000) == 0.0f);
    CHECK(rig.loudestOf(3000) > 0.01f);
    CHECK(rig.engine.takeLevels().tracks[2] > 0.01f);
    CHECK(rig.engine.takeLevels().tracks[2] == 0.0f);
}

TEST_CASE("the level of the song is the loudest since it was asked for, after its master volume")
{
    const auto levelAt = [](int master) {
        Editor editor;
        REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
        REQUIRE(editor.apply(setMasterVolume(Volume{master})).ok());
        Rig rig(editor);
        rig.engine.soundSlot(0, {2, 0});
        rig.loudestOf(48000); // It has faded out before the end of this block.
        const Levels levels = rig.engine.takeLevels();
        CHECK(rig.engine.takeLevels().song == 0.0f);
        CHECK(levels.song == doctest::Approx(std::max(levels.left, levels.right)));
        return levels.song;
    };
    CHECK(levelAt(100) > 0.01f);
    CHECK(levelAt(50) == doctest::Approx(levelAt(100) / 2));
}

TEST_CASE("the level of the song goes with Master when an automation note moves it")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    const auto levelInSeventhStep = [&](const Song& song) {
        Rig rig(editor);
        rig.engine.setSong(std::make_shared<const Song>(song));
        rig.engine.play({0, 0});
        rig.loudestOf(6 * 6000);
        rig.engine.takeLevels();
        rig.loudestOf(6000);
        return rig.engine.takeLevels().song;
    };
    Song song = editor.song();
    const float usual = levelInSeventhStep(song);
    CHECK(usual > 0.01f);
    song.patterns[0].automation[{3, 4}].changes = {{"master.volume", 50.0}};
    CHECK(levelInSeventhStep(song) == doctest::Approx(usual / 2));
}

TEST_CASE("the level of the song has what still fades of the song that was open before")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    rig.engine.stop();
    rig.engine.setSong(Editor().snapshot());
    rig.engine.takeLevels();
    rig.loudestOf(480);
    const Levels levels = rig.engine.takeLevels();
    CHECK(levels.song > 0.01f);
    CHECK(levels.song == doctest::Approx(levels.tracks[2]));
}

TEST_CASE("what comes out of an EQ or a filter goes to the screen only while that one is watched, also after another "
          "sample rate")
{
    Effect effect;
    SUBCASE("an EQ") { effect = Eq{}; }
    SUBCASE("a filter") { effect = TrackFilter{}; }
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, effect)).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    Rig rig(editor);
    WatchedSound& watched = rig.engine.watchedSound();
    rig.engine.play({0, 0});
    rig.loudestOf(480);
    CHECK(watched.framesHeard() == 0);
    watched.watch(4);
    rig.loudestOf(480);
    CHECK(watched.framesHeard() == 0);

    watched.watch(3);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    CHECK(watched.framesHeard() == 480);
    std::vector<float> left(480), right(480);
    watched.copyNewest({left, right});
    CHECK(std::ranges::any_of(left, [](float sample) { return std::abs(sample) > 0.01f; }));

    rig.engine.prepare(44100.0, 480);
    rig.loudestOf(480);
    CHECK(watched.framesHeard() == 960);
    watched.watch(std::nullopt);
    rig.loudestOf(480);
    CHECK(watched.framesHeard() == 960);
}

TEST_CASE("the pedals of several EQs and filters show their sound beside a large view, which goes on")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(0, TrackFilter{})).ok());
    REQUIRE(editor.apply(setEffect(3, Eq{})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, TrackFilter{})).ok());
    for (const int place : {0, 3})
        REQUIRE(editor.apply(setSend(2, place, Volume{100})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.engine.watchedSound().watch(3);
    for (const int number : {0, 3})
        rig.engine.watchedSoundOnPedal(number).watch(number);
    rig.engine.watchedSoundOnPedal(1).watch(effectPlaceCount + 1);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    CHECK(rig.engine.watchedSound().framesHeard() == 480);
    for (const int number : {0, 1, 3}) {
        CAPTURE(number);
        CHECK(rig.engine.watchedSoundOnPedal(number).framesHeard() == 480);
        std::vector<float> left(480), right(480);
        rig.engine.watchedSoundOnPedal(number).copyNewest({left, right});
        CHECK(std::ranges::any_of(left, [](float sample) { return std::abs(sample) > 0.01f; }));
    }

    rig.engine.watchedSoundOnPedal(3).watch(std::nullopt);
    rig.loudestOf(480);
    CHECK(rig.engine.watchedSoundOnPedal(3).framesHeard() == 480);
    CHECK(rig.engine.watchedSound().framesHeard() == 960);
}

TEST_CASE("nothing more goes to the screen once the watched EQ or filter is off, replaced or without a track")
{
    const std::array ends{switchEffect(3, false), setEffect(3, Delay{}), setSend(2, 3, Volume{0})};
    for (const Effect& effect : {Effect{Eq{}}, Effect{TrackFilter{}}})
        for (std::size_t end = 0; end < ends.size(); ++end) {
            CAPTURE(effect.index());
            CAPTURE(end);
            Editor editor;
            REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
            REQUIRE(editor.apply(setEffect(3, effect)).ok());
            REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
            Rig rig(editor);
            WatchedSound& watched = rig.engine.watchedSound();
            watched.watch(3);
            rig.engine.play({0, 0});
            rig.loudestOf(480);
            REQUIRE(watched.framesHeard() == 480);

            REQUIRE(editor.apply(ends[end]).ok());
            rig.engine.setSong(editor.snapshot());
            rig.loudestOf(4800);
            const std::uint64_t atTheEnd = watched.framesHeard();
            CHECK(atTheEnd > 480); // The short way out can still be heard.
            CHECK(atTheEnd < 480 + 4800);
            rig.loudestOf(4800);
            CHECK(watched.framesHeard() == atTheEnd);
        }
}

TEST_CASE("while an EQ and a filter trade places, the screen gets only the new one")
{
    const std::array both{setEffect(3, Eq{}), setEffect(3, TrackFilter{})};
    for (const std::size_t first : {0u, 1u}) {
        CAPTURE(first);
        Editor editor;
        REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
        REQUIRE(editor.apply(both[first]).ok());
        REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
        Rig rig(editor);
        WatchedSound& watched = rig.engine.watchedSound();
        watched.watch(3);
        rig.engine.play({0, 0});
        rig.loudestOf(480);
        REQUIRE(watched.framesHeard() == 480);

        REQUIRE(editor.apply(both[1 - first]).ok());
        rig.engine.setSong(editor.snapshot());
        rig.loudestOf(480);
        CHECK(watched.framesHeard() == 480 + 480); // Both can be heard in here.
        rig.loudestOf(4800);
        CHECK(watched.framesHeard() == 480 + 480 + 4800);
    }
}

TEST_CASE("how much a compressor squashes goes to the screen only while it is watched, and is 0 after a stop")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setSlot(0, {2, 8}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Compressor{.threshold = CompressorThreshold{-36},
        .release = CompressorRelease{CompressorRelease::highest}})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});

    rig.engine.watchCompressors(true);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const SquashOfPlaces first = rig.engine.takeSquash();
    CHECK(allocationsOnThisThread() == before);
    CHECK(first[3] > 1);
    for (const std::size_t place : {0u, 1u, 2u, 4u, 5u, 6u, 7u})
        CHECK(first[place] == 0);
    const SquashOfPlaces again = rig.engine.takeSquash(); // Another picture, before any new sound.
    CHECK(again[3] > 1);
    CHECK(again[3] <= first[3]);

    rig.engine.prepare(44100.0, 480);
    rig.engine.watchCompressors(false);
    rig.engine.watchCompressors(true); // So that nothing from before counts.
    rig.loudestOf(44100); // Into the next note.
    CHECK(rig.engine.takeSquash()[3] > 1);
    rig.engine.stop();
    rig.loudestOf(44100);
    rig.engine.takeSquash();
    CHECK(rig.loudestOf(480) == 0);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{}); // Its Release would take much longer.

    rig.engine.keyDown(2, Note{});
    rig.loudestOf(9600);
    CHECK(rig.engine.takeSquash()[3] > 1);
    rig.engine.watchCompressors(false);
    rig.loudestOf(480);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});
}

TEST_CASE("how far a pumper is down goes to the screen while the song plays, also when no track goes through")
{
    Editor editor;
    REQUIRE(editor.apply(setEffect(4, Pumper{.depth = PumperDepth{100}})).ok());
    Rig rig(editor);
    rig.engine.watchCompressors(true);
    const auto next = [&] {
        rig.engine.takeSquash();
        rig.loudestOf(480);
        return rig.engine.takeSquash();
    };
    CHECK(next() == SquashOfPlaces{});
    rig.engine.play({0, 0});
    const SquashOfPlaces onBeat = next();
    CHECK(onBeat[4] > 40);
    CHECK(std::ranges::count(onBeat, 0.0f) == allEffectPlaceCount - 1);
    rig.loudestOf(20000);
    CHECK(next()[4] < 0.1f); // Just before the next beat.

    rig.engine.play({0, 0});
    REQUIRE(next()[4] > 40);
    REQUIRE(editor.apply(switchEffect(4, false)).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(next() == SquashOfPlaces{});
    REQUIRE(editor.apply(switchEffect(4, true)).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(next()[4] > 10);
    rig.engine.stop();
    CHECK(next() == SquashOfPlaces{});
}

TEST_CASE("what goes through a compressor goes to the screen while that one is watched, until the last note is over")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Compressor{.threshold = CompressorThreshold{-36},
        .release = CompressorRelease{CompressorRelease::highest}})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    Rig rig(editor);
    WatchedCompressor& watched = rig.engine.watchedCompressor();
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(watched.takeNew().empty());
    watched.watch(4);
    rig.loudestOf(480);
    CHECK(watched.takeNew() == std::vector<CompressedPiece>(2)); // Nothing goes through that place.

    watched.watch(3);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    const auto pieces = watched.takeNew();
    REQUIRE(pieces.size() == 2);
    CHECK(pieces[1].before > 0.1f);
    CHECK(pieces[1].squashed > 1);
    CHECK(pieces[1].after < pieces[1].before);

    rig.engine.prepare(44100.0, 480);
    rig.loudestOf(4410);
    CHECK(watched.takeNew().size() == 19); // The twentieth needs a few frames more.
    rig.engine.stop();
    rig.loudestOf(44100);
    watched.takeNew();
    CHECK(rig.loudestOf(4410) == 0);
    CHECK(watched.takeNew().empty()); // Its Release would take much longer.

    rig.engine.keyDown(2, Note{});
    rig.loudestOf(4410);
    CHECK(watched.takeNew().size() > 15);
    watched.watch(std::nullopt);
    rig.loudestOf(4410);
    CHECK(watched.takeNew().empty());
}

TEST_CASE("what goes through an EQ and a compressor on Master goes to the screen as well, in the places after the rack")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setMasterEffect(0, Eq{})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Compressor{.threshold = CompressorThreshold{-36}})).ok());
    Rig rig(editor);
    WatchedSound& tones = rig.engine.watchedSound();
    WatchedCompressor& pieces = rig.engine.watchedCompressor();
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(tones.framesHeard() == 0);
    CHECK(pieces.takeNew().empty());

    tones.watch(effectPlaceCount);
    pieces.watch(effectPlaceCount + 1);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    CHECK(tones.framesHeard() == 480);
    std::vector<float> left(480), right(480);
    tones.copyNewest({left, right});
    CHECK(std::ranges::any_of(left, [](float sample) { return std::abs(sample) > 0.01f; }));
    const auto heard = pieces.takeNew();
    REQUIRE(heard.size() == 2);
    CHECK(heard[1].before > 0.1f);
    CHECK(heard[1].squashed > 1);
    CHECK(heard[1].after < heard[1].before);
}

TEST_CASE("how loud a reverb is goes to the screen only while it is watched, and follows its tail after a stop")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Reverb{})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeReverbLoudness() == LoudnessOfPlaces{});

    rig.engine.watchReverbs(true);
    CHECK(rig.engine.takeReverbLoudness() == LoudnessOfPlaces{});
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const LoudnessOfPlaces first = rig.engine.takeReverbLoudness();
    CHECK(allocationsOnThisThread() == before);
    CHECK(first[3] > 0);
    for (const std::size_t place : {0u, 1u, 2u, 4u, 5u, 6u, 7u})
        CHECK(first[place] == 0);
    CHECK(rig.engine.takeReverbLoudness()[3] > 0); // Another picture, before any new sound.

    rig.engine.stop();
    rig.loudestOf(24000);
    rig.engine.takeReverbLoudness();
    rig.loudestOf(480);
    const float tail = rig.engine.takeReverbLoudness()[3];
    CHECK(tail > 0);
    rig.loudestOf(48000);
    rig.engine.takeReverbLoudness();
    rig.loudestOf(480);
    CHECK(rig.engine.takeReverbLoudness()[3] < tail / 2);
    for (int second = 0; second < 5; ++second)
        rig.loudestOf(48000);
    rig.engine.takeReverbLoudness();
    CHECK(rig.engine.takeReverbLoudness() == LoudnessOfPlaces{});
}

TEST_CASE("what goes into a delay goes to the screen while that one is watched, until its last echo is over")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Delay{.left = EchoSteps{8}, .right = EchoSteps{8}, .repeats = Repeats{0}})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    Rig rig(editor);
    WatchedSends& watched = rig.engine.watchedSends();
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(watched.takeNew().empty());

    watched.watch(3);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    const auto pieces = watched.takeNew();
    REQUIRE(pieces.size() == 2);
    CHECK(pieces[1].left > 0.1f);
    CHECK(pieces[1].right > 0.1f);

    rig.engine.stop();
    rig.loudestOf(24000);
    watched.takeNew();
    CHECK(rig.loudestOf(12000) == 0); // The note is over, and its echo comes a second after it.
    CHECK(watched.takeNew() == std::vector<SentPiece>(50, SentPiece{.stepSeconds = 0.125f}));
    CHECK(rig.loudestOf(24000) > 0);
    for (int second = 0; second < 3; ++second)
        rig.loudestOf(48000);
    watched.takeNew();
    CHECK(rig.loudestOf(4800) == 0);
    CHECK(watched.takeNew().empty());

    rig.engine.keyDown(2, Note{});
    rig.loudestOf(4800);
    CHECK(watched.takeNew().size() == 20);
    watched.watch(std::nullopt);
    rig.loudestOf(4800);
    CHECK(watched.takeNew().empty());
}

TEST_CASE("what goes into a delay of Master goes to the screen, also when no track sends anything")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Delay{})).ok());
    REQUIRE(editor.apply(setMasterEffect(3, Delay{})).ok());
    Rig rig(editor);
    WatchedSends& watched = rig.engine.watchedSends();
    watched.watch(3);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(watched.takeNew() == std::vector<SentPiece>(20, SentPiece{.stepSeconds = 0.125f}));

    watched.watch(effectPlaceCount + 3);
    rig.loudestOf(4800);
    const auto pieces = watched.takeNew();
    REQUIRE(pieces.size() == 20);
    CHECK(std::ranges::max(pieces, {}, &SentPiece::left).left > 0.1f);
}

TEST_CASE("with what goes into a delay, the screen gets how long a step is at every speed and sample rate")
{
    Editor editor;
    REQUIRE(editor.apply(setEffect(3, Delay{})).ok());
    Rig rig(editor);
    WatchedSends& watched = rig.engine.watchedSends();
    watched.watch(3);
    const auto stepNow = [&] {
        rig.engine.keyDown(2, Note{}); // Or the song, which stands still, would soon rest.
        rig.loudestOf(4800);
        const auto pieces = watched.takeNew();
        REQUIRE_FALSE(pieces.empty());
        return pieces.back().stepSeconds;
    };
    CHECK(stepNow() == doctest::Approx(0.125));
    rig.engine.setHalfSpeed(true);
    CHECK(stepNow() == doctest::Approx(0.25));
    REQUIRE(editor.apply(setTempo(Tempo{60})).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(stepNow() == doctest::Approx(0.5));
    rig.engine.prepare(96000.0, 480);
    CHECK(stepNow() == doctest::Approx(0.5));
    rig.engine.setHalfSpeed(false);
    CHECK(stepNow() == doctest::Approx(0.25));
}

TEST_CASE("the screen gets what a compressor and a reverb on Master do, in the places after those of the rack")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Compressor{.threshold = CompressorThreshold{-36}})).ok());
    REQUIRE(editor.apply(setMasterEffect(3, Reverb{})).ok());
    Rig rig(editor);
    rig.engine.watchCompressors(true);
    rig.engine.watchReverbs(true);
    rig.engine.play({0, 0});
    rig.loudestOf(4800); // The reverb begins after its Gap.
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    const SquashOfPlaces squash = rig.engine.takeSquash();
    CHECK(squash[effectPlaceCount + 1] > 1);
    CHECK(std::ranges::count(squash, 0.0f) == allEffectPlaceCount - 1);
    const LoudnessOfPlaces loudness = rig.engine.takeReverbLoudness();
    CHECK(loudness[effectPlaceCount + 3] > 0);
    CHECK(std::ranges::count(loudness, 0.0f) == allEffectPlaceCount - 1);
}

TEST_CASE("the screen gets how loud an amp is, in the rack and on Master, and nothing while it is off")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Amp{})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Amp{})).ok());
    Rig rig(editor);
    rig.engine.watchReverbs(true);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(allocationsOnThisThread() == before);
    const LoudnessOfPlaces loudness = rig.engine.takeReverbLoudness();
    CHECK(loudness[3] > 0);
    CHECK(loudness[effectPlaceCount + 1] > 0);
    CHECK(std::ranges::count(loudness, 0.0f) == allEffectPlaceCount - 2);

    REQUIRE(editor.apply(switchEffect(3, false)).ok());
    REQUIRE(editor.apply(switchMasterEffect(1, false)).ok());
    rig.engine.setSong(editor.snapshot());
    rig.loudestOf(4800);
    rig.engine.takeReverbLoudness(); // Of the time before.
    rig.loudestOf(4800);
    CHECK(rig.engine.takeReverbLoudness() == LoudnessOfPlaces{});
}

TEST_CASE("the screen gets what a compressor and a reverb of four tracks do, in the places of these four")
{
    Editor editor;
    const int first = firstPlaceOf(rackOfGroup(1));
    REQUIRE(editor.apply(setSlot(0, {5, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffectAt(first + 1, Compressor{.threshold = CompressorThreshold{-36}})).ok());
    REQUIRE(editor.apply(setEffectAt(first + 3, Reverb{})).ok());
    Rig rig(editor);
    rig.engine.watchCompressors(true);
    rig.engine.watchReverbs(true);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    const SquashOfPlaces squash = rig.engine.takeSquash();
    CHECK(squash[static_cast<std::size_t>(first) + 1] > 1);
    CHECK(std::ranges::count(squash, 0.0f) == allEffectPlaceCount - 1);
    const LoudnessOfPlaces loudness = rig.engine.takeReverbLoudness();
    CHECK(loudness[static_cast<std::size_t>(first) + 3] > 0);
    CHECK(std::ranges::count(loudness, 0.0f) == allEffectPlaceCount - 1);

    REQUIRE(editor.apply(setEffectAt(first + 1, NoEffect{})).ok()); // The needle goes back, though no other effect...
    REQUIRE(editor.apply(setEffectAt(first + 3, NoEffect{})).ok()); // ...is there any more.
    rig.engine.setSong(editor.snapshot());
    rig.loudestOf(480);
    rig.engine.takeSquash();
    rig.engine.takeReverbLoudness();
    rig.loudestOf(480);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});
    CHECK(rig.engine.takeReverbLoudness() == LoudnessOfPlaces{});
}

TEST_CASE("the screen gets how far a gate of four tracks is open, in its own place and in no other")
{
    Editor editor;
    const Gate soonOpen{.threshold = GateThreshold{GateThreshold::lowest}};
    for (int each = 0; each < rowCount; ++each)
        REQUIRE(editor.apply(setEffectAt(firstPlaceOf(rackOfGroup(each)) + 2, soonOpen)).ok());
    int row = 0;
    SUBCASE("tracks 1 to 4") {}
    SUBCASE("tracks 5 to 8") { row = 1; }
    SUBCASE("tracks 13 to 16") { row = 3; }
    REQUIRE(editor.apply(setSlot(0, {row * tracksInPattern + 1, 0}, Note{})).ok());
    const int place = firstPlaceOf(rackOfGroup(row)) + 2;
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeGateOpenings() == OpeningOfPlaces{}); // Nobody looks.

    rig.engine.watchGates(true);
    rig.loudestOf(480);
    const OpeningOfPlaces openings = rig.engine.takeGateOpenings();
    CHECK(openings[static_cast<std::size_t>(place)] == 1);
    CHECK(std::ranges::count(openings, 0.0f) == allEffectPlaceCount - 1);

    REQUIRE(editor.apply(switchEffectAt(place, false)).ok());
    rig.engine.setSong(editor.snapshot());
    rig.loudestOf(480);
    rig.engine.takeGateOpenings();
    rig.loudestOf(480);
    CHECK(rig.engine.takeGateOpenings() == OpeningOfPlaces{});
}

TEST_CASE("the screen gets how much a pumper on Master ducks the song, and nothing while it is off")
{
    Editor editor;
    REQUIRE(editor.apply(setMasterEffect(2, Pumper{})).ok());
    Rig rig(editor);
    rig.engine.watchCompressors(true);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeSquash()[effectPlaceCount + 2] > 1);

    REQUIRE(editor.apply(switchMasterEffect(2, false)).ok());
    rig.engine.setSong(editor.snapshot());
    rig.loudestOf(4800);
    rig.engine.takeSquash(); // Of the time before.
    rig.loudestOf(4800);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});
}

TEST_CASE("how far a gate is open goes to the screen only while it is watched, and after a stop until it is shut")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    const Gate slow{.threshold = GateThreshold{-40}, .release = GateRelease{2000}};
    REQUIRE(editor.apply(setEffect(3, slow)).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, slow)).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeGateOpenings() == OpeningOfPlaces{});

    rig.engine.watchGates(true);
    CHECK(rig.engine.takeGateOpenings() == OpeningOfPlaces{});
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const OpeningOfPlaces first = rig.engine.takeGateOpenings();
    CHECK(allocationsOnThisThread() == before);
    CHECK(first[3] == 1);
    CHECK(first[effectPlaceCount + 1] == 1);
    CHECK(std::ranges::count(first, 0.0f) == allEffectPlaceCount - 2);
    CHECK(rig.engine.takeGateOpenings() == first); // Another picture, before any new sound.

    rig.engine.stop();
    for (int half = 0; half < 3; ++half)
        rig.loudestOf(24000);
    rig.engine.takeGateOpenings();
    rig.loudestOf(480);
    const float shutting = rig.engine.takeGateOpenings()[3];
    CHECK(shutting > 0);
    CHECK(shutting < 1);
    for (int second = 0; second < 3; ++second)
        rig.loudestOf(48000);
    rig.engine.takeGateOpenings();
    CHECK(rig.engine.takeGateOpenings() == OpeningOfPlaces{});
}

TEST_CASE("the screen gets where Wobble has the cutoff of a filter, and after a stop where the settings say")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    const TrackFilter swinging{
        .wobble = Wobble{50}, .shape = TrackFilter::Shape::square, .steps = WobbleSteps{2}}; // High for a step.
    REQUIRE(editor.apply(setEffect(3, swinging)).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, TrackFilter{.cutoff = Cutoff{3000}})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.cutoffsNow() == CutoffOfPlaces{}); // Nobody looks.

    rig.engine.watchCutoffs(true);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const CutoffOfPlaces high = rig.engine.cutoffsNow();
    CHECK(allocationsOnThisThread() == before);
    CHECK(high[3] == doctest::Approx(4000).epsilon(0.001));
    CHECK(high[effectPlaceCount + 1] == doctest::Approx(3000).epsilon(0.001));
    CHECK(std::ranges::count(high, 0.0f) == allEffectPlaceCount - 2);
    CHECK(rig.engine.cutoffsNow() == high); // Another picture, before any new sound.
    rig.loudestOf(6000);
    CHECK(rig.engine.cutoffsNow()[3] == doctest::Approx(250).epsilon(0.001));

    rig.engine.stop();
    for (int second = 0; second < 6; ++second)
        rig.loudestOf(48000);
    CHECK(rig.engine.cutoffsNow()[3] == doctest::Approx(1000).epsilon(0.001));

    REQUIRE(editor.apply(switchEffectAt(3, false)).ok());
    rig.engine.setSong(editor.snapshot());
    rig.loudestOf(480);
    CHECK(rig.engine.cutoffsNow()[3] == 0);
}

TEST_CASE("a key after a pause begins a new wave of Wobble, however long the pause was")
{
    Editor editor;
    const TrackFilter swinging{.wobble = Wobble{100}, .sync = false, .speed = WobbleSpeed{40}}; // 2.5 s for a wave.
    REQUIRE(editor.apply(setMasterEffect(0, swinging)).ok());
    Rig rig(editor);
    rig.engine.watchCutoffs(true);
    const auto afterKey = [&] {
        rig.engine.keyDown(0, Note{});
        rig.loudestOf(24000);
        const float cutoff = rig.engine.cutoffsNow()[effectPlaceCount];
        rig.engine.keyUp(0);
        return cutoff;
    };
    const float first = afterKey();
    CHECK(first > 4000);
    for (const int seconds : {3, 4}) {
        CAPTURE(seconds);
        for (int second = 0; second < seconds; ++second)
            rig.loudestOf(48000);
        CHECK(afterKey() == doctest::Approx(first).epsilon(0.001));
    }
}

TEST_CASE("how loud the sound is that goes into a delay goes to the screen while watched, and ends with the notes")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Delay{})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Delay{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeIntoDelays() == LoudnessIntoDelays{});

    rig.engine.watchIntoDelays(true);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const LoudnessIntoDelays first = rig.engine.takeIntoDelays();
    CHECK(allocationsOnThisThread() == before);
    for (const auto& side : {first.left, first.right}) {
        CHECK(side[3] > 0.01f);
        CHECK(side[effectPlaceCount + 1] > 0.01f);
        CHECK(std::ranges::count(side, 0.0f) == allEffectPlaceCount - 2);
    }

    rig.engine.stop();
    for (int second = 0; second < 6; ++second)
        rig.loudestOf(48000);
    rig.engine.takeIntoDelays();
    CHECK(rig.engine.takeIntoDelays().left[3] == 0);
}

TEST_CASE("how loud the sound is that goes into a Tube drive goes to the screen while it is watched, and ends with it")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, TubeDrive{})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, TubeDrive{})).ok());
    const int ofFirstFour = firstPlaceOf(rackOfGroup(0)) + 2;
    REQUIRE(editor.apply(setEffectAt(ofFirstFour, TubeDrive{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeLoudnessIn() == LoudnessIntoPlaces{});

    rig.engine.watchLoudnessIn(true);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const LoudnessIntoPlaces first = rig.engine.takeLoudnessIn();
    CHECK(allocationsOnThisThread() == before);
    CHECK(first[3] > 0.01f);
    CHECK(first[effectPlaceCount + 1] > 0.01f);
    CHECK(first[static_cast<std::size_t>(ofFirstFour)] > 0.01f);
    CHECK(std::ranges::count(first, 0.0f) == allEffectPlaceCount - 3);
    CHECK(rig.engine.takeLoudnessIn() == first); // Another picture, before any new sound.

    rig.engine.stop();
    for (int second = 0; second < 6; ++second)
        rig.loudestOf(48000);
    rig.engine.takeLoudnessIn();
    CHECK(rig.engine.takeLoudnessIn() == LoudnessIntoPlaces{});
}

TEST_CASE("Astro-Matic sees only sound routed into a live flanger")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Flanger{})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Flanger{})).ok());
    REQUIRE(editor.apply(setMasterEffect(2, Flanger{.isOn = false})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeLoudnessIn() == LoudnessIntoPlaces{});

    rig.engine.watchLoudnessIn(true);
    const auto before = allocationsOnThisThread();
    rig.engine.watchFlangerSweeps(true);
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const auto levels = rig.engine.takeLoudnessIn();
    CHECK(allocationsOnThisThread() == before);
    CHECK(levels[3] > 0.01f);
    CHECK(levels[effectPlaceCount + 1] > 0.01f);
    CHECK(std::ranges::count(levels, 0.0f) == allEffectPlaceCount - 2);
    const auto sweeps = rig.engine.flangerSweepsNow();
    CHECK(sweeps[3] > 0);
    CHECK(sweeps[effectPlaceCount + 1] > 0);
    CHECK(sweeps[effectPlaceCount + 2] == 0);
    rig.loudestOf(4800);
    CHECK(rig.engine.flangerSweepsNow()[3] > sweeps[3]);
    rig.engine.watchFlangerSweeps(false);
    CHECK(rig.engine.flangerSweepsNow() == FlangerSweeps{});
}

TEST_CASE("The Bubbler sees the input of enabled Vinyl places only while watched")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Vinyl{})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Vinyl{})).ok());
    REQUIRE(editor.apply(setMasterEffect(2, Vinyl{.isOn = false})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.takeLoudnessIn() == LoudnessIntoPlaces{});

    rig.engine.watchLoudnessIn(true);
    const auto before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    const auto levels = rig.engine.takeLoudnessIn();
    CHECK(allocationsOnThisThread() == before);
    CHECK(levels[3] > 0.01f);
    CHECK(levels[effectPlaceCount + 1] > 0.01f);
    CHECK(std::ranges::count(levels, 0.0f) == allEffectPlaceCount - 2);
}

TEST_CASE("the round of each pumper goes to the screen while it is watched, and ends with the song")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Pumper{})).ok());
    REQUIRE(editor.apply(setEffect(5, Pumper{.sidechain = Sidechain{3}})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Pumper{})).ok());
    const int ofFirstFour = firstPlaceOf(rackOfGroup(0)) + 2;
    REQUIRE(editor.apply(setEffectAt(ofFirstFour, Pumper{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    CHECK(rig.engine.roundIn(3) == WatchedRound::Seen{});

    rig.engine.watchRounds(true);
    const std::size_t before = allocationsOnThisThread();
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    rig.engine.roundIn(3);
    CHECK(allocationsOnThisThread() == before);
    for (const std::size_t place : {std::size_t{3}, std::size_t{effectPlaceCount + 1},
             static_cast<std::size_t>(ofFirstFour)}) {
        CAPTURE(place);
        const WatchedRound::Seen round = rig.engine.roundIn(place);
        CHECK(round.share.value() == doctest::Approx(5280.0 / 24000).epsilon(0.01));
        CHECK(round.seconds == doctest::Approx(0.5));
        CHECK(std::ranges::max(round.loudness) > 0.01f);
    }
    CHECK(rig.engine.roundIn(4) == WatchedRound::Seen{});
    rig.engine.play({0, 0});
    rig.engine.process(rig.left.data(), rig.right.data(), 480);
    CHECK(rig.engine.roundIn(5).hits == 1);
    CHECK(rig.engine.roundIn(3).hits == 0);

    Editor other;
    REQUIRE(other.apply(setEffect(3, Pumper{})).ok());
    rig.engine.setSong(other.snapshot());
    rig.loudestOf(480);
    CHECK(rig.engine.roundIn(3).share.has_value());
    CHECK(std::ranges::max(rig.engine.roundIn(3).loudness) == 0); // Nothing of the song before.
    CHECK(rig.engine.roundIn(effectPlaceCount + 1) == WatchedRound::Seen{});
}

TEST_CASE("the first picture after another song has opened shows nothing of the one before")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {2, 0}, Note{})).ok());
    REQUIRE(editor.apply(setEffect(3, Reverb{})).ok());
    REQUIRE(editor.apply(setEffect(4, Compressor{.threshold = CompressorThreshold{-36}})).ok());
    REQUIRE(editor.apply(setSend(2, 3, Volume{100})).ok());
    REQUIRE(editor.apply(setSend(2, 4, Volume{100})).ok());
    REQUIRE(editor.apply(setMasterEffect(0, Gate{.threshold = GateThreshold{-60}})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, TubeDrive{})).ok());
    Rig rig(editor);
    rig.engine.watchReverbs(true);
    rig.engine.watchCompressors(true);
    rig.engine.watchGates(true);
    rig.engine.watchLoudnessIn(true);
    rig.engine.play({0, 0});
    rig.loudestOf(4800);
    REQUIRE(rig.engine.takeReverbLoudness()[3] > 0);
    REQUIRE(rig.engine.takeSquash()[4] > 0);
    REQUIRE(rig.engine.takeGateOpenings()[effectPlaceCount] == 1);
    REQUIRE(rig.engine.takeLoudnessIn()[effectPlaceCount + 1] > 0);
    rig.loudestOf(480);

    Editor other;
    REQUIRE(other.apply(setEffect(3, Reverb{})).ok());
    REQUIRE(other.apply(setEffect(4, Compressor{.threshold = CompressorThreshold{-36}})).ok());
    REQUIRE(other.apply(setMasterEffect(0, Gate{.threshold = GateThreshold{-60}})).ok());
    REQUIRE(other.apply(setMasterEffect(1, TubeDrive{})).ok());
    rig.engine.setSong(other.snapshot());
    rig.loudestOf(480);
    CHECK(rig.engine.takeReverbLoudness() == LoudnessOfPlaces{});
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});
    CHECK(rig.engine.takeGateOpenings() == OpeningOfPlaces{});
    CHECK(rig.engine.takeLoudnessIn() == LoudnessIntoPlaces{});
}

TEST_CASE("a slot can be heard while stopped, for one beat")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {0, 9}, Note{})).ok());
    Rig rig(editor);
    rig.engine.soundSlot(0, {0, 9});
    CHECK(rig.loudestOf(24000) > 0.01f);
    rig.loudestOf(4800); // The fade-out.
    CHECK(rig.loudestOf(4800) == 0.0f);
    CHECK(rig.engine.playhead().state == PlayState::stopped);
}

namespace {

/// Notes in steps 10 and 20 of tracks 1 and 3. Tells which tracks can be heard.
struct TouchRig {
    TouchRig()
    {
        for (const int track : {0, 2})
            for (const int step : {9, 19})
                REQUIRE(editor.apply(setSlot(0, {track, step}, Note{})).ok());
        rig.engine.setSong(editor.snapshot());
    }

    /// Which tracks sound at the end of two seconds, long after a note that was let go has faded.
    std::vector<int> tracksHeard()
    {
        rig.loudestOf(48000);
        rig.loudestOf(47520);
        rig.engine.takeLevels();
        rig.loudestOf(480);
        const Levels levels = rig.engine.takeLevels();
        std::vector<int> heard;
        for (int track = 0; track < trackCount; ++track)
            if (levels.tracks[static_cast<std::size_t>(track)] > 0.0f)
                heard.push_back(track);
        return heard;
    }

    Editor editor;
    Rig rig{editor};
    LiveEngine& engine = rig.engine;
};

using Tracks = std::vector<int>;

} // namespace

TEST_CASE("a slot sounds for as long as it is held")
{
    TouchRig touch;
    touch.engine.slotDown(0, {2, 9});
    CHECK(touch.tracksHeard() == Tracks{2});
    touch.engine.slotUp({2, 9});
    CHECK(touch.tracksHeard() == Tracks{});
    CHECK(touch.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("the button of a step sounds all its notes for as long as it is held")
{
    TouchRig touch;
    touch.engine.stepDown(0, 9);
    CHECK(touch.tracksHeard() == Tracks{0, 2});
    touch.engine.stepUp(9);
    CHECK(touch.tracksHeard() == Tracks{});
}

TEST_CASE("a slot that is tapped between two blocks is still heard")
{
    TouchRig touch;
    touch.engine.slotDown(0, {0, 9});
    touch.engine.slotUp({0, 9});
    CHECK(touch.rig.loudestOf(480) > 0.01f);
    CHECK(touch.tracksHeard() == Tracks{});
}

TEST_CASE("letting go ends only what the same slot, button or key started")
{
    TouchRig touch;
    SUBCASE("a newer slot on the same track sounds on")
    {
        touch.engine.slotDown(0, {0, 9});
        touch.engine.slotDown(0, {0, 19});
        touch.engine.slotUp({0, 9});
        CHECK(touch.tracksHeard() == Tracks{0});
        touch.engine.slotUp({0, 19});
    }
    SUBCASE("a newer slot in the held step sounds on")
    {
        touch.engine.stepDown(0, 9);
        touch.engine.slotDown(0, {2, 9});
        touch.engine.stepUp(9);
        CHECK(touch.tracksHeard() == Tracks{2});
        touch.engine.slotUp({2, 9});
    }
    SUBCASE("a newer key sounds on")
    {
        touch.engine.stepDown(0, 9);
        touch.engine.keyDown(0, Note{});
        touch.engine.stepUp(9);
        CHECK(touch.tracksHeard() == Tracks{0});
        touch.engine.keyUp(0);
    }
    SUBCASE("a newer slot sounds on after the key")
    {
        touch.engine.keyDown(0, Note{});
        touch.engine.slotDown(0, {0, 9});
        touch.engine.keyUp(0);
        CHECK(touch.tracksHeard() == Tracks{0});
        touch.engine.slotUp({0, 9});
    }
    CHECK(touch.tracksHeard() == Tracks{});
}

TEST_CASE("slots and steps are silent while the song plays, and leave a held key alone")
{
    TouchRig touch;
    touch.engine.play({0, 20}); // Nothing is due for more than two seconds.
    touch.engine.keyDown(2, Note{});
    touch.engine.slotDown(0, {0, 9});
    touch.engine.slotDown(0, {2, 9});
    touch.engine.stepDown(0, 19);
    touch.engine.slotUp({2, 9});
    touch.engine.stepUp(19);
    touch.rig.loudestOf(4800);
    const Levels levels = touch.engine.takeLevels();
    CHECK(levels.tracks[0] == 0.0f);
    CHECK(levels.tracks[2] > 0.01f);
    touch.rig.loudestOf(4800);
    CHECK(touch.engine.takeLevels().tracks[2] > 0.01f);
}

TEST_CASE("a held slot sounds on when the song starts, until the song needs its track")
{
    TouchRig touch;
    touch.engine.slotDown(0, {2, 19});
    touch.engine.play({0, 7});
    touch.rig.loudestOf(6000);
    touch.engine.takeLevels();
    touch.rig.loudestOf(480);
    CHECK(touch.engine.takeLevels().tracks[2] > 0.01f);

    touch.rig.loudestOf(6000); // The song's note in step 10 has started.
    touch.engine.slotUp({2, 19});
    touch.rig.loudestOf(4800);
    touch.engine.takeLevels();
    touch.rig.loudestOf(480);
    CHECK(touch.engine.takeLevels().tracks[2] > 0.01f);
}

TEST_CASE("a tapped glide note plays as a normal one, while a glide note of the song still glides")
{
    const auto withTwoNotes = [](bool glide, const auto& sound) {
        Editor editor;
        REQUIRE(editor.apply(setSlot(0, {0, 0}, Note{.pitch = Pitch{60}})).ok());
        REQUIRE(editor.apply(setSlot(0, {0, 1}, Note{.pitch = Pitch{72}, .glide = glide})).ok());
        Rig rig(editor);
        sound(rig.engine, 0);
        rig.loudestOf(1000);
        sound(rig.engine, 1);
        rig.loudestOf(3000);
        return std::vector<float>(rig.left.begin(), rig.left.begin() + 3000);
    };
    const auto soundOfSong = [](bool glide) {
        Editor editor;
        REQUIRE(editor.apply(setSlot(0, {0, 0}, Note{.pitch = Pitch{60}})).ok());
        REQUIRE(editor.apply(setSlot(0, {0, 1}, Note{.pitch = Pitch{72}, .glide = glide})).ok());
        Rig rig(editor);
        rig.engine.play({0, 0});
        rig.loudestOf(6000 + 3000);
        return std::vector<float>(rig.left.begin(), rig.left.begin() + 9000);
    };
    SUBCASE("a slot that is held")
    {
        const auto slot = [](LiveEngine& engine, int step) { return engine.slotDown(0, {0, step}); };
        CHECK(haveSameSamples(withTwoNotes(true, slot), withTwoNotes(false, slot)));
    }
    SUBCASE("a slot that sounds for a beat")
    {
        const auto slot = [](LiveEngine& engine, int step) { return engine.soundSlot(0, {0, step}); };
        CHECK(haveSameSamples(withTwoNotes(true, slot), withTwoNotes(false, slot)));
    }
    SUBCASE("the button of a step")
    {
        const auto stepButton = [](LiveEngine& engine, int step) { return engine.stepDown(0, step); };
        CHECK(haveSameSamples(withTwoNotes(true, stepButton), withTwoNotes(false, stepButton)));
    }
    SUBCASE("a glide note of the song still glides")
    {
        CHECK_FALSE(haveSameSamples(soundOfSong(true), soundOfSong(false)));
    }
}

TEST_CASE("a slot outside the grid and a place that is gone are silent")
{
    TouchRig touch;
    CHECK(touch.engine.slotDown(0, {trackCount, 9}));
    CHECK(touch.engine.slotUp({-1, 9}));
    CHECK(touch.engine.stepDown(0, stepCount));
    CHECK(touch.engine.stepDown(99, 9));
    CHECK(touch.tracksHeard() == Tracks{});
}

TEST_CASE("a key sounds until it is let go")
{
    const Editor editor;
    Rig rig(editor);
    rig.engine.keyDown(4, Note{});
    rig.loudestOf(48000);
    CHECK(rig.loudestOf(48000) > 0.01f);
    rig.engine.keyUp(4);
    rig.loudestOf(4800);
    CHECK(rig.loudestOf(480) == 0.0f);
}

TEST_CASE("a key that is let go late does not stop the song's own note")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {4, 1}, Note{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.engine.keyDown(4, Note{.pitch = Pitch{72}});
    rig.loudestOf(6001); // The song's own note has just started.
    rig.engine.keyUp(4);
    rig.loudestOf(4800);
    CHECK(rig.loudestOf(480) > 0.01f);
}

TEST_CASE("a playhead carries the number of the last command that it shows the effect of")
{
    const Editor editor;
    Rig rig(editor);
    CHECK(rig.engine.playhead().command == 0);
    rig.engine.keyDown(4, Note{});
    rig.engine.play({0, 7});
    const auto play = rig.engine.commandsSent();
    CHECK(play == 2);
    CHECK(rig.engine.playhead().command < play);
    rig.loudestOf(1);
    CHECK(rig.engine.playhead().command == play);
    CHECK(rig.engine.playhead().state == PlayState::playing);

    rig.engine.stop();
    CHECK(rig.engine.playhead().command == play);
    rig.engine.prepare(44100, 480); // Another sound device does not count again from the start.
    CHECK(rig.engine.playhead().command == play);
    rig.loudestOf(1);
    CHECK(rig.engine.playhead().command == play + 1);
}

TEST_CASE("a playhead tells that a jump waits, until the step has ended")
{
    const Editor editor;
    Rig rig(editor);
    rig.engine.play({0, 0});
    rig.loudestOf(1);
    CHECK_FALSE(rig.engine.playhead().isJumpWaiting);
    rig.engine.jumpTo({0, 9});
    CHECK_FALSE(rig.engine.playhead().isJumpWaiting);
    rig.loudestOf(1);
    CHECK(rig.engine.playhead().isJumpWaiting);
    CHECK(rig.engine.playhead().state == PlayState::playing);
    CHECK(rig.engine.playhead().position == PlayPosition{0, 0});
    rig.loudestOf(6000);
    CHECK_FALSE(rig.engine.playhead().isJumpWaiting);
    CHECK(rig.engine.playhead().position == PlayPosition{0, 9});

    rig.engine.jumpTo({0, 3});
    rig.engine.stop();
    rig.loudestOf(1);
    CHECK_FALSE(rig.engine.playhead().isJumpWaiting);
}

TEST_CASE("the engine knows how many more commands it will accept")
{
    const Editor editor;
    Rig rig(editor);
    int accepted = 0;
    while (rig.engine.hasRoomFor(2)) {
        REQUIRE(rig.engine.keyUp(0));
        ++accepted;
    }
    CHECK(accepted > 100);
    CHECK(rig.engine.hasRoomFor(1));
    CHECK(rig.engine.keyUp(0));
    CHECK_FALSE(rig.engine.hasRoomFor(1));
    CHECK_FALSE(rig.engine.keyUp(0));
    rig.loudestOf(1);
    CHECK(rig.engine.hasRoomFor(accepted + 1));
    CHECK_FALSE(rig.engine.hasRoomFor(accepted + 2));
}

TEST_CASE("the engine is settled when the playhead shows the effect of every command")
{
    const Editor editor;
    Rig rig(editor);
    CHECK(rig.engine.settled());
    rig.engine.play({0, 7});
    rig.engine.setOptions({.loopPattern = true});
    CHECK_FALSE(rig.engine.settled());
    CHECK(rig.engine.playhead().state == PlayState::stopped);
    rig.loudestOf(1);
    CHECK(rig.engine.settled());
    CHECK(rig.engine.playhead().state == PlayState::playing);
    CHECK(rig.engine.playhead().position.step == 7);

    rig.engine.jumpTo({0, 20});
    CHECK_FALSE(rig.engine.settled());
    rig.loudestOf(1);
    CHECK(rig.engine.settled());
    CHECK(rig.engine.playhead().position.step == 7);
    rig.loudestOf(6000);
    CHECK(rig.engine.playhead().position.step == 20);
}

TEST_CASE("options can be sent while the sound device is being prepared")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {0, 1}, PatternBreak{})).ok());
    Rig rig(editor);
    rig.engine.setOptions({.loopPattern = false, .repeatSong = false});
    rig.loudestOf(1);

    std::thread device([&] { rig.engine.prepare(48000.0, 480); });
    for (int change = 0; change < 128; ++change)
        rig.engine.setOptions({.loopPattern = change % 2 == 1, .repeatSong = false});
    device.join();

    rig.engine.play({0, 0});
    rig.loudestOf(20000);
    CHECK(rig.engine.playhead().state == PlayState::playing); // The last option was to loop.

    rig.engine.prepare(48000.0, 480);
    rig.engine.play({0, 0});
    rig.loudestOf(20000);
    CHECK(rig.engine.playhead().state == PlayState::playing); // The option outlives a change of device.
}

namespace {

/// A song that has played into step index 3 when the sound card changes from 48 to 44.1 kHz.
/// A step is 6000 samples long before the change, and 5512.5 after it.
struct RateChange {
    RateChange()
    {
        for (const int step : {3, 4, 20})
            REQUIRE(editor.apply(setSlot(0, {0, step}, Note{.velocity = Velocity{30}})).ok());
        rig.engine.setSong(editor.snapshot());
        rig.engine.play({0, 0});
        rig.loudestOf(6000 * 3 + 4000);
        REQUIRE(step() == 3);
    }

    void changeRate()
    {
        rig.engine.prepare(44100.0, 480);
        rig.engine.takeLevels();
    }

    int step() const { return rig.engine.playhead().position.step; }
    bool isPlaying() const { return rig.engine.playhead().state == PlayState::playing; }

    Editor editor;
    Rig rig{editor};
};

} // namespace

TEST_CASE("a song that plays goes on after a change of sample rate, from the start of the step")
{
    RateChange change;
    change.changeRate();
    CHECK(change.isPlaying());
    CHECK(change.step() == 3);
    SUBCASE("prepared once") {}
    SUBCASE("prepared twice before the next block") { change.changeRate(); }

    CHECK(change.rig.loudestOf(5512) > 0.01f);
    CHECK(change.rig.engine.takeLevels().song > 0.01f);
    CHECK(change.step() == 3);
    change.rig.loudestOf(2);
    CHECK(change.step() == 4);
    change.rig.loudestOf(5512);
    CHECK(change.step() == 5);
}

TEST_CASE("a stopped song stays stopped where it is after a change of sample rate")
{
    RateChange change;
    change.rig.engine.stop();
    change.rig.loudestOf(4800);
    change.changeRate();
    CHECK_FALSE(change.isPlaying());
    CHECK(change.step() == 3);
    CHECK(change.rig.loudestOf(6000) == 0.0f);
    CHECK_FALSE(change.isPlaying());
    CHECK(change.step() == 3);
}

TEST_CASE("a jump that waits for the end of the step outlives a change of sample rate")
{
    RateChange change;
    change.rig.engine.jumpTo({0, 20});
    SUBCASE("noted before the change") { change.rig.loudestOf(1); }
    SUBCASE("still in the queue") {}
    change.changeRate();
    change.rig.loudestOf(5512);
    CHECK(change.step() == 3);
    change.rig.loudestOf(2);
    CHECK(change.step() == 20);
}

TEST_CASE("a group that loops outlives a change of sample rate")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = PatternBreak{}; // One step, played at two places.
    song.order.push_back(Column::with(firstPattern));
    LiveEngine engine;
    engine.prepare(48000, 480);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 1}});
    engine.play({1, 0});
    std::vector<float> sound(6000);
    engine.process(sound.data(), sound.data(), 6000);
    engine.prepare(44100, 480);
    for (int block = 0; block < 4; ++block) {
        engine.process(sound.data(), sound.data(), 6000);
        CHECK(engine.playhead().position == PlayPosition{1, 0});
    }
}

TEST_CASE("a tapped box goes on with the next step, also when an edit moves it at the same time")
{
    Song song = makeNewSong();
    song.order = inFirstRow({firstPattern, firstPattern, firstPattern});
    Rig rig{Editor()};
    rig.engine.setSong(std::make_shared<const Song>(song));
    rig.engine.play({0, 8});
    rig.loudestOf(480);

    rig.engine.jumpToPlace(2);
    song.order.insert(song.order.begin(), Column::with(firstPattern));
    rig.engine.setSong(std::make_shared<const Song>(song));
    rig.loudestOf(480);
    CHECK(rig.engine.settled());
    CHECK(rig.engine.playhead().position == PlayPosition{1, 8}); // It waits for the step to end.
    rig.loudestOf(6000);
    CHECK(rig.engine.playhead().position == PlayPosition{3, 9});
    CHECK_FALSE(rig.engine.takeRefusedJump());
}

TEST_CASE("the screen hears once about a jump that could not happen")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 4}) = PatternBreak{};
    Rig rig{Editor()};
    rig.engine.setSong(std::make_shared<const Song>(song));
    rig.engine.play({0, 0});
    rig.engine.jumpTo({0, 4});
    rig.loudestOf(480);
    CHECK_FALSE(rig.engine.takeRefusedJump()); // The break may still go before the step ends.
    rig.loudestOf(6000);
    CHECK(rig.engine.playhead().position.step == 1);
    CHECK(rig.engine.takeRefusedJump());
    CHECK_FALSE(rig.engine.takeRefusedJump());
}

TEST_CASE("commands in the queue follow after a change of sample rate")
{
    RateChange change;
    SUBCASE("stop")
    {
        change.rig.engine.stop();
        change.changeRate();
        CHECK_FALSE(change.rig.engine.settled());
        change.rig.loudestOf(1);
        CHECK(change.rig.engine.settled());
        CHECK_FALSE(change.isPlaying());
        CHECK(change.step() == 3);
        CHECK(change.rig.loudestOf(4800) == 0.0f); // The step does not start again just to be stopped.
    }
    SUBCASE("play from the step that plays")
    {
        change.rig.engine.play({0, 3});
        change.changeRate();
        change.rig.loudestOf(5512);
        CHECK(change.step() == 3);
        change.rig.loudestOf(2);
        CHECK(change.step() == 4);
    }
    SUBCASE("a key on the track of the step's own note")
    {
        change.rig.engine.keyDown(0, Note{.velocity = Velocity{127}});
        change.changeRate();
        const float key = change.rig.loudestOf(5000);
        change.rig.loudestOf(5512); // Step index 4 has the song's own quiet note.
        CHECK(key > 2 * change.rig.loudestOf(480));
    }
}

TEST_CASE("a key that is held during a change of sample rate falls silent and leaves the song alone")
{
    RateChange change;
    change.rig.engine.keyDown(0, Note{});
    change.rig.engine.keyDown(5, Note{});
    change.rig.loudestOf(480);
    REQUIRE(change.rig.engine.takeLevels().tracks[5] > 0.01f);
    change.changeRate();
    change.rig.loudestOf(480);
    CHECK(change.rig.engine.takeLevels().tracks[5] == 0.0f);

    change.rig.engine.keyUp(5);
    change.rig.engine.keyUp(0);
    change.rig.loudestOf(4000);
    CHECK(change.rig.loudestOf(480) > 0.01f); // The song's note on track 0.
}

TEST_CASE("a sounded slot is let go after exactly one beat, in blocks of any size")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {0, 9}, Note{})).ok());
    std::vector<int> lastSounds;
    for (const int blockSize : {1, 480, 511, 512, 30000}) {
        Rig rig(editor);
        rig.engine.soundSlot(0, {0, 9});
        int lastSound = 0;
        for (int start = 0; start < 30000; start += blockSize) {
            rig.loudestOf(blockSize);
            for (int frame = 0; frame < blockSize; ++frame)
                if (rig.left[frame] != 0.0f)
                    lastSound = start + frame;
        }
        lastSounds.push_back(lastSound);
    }
    CHECK(lastSounds[0] > 24000); // A beat of 24000 samples, then the fade-out.
    CHECK(lastSounds[0] < 24000 + 4800);
    CHECK(lastSounds == std::vector<int>(5, lastSounds[0]));
}

TEST_CASE("several sounded notes are all let go")
{
    Editor editor;
    for (int track = 0; track < trackCount; ++track)
        REQUIRE(editor.apply(setSlot(0, {track, 9}, Note{})).ok());
    Rig rig(editor);
    for (int track = 0; track < trackCount; ++track)
        rig.engine.soundSlot(0, {track, 9});
    for (int played = 0; played < 30000; played += 480) // One slice starts exactly where the beat ends.
        rig.loudestOf(480);
    CHECK(rig.loudestOf(480) == 0.0f);
}

TEST_CASE("a note does not come back when its instrument is undone and redone")
{
    Editor editor;
    Rig rig(editor);
    REQUIRE(editor.apply(addInstrument({.name = "Second", .isDrum = false, .controls = {}})).ok());
    rig.engine.setSong(editor.snapshot());
    rig.engine.play({0, 0});
    rig.engine.keyDown(0, Note{.instrument = InstrumentNumber{2}});
    CHECK(rig.loudestOf(4800) > 0.01f);

    editor.undo();
    rig.engine.setSong(editor.snapshot());
    rig.loudestOf(480);
    rig.engine.stop();
    rig.loudestOf(8192);
    editor.redo();
    rig.engine.setSong(editor.snapshot());
    CHECK(rig.loudestOf(4800) == 0.0f);
}

TEST_CASE("play cuts off what still rings from before")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {3, 0}, Note{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    CHECK(rig.loudestOf(4800) > 0.01f);
    rig.engine.play({0, 1});
    rig.loudestOf(240 + rig.engine.delayFrames()); // 5 ms after the command.
    CHECK(rig.loudestOf(4800) == 0.0f);
}

TEST_CASE("a jump back to the start with nothing to play lets go of every held note when the step ends")
{
    Editor editor;
    REQUIRE(editor.apply(setTempo(Tempo{40})).ok());
    REQUIRE(editor.apply(setSlot(0, {0, 0}, Note{})).ok());
    Rig rig(editor);
    rig.engine.play({0, 0});
    CHECK(rig.loudestOf(1000) > 0.01f);
    rig.engine.keyDown(1, Note{.pitch = Pitch{72}});
    rig.loudestOf(100);

    REQUIRE(editor.apply(setSlot(0, {2, 0}, PatternBreak{})).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(rig.engine.jumpTo({0, 0}));
    constexpr int stepFrames = 18000; // At 40 beats per minute.
    rig.loudestOf(stepFrames);
    rig.loudestOf(6000);
    CHECK(rig.engine.playhead().state == PlayState::nothingToPlay);
    CHECK(rig.loudestOf(480) == 0.0f);
    rig.engine.keyUp(1);

    REQUIRE(editor.apply(setSlot(0, {2, 0}, Empty{})).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(rig.engine.play({0, 0}));
    CHECK(rig.loudestOf(480) > 0.01f);
    CHECK(rig.engine.playhead().state == PlayState::playing);
}

TEST_CASE("play leaves a key alone that is held down, until the song needs its track")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(0, {3, 4}, Note{.pitch = Pitch{48}})).ok());
    REQUIRE(editor.apply(setSlot(0, {5, 0}, Note{})).ok());
    Rig rig(editor);
    const auto levelOf = [&](int track, int frames) {
        rig.engine.takeLevels();
        rig.loudestOf(frames);
        return rig.engine.takeLevels().tracks[static_cast<std::size_t>(track)];
    };
    for (const int framesHeld : {0, 1, 4800}) { // Also when both come in one callback.
        for (const bool isPlaying : {false, true}) {
            CAPTURE(framesHeld);
            CAPTURE(isPlaying);
            if (isPlaying)
                rig.engine.play({0, 0});
            rig.loudestOf(480);
            rig.engine.keyDown(3, Note{.pitch = Pitch{72}});
            if (framesHeld > 0)
                rig.loudestOf(framesHeld);
            rig.engine.play({0, 1});
            CHECK(levelOf(3, 240) > 0.0f);
            CHECK(levelOf(3, 6000 * 2) > 0.01f);
            CHECK(rig.engine.takeLevels().tracks[5] == 0.0f);

            SUBCASE("a keyUp before that lets go of it")
            {
                rig.engine.keyUp(3);
                rig.loudestOf(4800);
                CHECK(levelOf(3, 480) == 0.0f);
            }
            SUBCASE("a keyUp after that does nothing to the song's note")
            {
                rig.loudestOf(6000); // Step 5 starts in here.
                rig.engine.keyUp(3);
                rig.loudestOf(4800);
                CHECK(levelOf(3, 480) > 0.01f);
            }
            rig.engine.stop();
            rig.loudestOf(8192);
        }
    }
}

TEST_CASE("the sound thread never allocates")
{
    Editor editor;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            REQUIRE(editor.apply(setSlot(0, {track, step}, Note{.glide = step % 3 == 0})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{280})).ok());
    REQUIRE(editor.apply(setShuffle(Shuffle{100})).ok());
    Rig rig(editor);
    rig.engine.stepDown(0, 4);
    rig.engine.play({0, 0});
    rig.engine.keyDown(5, Note{});
    rig.engine.stepUp(4);

    const std::size_t before = allocationsOnThisThread();
    for (const int frames : {1, 480, 48000})
        rig.engine.process(rig.left.data(), rig.right.data(), frames);
    CHECK(allocationsOnThisThread() == before);

    editor.apply(setTempo(Tempo{40})).ok();
    CHECK(allocationsOnThisThread() > before);
}

TEST_CASE("songs and commands can be sent while another thread plays")
{
    Editor editor;
    Rig rig(editor);
    std::atomic<bool> finished{false};
    std::thread soundThread([&] {
        while (!finished)
            rig.loudestOf(64);
    });
    for (int round = 0; round < 2000; ++round) {
        const Slot slot = round % 2 == 0 ? Slot{Note{}} : Slot{Empty{}};
        REQUIRE(editor.apply(setSlot(0, {0, round / 2 % stepCount}, slot)).ok());
        rig.engine.setSong(editor.snapshot());
        if (round % 50 == 0)
            rig.engine.play({0, round % stepCount});
        CHECK(rig.engine.playhead().position.step < stepCount);
        CHECK(rig.engine.soundClock().secondsMade >= 0);
        while (const auto crossing = rig.engine.nextStepCrossing())
            CHECK(crossing->start < crossing->end);
    }
    while (!rig.engine.settled())
        std::this_thread::yield();
    finished = true;
    soundThread.join();
    CHECK(rig.engine.playhead().state == PlayState::playing);
}
