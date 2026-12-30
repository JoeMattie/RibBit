// Live-only Compare and 3-second LUFS readout for Chick (Maximizer) through LiveEngine and SongPlayer.
// Strictly live-only: never in songs, Undo, automation notes, or exports, and resets on Stop and song switch.

#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000.0;
constexpr int blockFrames = 480;
constexpr int framesToCrossfade = 1440; // 30 ms > 20 ms crossfade + lookahead.

struct Heard {
    std::vector<float> left;
    std::vector<float> right;

    double rms() const
    {
        double sum = 0;
        for (const auto* side : {&left, &right})
            for (const float sample : *side)
                sum += static_cast<double>(sample) * sample;
        return std::sqrt(sum / static_cast<double>(left.size() + right.size()));
    }

    float peak() const
    {
        float most = 0;
        for (const auto* side : {&left, &right})
            for (const float sample : *side)
                most = std::max(most, std::abs(sample));
        return most;
    }

    friend bool operator==(const Heard&, const Heard&) = default;
};

struct Player {
    explicit Player(const Song& song)
    {
        engine.prepare(sampleRate, blockFrames);
        engine.setSong(std::make_shared<const Song>(song));
    }

    Heard hear(int frames)
    {
        Heard result;
        result.left.resize(static_cast<std::size_t>(frames));
        result.right.resize(static_cast<std::size_t>(frames));
        const std::size_t before = allocationsOnThisThread();
        for (int done = 0; done < frames; done += blockFrames) {
            const int count = std::min(blockFrames, frames - done);
            engine.process(result.left.data() + done, result.right.data() + done, count);
        }
        CHECK(allocationsOnThisThread() == before);
        return result;
    }

    LiveEngine engine;
};

/// A song with a punchy percussive rhythm on track 0 so Chick noticeably limits peaks while boosting loudness.
Song songWithChickIn(Rack rack, int placeInRack, Maximizer maximizer = Maximizer{
                                                     .loudness = MaximizerLoudness{36}, // +18 dB
                                                     .ceiling = MaximizerCeiling{-12},  // -6 dBFS
                                                     .release = MaximizerRelease{100},
                                                     .isOn = true,
                                                 })
{
    Song song = makeNewSong();
    song.tempo = Tempo{140};
    song.masterVolume = Volume{80};
    song.instruments.front().controls = {{"waveform", "saw"}, {"attack", 0.0}, {"decay", 80.0}, {"sustain", 15.0},
                                         {"release", 60.0}};
    for (int step = 0; step < stepCount; step += 2)
        slotIn(song, 0, {0, step}) = Note{.pitch = Pitch{48}, .velocity = Velocity{step % 4 == 0 ? 127 : 64}};
    if (rack == Rack::master)
        song.masterEffects[static_cast<std::size_t>(placeInRack)] = maximizer;
    else
        song.trackGroups[static_cast<std::size_t>(*rowOfGroup(rack))].effects[static_cast<std::size_t>(placeInRack)]
            = maximizer;
    return song;
}

MaximizerCompare compareOf(const Song& song, Rack rack, int placeInRack)
{
    const auto place = static_cast<std::size_t>(firstPlaceOf(rack) + placeInRack);
    return {.effect = song.effectIdentities.value.at(place).tag()};
}

} // namespace

TEST_CASE("sizeof(SongPlayer) stays within the 24 KB stack budget")
{
    CHECK(sizeof(SongPlayer) <= 24 * 1024);
}

TEST_CASE("watchLufs exposes accurate lock-free 3-second short-term LUFS for active Chicks on Master and groups")
{
    for (const Rack rack : {Rack::master, Rack::group1}) {
        CAPTURE(static_cast<int>(rack));
        const int placeInRack = 1;
        const auto globalPlace = static_cast<std::size_t>(firstPlaceOf(rack) + placeInRack);
        const Song song = songWithChickIn(rack, placeInRack);
        Player player(song);
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 3.5));
        // Unwatched returns silent sentinel.
        CHECK(player.engine.lufsNow()[globalPlace] == lufsSilent);

        player.engine.watchLufs(true);
        player.hear(blockFrames);
        const float activeLufs = player.engine.lufsNow()[globalPlace];
        CHECK(activeLufs > -40.0f);
        CHECK(activeLufs < 0.0f);

        // Non-Chick places stay at lufsSilent.
        const auto otherPlace = static_cast<std::size_t>(firstPlaceOf(rack) + 2);
        CHECK(player.engine.lufsNow()[otherPlace] == lufsSilent);

        player.engine.watchLufs(false);
        CHECK(player.engine.lufsNow()[globalPlace] == lufsSilent);
    }
}

TEST_CASE("live Compare auditions loudness-matched dry audio in Master and group racks without allocations")
{
    for (const Rack rack : {Rack::master, Rack::group1}) {
        CAPTURE(static_cast<int>(rack));
        const Song song = songWithChickIn(rack, 0);
        Player wetPlayer(song);
        Player cmpPlayer(song);
        wetPlayer.engine.play({0, 0});
        cmpPlayer.engine.play({0, 0});
        // Let both run 1 second so loudness tracker warms up identically.
        wetPlayer.hear(static_cast<int>(sampleRate));
        cmpPlayer.hear(static_cast<int>(sampleRate));

        cmpPlayer.engine.setMaximizerCompare(compareOf(song, rack, 0));
        REQUIRE(cmpPlayer.engine.maximizerCompare() == compareOf(song, rack, 0));
        wetPlayer.hear(framesToCrossfade);
        cmpPlayer.hear(framesToCrossfade);

        const Heard wet = wetPlayer.hear(static_cast<int>(sampleRate * 1.5));
        const Heard cmp = cmpPlayer.hear(static_cast<int>(sampleRate * 1.5));
        REQUIRE(wet.rms() > 0.02);
        // Compare output differs from limited wet (uncompressed peaks come through) while staying loudness-matched.
        CHECK(wet != cmp);
        const double diffDb = std::abs(20.0 * std::log10(cmp.rms() / wet.rms()));
        CHECK(diffDb <= 1.5);
        CHECK(cmp.peak() > wet.peak() * 1.1f);
    }
}

TEST_CASE("Compare resets to Off automatically on Stop and on song switch")
{
    const Song song = songWithChickIn(Rack::master, 0);
    const MaximizerCompare target = compareOf(song, Rack::master, 0);

    SUBCASE("reset on Stop")
    {
        Player player(song);
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 0.5));
        player.engine.setMaximizerCompare(target);
        REQUIRE(player.engine.maximizerCompare() == target);
        player.hear(framesToCrossfade);

        player.engine.stop();
        CHECK_FALSE(player.engine.maximizerCompare().has_value());

        // Playing again after Stop sounds identical to a fresh player with Compare never touched.
        Player plain(song);
        player.hear(static_cast<int>(sampleRate * 0.5)); // Let release tail die out.
        player.engine.play({0, 0});
        plain.engine.play({0, 0});
        const Heard afterStop = player.hear(static_cast<int>(sampleRate * 0.5));
        const Heard normal = plain.hear(static_cast<int>(sampleRate * 0.5));
        CHECK(afterStop == normal);
    }

    SUBCASE("reset on opening another song via setSong")
    {
        Player player(song);
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 0.5));
        player.engine.setMaximizerCompare(target);
        REQUIRE(player.engine.maximizerCompare() == target);

        // Editing the SAME song (same identity) keeps Compare active.
        Song edited = song;
        std::get<Maximizer>(edited.masterEffects[0]).loudness = MaximizerLoudness{24};
        player.engine.setSong(std::make_shared<const Song>(edited));
        CHECK(player.engine.maximizerCompare() == target);

        // Opening a DIFFERENT song (new identity) resets Compare to Off.
        const Song other = songWithChickIn(Rack::master, 0);
        REQUIRE(other.identity.value != song.identity.value);
        player.engine.setSong(std::make_shared<const Song>(other));
        CHECK_FALSE(player.engine.maximizerCompare().has_value());
    }

    SUBCASE("reset on switching between A and B via changeSongs")
    {
        Player player(song);
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 0.5));
        player.engine.setMaximizerCompare(target);
        REQUIRE(player.engine.maximizerCompare() == target);

        player.engine.changeSongs();
        CHECK_FALSE(player.engine.maximizerCompare().has_value());
    }

    SUBCASE("reset on natural end of song when repeatSong is false")
    {
        Player player(song);
        player.engine.setOptions({.loopPattern = false, .repeatSong = false});
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 0.5));
        player.engine.setMaximizerCompare(target);
        REQUIRE(player.engine.maximizerCompare() == target);

        // Let the 1-pattern song finish playing to its end.
        player.hear(static_cast<int>(sampleRate * 3.0));
        CHECK(player.engine.playhead().state == PlayState::songEnded);
        CHECK_FALSE(player.engine.maximizerCompare().has_value());
    }
}

TEST_CASE("lufsNow decays to lufsSilent after Stop and after natural song end")
{
    const auto place = static_cast<std::size_t>(firstPlaceOf(Rack::master));

    SUBCASE("after Stop")
    {
        Player player(songWithChickIn(Rack::master, 0));
        player.engine.watchLufs(true);
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 2.0));
        const float loud = player.engine.lufsNow()[place];
        REQUIRE(loud > -40.0f);

        player.engine.stop();
        player.hear(static_cast<int>(sampleRate * 2.0));
        const float decaying = player.engine.lufsNow()[place];
        CHECK(decaying < loud - 1.0f);
        CHECK(decaying > lufsSilent);
        player.hear(static_cast<int>(sampleRate * 2.0));
        CHECK(player.engine.lufsNow()[place] == lufsSilent);
    }

    SUBCASE("after natural song end")
    {
        Player player(songWithChickIn(Rack::master, 0));
        player.engine.watchLufs(true);
        player.engine.setOptions({.loopPattern = false, .repeatSong = false});
        player.engine.play({0, 0});
        player.hear(static_cast<int>(sampleRate * 0.5));
        const float loud = player.engine.lufsNow()[place];
        REQUIRE(loud > -40.0f);

        for (int waited = 0; player.engine.playhead().state != PlayState::songEnded && waited < 5 * blockFrames;
             ++waited)
            player.hear(blockFrames);
        REQUIRE(player.engine.playhead().state == PlayState::songEnded);
        player.hear(static_cast<int>(sampleRate * 4.0));
        CHECK(player.engine.lufsNow()[place] == lufsSilent);
    }
}

TEST_CASE("without Compare or with an unknown identity, LiveEngine output is bit-identical")
{
    const Song song = songWithChickIn(Rack::master, 0);
    Player plain(song);
    Player unknown(song);
    unknown.engine.setMaximizerCompare(MaximizerCompare{.effect = Identity().tag()});
    plain.engine.play({0, 0});
    unknown.engine.play({0, 0});
    const Heard a = plain.hear(static_cast<int>(sampleRate));
    const Heard b = unknown.hear(static_cast<int>(sampleRate));
    REQUIRE(a.rms() > 0.02);
    CHECK(a == b);
}

TEST_CASE("Compare arrives even when the command inbox is full and survives sample rate change")
{
    const Song song = songWithChickIn(Rack::master, 0);
    Player player(song);
    Player plain(song);
    player.engine.play({0, 0});
    plain.engine.play({0, 0});
    player.hear(static_cast<int>(sampleRate * 0.5));
    plain.hear(static_cast<int>(sampleRate * 0.5));

    while (player.engine.keyUp(trackCount - 1)) {
    }
    const MaximizerCompare target = compareOf(song, Rack::master, 0);
    player.engine.setMaximizerCompare(target);
    CHECK(player.engine.maximizerCompare() == target);

    player.engine.prepare(44100.0, blockFrames);
    plain.engine.prepare(44100.0, blockFrames);
    player.hear(framesToCrossfade);
    plain.hear(framesToCrossfade);
    const Heard cmp = player.hear(22050);
    const Heard wet = plain.hear(22050);
    CHECK(cmp != wet);
}
