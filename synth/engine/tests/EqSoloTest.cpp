// Solo for one band of an EQ, as it comes out of LiveEngine. Live only: never in a song, Undo, notes or exports.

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

constexpr double sampleRate = 48000;
constexpr int framesToChange = 960 + 96; // 20 ms, plus the limiter's 2 ms lookahead.
constexpr Note lowNote{.pitch = Pitch{36}};   // C-0 (~65 Hz), rich sawtooth harmonics.
constexpr Note highNote{.pitch = Pitch{84}};  // C-4 (~1047 Hz).

struct Heard {
    std::vector<float> left, right;

    double rms() const
    {
        double sum = 0;
        for (const auto* side : {&left, &right})
            for (const float sample : *side)
                sum += static_cast<double>(sample) * sample;
        return std::sqrt(sum / static_cast<double>(left.size() + right.size()));
    }

    friend bool operator==(const Heard&, const Heard&) = default;
};

struct Player {
    explicit Player(const Song& song)
    {
        engine.prepare(sampleRate, 480);
        engine.setSong(std::make_shared<const Song>(song));
    }

    Heard hear(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(static_cast<std::size_t>(frames));
        const std::size_t before = allocationsOnThisThread();
        engine.process(left.data(), right.data(), frames);
        CHECK(allocationsOnThisThread() == before);
        return {std::move(left), std::move(right)};
    }

    LiveEngine engine;
};

Song songWithEqIn(Rack rack, int placeInRack)
{
    Song song = makeNewSong();
    song.instruments.front().controls = {{"waveform", "sine"}, {"release", 50.0}};
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::highShelf, .frequency = EqFrequency{4000}, .gain = EqGain{-24}};
    eq.bands[1] = {.type = EqBand::Type::bell, .frequency = EqFrequency{1000}, .gain = EqGain{-24}, .q = EqQ{20}};
    eq.bands[2] = {.type = EqBand::Type::off, .frequency = EqFrequency{1000}, .gain = EqGain{12}};
    if (rack == Rack::tracks) {
        song.effects[static_cast<std::size_t>(placeInRack)] = eq;
        song.tracks[0].sends[static_cast<std::size_t>(placeInRack)] = Volume{100};
    }
    else if (rack == Rack::master)
        song.masterEffects[static_cast<std::size_t>(placeInRack)] = eq;
    else
        song.trackGroups[static_cast<std::size_t>(*rowOfGroup(rack))].effects[static_cast<std::size_t>(placeInRack)]
            = eq;
    return song;
}

EqBandSolo soloOf(const Song& song, Rack rack, int placeInRack, std::size_t band)
{
    const auto place = static_cast<std::size_t>(firstPlaceOf(rack) + placeInRack);
    return {.effect = song.effectIdentities.value.at(place).tag(), .band = band};
}

} // namespace

TEST_CASE("Solo lets only the chosen band through in FX 1-8, Master and four-track groups, before its Gain")
{
    for (const Rack rack : {Rack::tracks, Rack::group1, Rack::master}) {
        CAPTURE(static_cast<int>(rack));
        const Song song = songWithEqIn(rack, 1);
        Player player(song);
        // Band 0 is a High shelf at 4 kHz with -12 dB Gain. A 1 kHz sine is below 4 kHz, so Solo silences it.
        player.engine.setEqSolo(soloOf(song, rack, 1, 0));
        player.engine.keyDown(0, highNote);
        player.hear(framesToChange);
        const double soloHighShelf = player.hear(4800).rms();

        // Band 1 is a Bell at 1 kHz with -12 dB Gain. Solo hears it BEFORE its Gain (near full 1 kHz level).
        player.engine.setEqSolo(soloOf(song, rack, 1, 1));
        player.hear(framesToChange);
        const double soloBell = player.hear(4800).rms();

        // Band 2 is Off, so Solo does nothing (normal EQ: -12 dB Bell at 1 kHz).
        player.engine.setEqSolo(soloOf(song, rack, 1, 2));
        player.hear(framesToChange);
        const double soloOffBand = player.hear(4800).rms();

        CHECK(soloBell > soloHighShelf * 5.0);
        CHECK(soloBell > soloOffBand * 2.5); // Before its -12 dB Gain.
    }
}

TEST_CASE("tracks outside the EQ play on untouched while Solo is lit")
{
    const Song song = songWithEqIn(Rack::tracks, 2); // Only track 0 sends to FX 3.
    Player soloed(song), plain(song);
    soloed.engine.setEqSolo(soloOf(song, Rack::tracks, 2, 0));
    for (Player* each : {&soloed, &plain})
        each->engine.keyDown(1, highNote); // Track 1 sends 0% to FX 3.
    const Heard heard = plain.hear(10000);
    CHECK(heard.rms() > 0.01);
    CHECK(heard == soloed.hear(10000));
}

TEST_CASE("without Solo or with an unknown EQ identity, the engine sounds identical to the last bit")
{
    const Song song = songWithEqIn(Rack::master, 0);
    Player plain(song), unknown(song);
    unknown.engine.setEqSolo(EqBandSolo{.effect = Identity().tag(), .band = 0});
    for (Player* each : {&plain, &unknown})
        each->engine.keyDown(0, lowNote);
    const Heard heard = plain.hear(10000);
    CHECK(heard.rms() > 0.01);
    CHECK(heard == unknown.hear(10000));
}

TEST_CASE("EQ Solo arrives when the command inbox is full, and survives a change of sample rate")
{
    const Song song = songWithEqIn(Rack::master, 0);
    Player player(song);
    while (player.engine.keyUp(trackCount - 1)) {
    }
    player.engine.setEqSolo(soloOf(song, Rack::master, 0, 0)); // High shelf at 4 kHz.
    player.hear(1);
    player.engine.keyDown(0, highNote); // 1 kHz sine -> cut by High shelf Solo.
    player.hear(framesToChange);
    const double quietAt48k = player.hear(4800).rms();

    player.engine.prepare(44100, 480);
    player.engine.keyDown(0, highNote);
    player.hear(framesToChange);
    const double quietAt44k = player.hear(4410).rms();

    player.engine.setEqSolo(std::nullopt);
    player.hear(framesToChange);
    const double normalAt44k = player.hear(4410).rms();

    CHECK(normalAt44k > quietAt48k * 3.0);
    CHECK(normalAt44k > quietAt44k * 3.0);
}

TEST_CASE("watchEqs reports band reaction only while watched, and follows loud sounds over Threshold")
{
    Song song = songWithEqIn(Rack::tracks, 1);
    auto& eq = std::get<Eq>(song.effects[1]);
    eq.bands[1] = {.type = EqBand::Type::bell,
        .frequency = EqFrequency{1000},
        .gain = EqGain{-24},
        .q = EqQ{10},
        .threshold = EqThreshold{-30}};
    Player player(song);
    player.engine.keyDown(0, highNote);
    player.hear(4800);
    CHECK(player.engine.takeEqReactions()[1][1] == 0.0f); // Unwatched.

    player.engine.watchEqs(true);
    player.hear(4800);
    CHECK(player.engine.takeEqReactions()[1][1] > 0.5f);

    player.engine.keyUp(0);
    player.hear(48000);
    (void)player.engine.takeEqReactions(); // Drain the peak from before the note finished releasing.
    player.hear(4800);
    CHECK(player.engine.takeEqReactions()[1][1] < 0.05f);

    player.engine.watchEqs(false);
    CHECK(player.engine.takeEqReactions()[1][1] == 0.0f);
}
