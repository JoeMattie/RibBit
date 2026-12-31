// The rack of effects in the song file.

#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();
using Lines = std::vector<std::string>;

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string numbered(int version)
{
    return "\"formatVersion\": " + std::to_string(version);
}

OpenedSong opened(const std::string& text)
{
    auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOfSong(const Song& song)
{
    return songToText(song, rules).value();
}

} // namespace

TEST_CASE("the sample song with effects opens, and is written back as it is")
{
    const std::string text = test::songWithEffects();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));

    Song expected = opened(test::sampleSong()).song;
    expected.tracks[0].sends[0] = Volume{100};
    expected.tracks[0].sends[7] = Volume{35};
    expected.tracks[11].sends[0] = Volume{7};
    expected.effects.fill(NoEffect{});
    expected.effects[0] = Delay{EchoSteps{1}, EchoSteps{16}, Repeats{90}, HighCut{200}, Volume{100}};
    expected.effects[7] =
        Delay{EchoSteps{6}, EchoSteps{4}, Repeats{45}, HighCut{12345}, Volume{61}, DuckAmount{0}, false,
            TapeAmount{0}, false};
    CHECK(song.song == expected);
}

TEST_CASE("the usual effects have the values that all songs without a word about them were saved with")
{
    EffectPlaces always; // Never to be changed, or old songs would sound different.
    always[0] = Delay{EchoSteps{2}, EchoSteps{3}, Repeats{30}, HighCut{4000}, Volume{70}, DuckAmount{0}, false,
        TapeAmount{0}, true};
    CHECK(usualEffects() == always);
    CHECK(opened(test::sampleSong()).song.effects == always);
    CHECK(TrackSettings{}.sends == noSends);
}

TEST_CASE("a song that goes back to the usual effects and sends nothing is written as before")
{
    const Song before = opened(test::sampleSong()).song;
    Song song = opened(test::songWithEffects()).song;
    song.effects = usualEffects();
    for (TrackSettings& track : song.tracks)
        track.sends = noSends;
    CHECK(textOfSong(song) == textOfSong(before));
}

TEST_CASE("only a song that uses the effects gets the new number, so older releases open all others without a message")
{
    const Song before = opened(test::sampleSong()).song;
    CHECK(before.effects == usualEffects());
    CHECK(has(textOfSong(before), "\"formatVersion\": 2,"));
    CHECK_FALSE(has(textOfSong(before), "effects"));
    CHECK_FALSE(has(textOfSong(before), "sends"));

    Song song = before;
    SUBCASE("a send") { song.tracks[15].sends[0] = Volume{1}; }
    SUBCASE("a setting") { song.effects[0] = Delay{.repeats = Repeats{31}}; }
    SUBCASE("an effect that is off") { song.effects[0] = Delay{.isOn = false}; }
    SUBCASE("an effect that is taken out") { song.effects[0] = NoEffect{}; }
    SUBCASE("another effect") { song.effects[3] = Delay{}; }
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(effectsVersion) + ","));
    CHECK(has(text, "\"oldestReader\": 2,"));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("effects and a drawn wave in one song both come back, and it gets the newer number of the two")
{
    const Song drawn = opened(test::fileWithDrawnWaves("Sample.rib")).song;
    CHECK(has(textOfSong(drawn), numbered(songFile.drawnWaveVersion) + ","));

    Song song = drawn;
    song.tracks[2].sends[1] = Volume{55};
    song.effects[1] = Delay{.left = EchoSteps{5}, .repeats = Repeats{60}};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(effectsVersion) + ","));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
    CHECK(again.song.instruments[0].controls.at("drawn_wave") == drawn.instruments[0].controls.at("drawn_wave"));
}

TEST_CASE("an effect of a later version leaves its place empty, and the person is told")
{
    const std::string known = with(test::songWithEffects(), numbered(effectsVersion), numbered(99));
    const std::string kindOfLast = "\"place\": 8,\n      \"kind\": ";
    const OpenedSong song = opened(with(known, kindOfLast + "\"delay\"", kindOfLast + "\"shimmer\""));
    CHECK(song.song.effects[7] == Effect{NoEffect{}});
    CHECK(song.song.tracks[0].sends[7] == Volume{35});
    CHECK(song.report.newer);
    CHECK(song.report.losesParts);
    CHECK(song.report.repairs.empty());
    CHECK(song.report.newerParts.kept() == Lines{"FX 8: shimmer"});

    const OpenedSong setting = opened(with(known, "\"repeats\": 45,", "\"repeats\": 45, \"timeInMs\": 300,"));
    CHECK(std::get<Delay>(setting.song.effects[7]).repeats == Repeats{45});
    CHECK(setting.report.newerParts.kept() == Lines{"FX 8: timeInMs"});
}

TEST_CASE("effects that another program has written wrong are repaired")
{
    const std::string text = test::songWithEffects();
    const auto repairsOf = [](const OpenedSong& song) { return song.report.repairs.kept(); };

    const OpenedSong amounts =
        opened(with(text, "        100,\n        0,\n        0,", "        101,\n        \"loud\",\n        2.4,"));
    CHECK(amounts.song.tracks[0].sends[0] == Volume{100});
    CHECK(amounts.song.tracks[0].sends[1] == Volume{0});
    CHECK(amounts.song.tracks[0].sends[2] == Volume{2});
    CHECK(amounts.song.tracks[0].sends[7] == Volume{35});
    CHECK(repairsOf(amounts) == Lines{"Track 1: sends"});

    const OpenedSong tooFew = opened(with(text, "        0,\n        35\n", "        0\n"));
    CHECK(tooFew.song.tracks[0].sends[0] == Volume{100});
    CHECK(tooFew.song.tracks[0].sends[7] == Volume{0});
    CHECK(repairsOf(tooFew) == Lines{"Track 1: sends"});

    const OpenedSong tooMany = opened(with(text, "        0,\n        35\n", "        0,\n        35,\n        50\n"));
    CHECK(tooMany.song.tracks[0].sends == opened(text).song.tracks[0].sends);
    CHECK(repairsOf(tooMany) == Lines{"Track 1: sends"});

    const OpenedSong settings = opened(with(text, "\"left\": 6", "\"left\": 0"));
    CHECK(std::get<Delay>(settings.song.effects[7]).left == EchoSteps::shortest());
    CHECK(repairsOf(settings) == Lines{"FX 8: left"});
    const OpenedSong rounded = opened(with(text, "\"left\": 6", "\"left\": 0.33"));
    CHECK(std::get<Delay>(rounded.song.effects[7]).left == EchoSteps{1, 3});
    CHECK(repairsOf(rounded) == Lines{"FX 8: left"});

    const OpenedSong places = opened(with(text, "\"place\": 8", "\"place\": 1"));
    CHECK(std::get<Delay>(places.song.effects[0]).repeats == Repeats{90});
    CHECK(places.song.effects[7] == Effect{NoEffect{}});
    CHECK(repairsOf(places) == Lines{"Left out: 1 effect without a valid place of its own"});

    const OpenedSong switched = opened(with(text, "\"on\": false", "\"on\": 0"));
    CHECK(std::get<Delay>(switched.song.effects[7]).isOn);
    CHECK(repairsOf(switched) == Lines{"FX 8: on"});

    const std::string kindOfLast = "\"place\": 8,\n      \"kind\": ";
    const OpenedSong kind = opened(with(text, kindOfLast + "\"delay\"", kindOfLast + "3"));
    CHECK(kind.song.effects[7] == Effect{NoEffect{}});
    CHECK(repairsOf(kind) == Lines{"FX 8: kind"});

    const OpenedSong noList = opened(with(test::sampleSong(), "  \"master\": {", "  \"effects\": 5,\n  \"master\": {"));
    CHECK(noList.song.effects == usualEffects());
    CHECK(repairsOf(noList) == Lines{"The file: effects"});
}

TEST_CASE("a song with a reverb opens, and is written back as it is")
{
    const std::string text = test::songWithReverb();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Reverb{ReverbLength{3210}, true, ReverbGap{123}, ReverbGapSteps{7}, LowCut{345}, HighCut{6789},
            Volume{61}, DuckAmount{0}, ShimmerAmount{0}, false}});
}

TEST_CASE("only a song with a reverb gets the number of the reverb")
{
    CHECK(reverbVersion > effectsVersion);
    CHECK(songFile.version >= reverbVersion);
    Song song = opened(test::songWithEffects()).song;
    CHECK(has(textOfSong(song), numbered(effectsVersion) + ","));
    song.effects[3] = Reverb{.isOn = false};
    CHECK(has(textOfSong(song), numbered(reverbVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
}

TEST_CASE("each tenth of a step comes back from the file as it was")
{
    Song song = opened(test::songWithReverb()).song;
    for (int tenths = ReverbGapSteps::lowest; tenths <= ReverbGapSteps::highest; ++tenths) {
        song.effects[7] = Reverb{.gapSteps = ReverbGapSteps{tenths}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("the settings of a reverb that another program has written wrong are repaired")
{
    const auto check = [](const std::string& right, const std::string& wrong, const std::string& name, auto value) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithReverb(), right, wrong));
        CHECK(value(std::get<Reverb>(song.song.effects[7])));
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    const auto hasTenths = [](int tenths) {
        return [=](const Reverb& reverb) { return reverb.gapSteps.value() == tenths; };
    };
    check("\"gap_steps\": 0.7", "\"gap_steps\": 0.72", "gap_steps", hasTenths(7));
    check("\"gap_steps\": 0.7", "\"gap_steps\": 0", "gap_steps", hasTenths(1));
    check("\"gap_steps\": 0.7", "\"gap_steps\": 1e300", "gap_steps", hasTenths(20));
    check("\"gap_steps\": 0.7", "\"gap_steps\": \"half\"", "gap_steps", hasTenths(Reverb{}.gapSteps.value()));
    check("\"gap_sync\": true", "\"gap_sync\": 1", "gap_sync", [](const Reverb& reverb) { return !reverb.gapSync; });
    check("\"length_ms\": 3210", "\"length_ms\": 100", "length_ms",
        [](const Reverb& reverb) { return reverb.length == ReverbLength{ReverbLength::lowest}; });
}

TEST_CASE("each Duck comes back from the file, which has it only when it does something, and a wrong one is repaired")
{
    const std::string plain = textOfSong(opened(test::songWithReverb()).song);
    const auto withDuck = [](const Effect& effect, DuckAmount duck) {
        Effect changed = effect;
        if (auto* delay = std::get_if<Delay>(&changed))
            delay->duck = duck;
        else
            std::get<Reverb>(changed).duck = duck;
        return changed;
    };
    for (const Effect& effect : {Effect{Delay{}}, Effect{Reverb{}}}) {
        Song song = opened(plain).song;
        for (const int amount : {0, 1, 50, 100}) {
            CAPTURE(amount);
            song.effects[7] = withDuck(effect, DuckAmount{amount});
            const std::string text = textOfSong(song);
            CHECK(has(text, "\"duck\"") == (amount > 0));
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
        }
        const std::string right = "\"duck\": 100";
        for (const auto& [wrong, repaired] : {std::pair{"101", 100}, {"-1", 0}, {"\"much\"", 0}}) {
            CAPTURE(wrong);
            const OpenedSong again = opened(with(textOfSong(song), right, "\"duck\": " + std::string(wrong)));
            CHECK(again.song.effects[7] == withDuck(effect, DuckAmount{repaired}));
            CHECK(again.report.repairs.kept() == Lines{"FX 8: duck"});
        }
    }
}

TEST_CASE("Shimmer comes back from the file, which has it only when it does something, and a wrong one is repaired")
{
    Song song = opened(test::songWithReverb()).song;
    auto& reverb = std::get<Reverb>(song.effects[7]);
    for (const int amount : {0, 1, 50, 100}) {
        CAPTURE(amount);
        reverb.shimmer = ShimmerAmount{amount};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"shimmer\"") == (amount > 0));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
    const std::string right = "\"shimmer\": 100";
    for (const auto& [wrong, repaired] : {std::pair{"101", 100}, {"-1", 0}, {"\"much\"", 0}}) {
        CAPTURE(wrong);
        const OpenedSong again = opened(with(textOfSong(song), right, "\"shimmer\": " + std::string(wrong)));
        CHECK(std::get<Reverb>(again.song.effects[7]).shimmer == ShimmerAmount{repaired});
        CHECK(again.report.repairs.kept() == Lines{"FX 8: shimmer"});
    }
}

TEST_CASE("the file has Ping-pong only when it is on, and a wrong one is off")
{
    Song song = opened(test::songWithEffects()).song;
    CHECK_FALSE(has(textOfSong(song), "ping_pong"));
    song.effects[7] = Delay{.pingPong = true};
    const OpenedSong again = opened(with(textOfSong(song), "\"ping_pong\": true", "\"ping_pong\": \"yes\""));
    CHECK(again.song.effects[7] == Effect{Delay{}});
    CHECK(again.report.repairs.kept() == Lines{"FX 8: ping_pong"});
}

TEST_CASE("the file has Tape only when it does something, and a wrong one is repaired")
{
    Song song = opened(test::songWithEffects()).song;
    CHECK_FALSE(has(textOfSong(song), "\"tape\""));
    song.effects[7] = Delay{.tape = TapeAmount{40}};
    const OpenedSong again = opened(with(textOfSong(song), "\"tape\": 40", "\"tape\": 101"));
    CHECK(again.song.effects[7] == Effect{Delay{.tape = TapeAmount{100}}});
    CHECK(again.report.repairs.kept() == Lines{"FX 8: tape"});
}

TEST_CASE("a song with a filter opens, and is written back as it is, with each type")
{
    using Type = TrackFilter::Type;
    for (const auto& [type, name] : {std::pair{Type::low, "low"}, {Type::band, "band"}, {Type::high, "high"}}) {
        CAPTURE(name);
        const std::string right = "\"type\": \"" + std::string(name) + "\"";
        const std::string text = with(test::songWithFilter(), "\"type\": \"band\"", right);
        const OpenedSong song = opened(text);
        CHECK_FALSE(song.report.keepOriginal());
        CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
        CHECK(song.song.effects[7]
            == Effect{TrackFilter{.type = type, .cutoff = Cutoff{2345}, .resonance = Resonance{67}, .isOn = false}});
    }
}

TEST_CASE("only a song with a filter gets the number of the filter, also beside a reverb")
{
    CHECK(filterVersion > reverbVersion);
    CHECK(songFile.version >= filterVersion);
    Song song = opened(test::songWithReverb()).song;
    song.effects[3] = TrackFilter{.isOn = false};
    CHECK(has(textOfSong(song), numbered(filterVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(reverbVersion) + ","));
}

TEST_CASE("the settings of a filter that another program has written wrong are repaired")
{
    const auto check = [](const std::string& right, const std::string& wrong, const std::string& name,
                           const TrackFilter& expected) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithFilter(), right, wrong));
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    const TrackFilter good{
        .type = TrackFilter::Type::band, .cutoff = Cutoff{2345}, .resonance = Resonance{67}, .isOn = false};
    TrackFilter usualType = good;
    usualType.type = TrackFilter::Type::low;
    check("\"type\": \"band\"", "\"type\": \"comb\"", "type", usualType);
    check("\"type\": \"band\"", "\"type\": 1", "type", usualType);
    TrackFilter lowest = good;
    lowest.cutoff = Cutoff{Cutoff::lowest};
    check("\"cutoff\": 2345", "\"cutoff\": -5", "cutoff", lowest);
    TrackFilter highest = good;
    highest.resonance = Resonance{100};
    check("\"resonance\": 67", "\"resonance\": 101", "resonance", highest);
    TrackFilter loudest = good;
    loudest.gain = FilterGain{FilterGain::highest};
    check("\"resonance\": 67", "\"resonance\": 67, \"gain\": 30", "gain", loudest);
    check("\"resonance\": 67", "\"resonance\": 67, \"gain\": \"loud\"", "gain", good);
    check("\"resonance\": 67", "\"resonance\": 67, \"slope\": 36", "slope", good);
    check("\"resonance\": 67", "\"resonance\": 67, \"slope\": \"steep\"", "slope", good);
    TrackFilter wobbling = good;
    wobbling.wobble = Wobble{Wobble::lowest};
    check("\"resonance\": 67", "\"resonance\": 67, \"wobble\": -101", "wobble", wobbling);
    check("\"resonance\": 67", "\"resonance\": 67, \"shape\": \"saw\"", "shape", good);
    check("\"resonance\": 67", "\"resonance\": 67, \"sync\": 1", "sync", good);
    TrackFilter slow = good;
    slow.steps = WobbleSteps{128};
    check("\"resonance\": 67", "\"resonance\": 67, \"speed_steps\": 200", "speed_steps", slow);
    TrackFilter slowest = good;
    slowest.speed = WobbleSpeed{WobbleSpeed::lowest};
    check("\"resonance\": 67", "\"resonance\": 67, \"speed_hz\": 0", "speed_hz", slowest);
    TrackFilter following = good;
    following.follow = Follow{100};
    check("\"resonance\": 67", "\"resonance\": 67, \"follow\": 200", "follow", following);
    TrackFilter listening = good;
    listening.sidechain = Sidechain{trackCount};
    check("\"resonance\": 67", "\"resonance\": 67, \"sidechain\": 17", "sidechain", listening);
}

TEST_CASE("an effect gets a newer number only for what older apps do not know of it, wherever it stands")
{
    CHECK(filterGainVersion > groupEffectsVersion); // Releases without them read up to this one.
    CHECK(louderTubeDriveVersion > groupEffectsVersion);
    CHECK(sidechainVersion > eqTypesVersion);
    CHECK(std::min({duckVersion, pingPongVersion, tapeVersion, pumperSidechainVersion, pumperBassVersion,
              shimmerVersion})
        > sidechainVersion);
    CHECK(std::min({gateRangeVersion, gateSidechainVersion, filterSlopeVersion, filterWobbleVersion,
              filterFollowVersion})
        > std::max({automatedSidechainVersion, pumperBassVersion, tapeVersion, partsOfStepVersion}));
    CHECK(songFile.version
        >= std::max({filterGainVersion, louderTubeDriveVersion, sidechainVersion, duckVersion, pingPongVersion,
            tapeVersion, pumperSidechainVersion, pumperBassVersion, gateRangeVersion, gateSidechainVersion,
            shimmerVersion, filterSlopeVersion, filterWobbleVersion, filterFollowVersion}));
    const auto check = [](const Effect& effect, int number, bool isNew) {
        const Song plain = opened(test::sampleSong()).song;
        for (int rack = 0; rack < 3; ++rack) {
            CAPTURE(rack);
            Song song = plain;
            (rack == 0       ? song.effects[3]
                : rack == 1 ? song.trackGroups[2].effects[1]
                            : song.masterEffects[0]) = effect;
            const std::string text = textOfSong(song);
            CHECK(has(text, numbered(number) + ",") == isNew);
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
        }
    };
    check(TrackFilter{.gain = FilterGain{1}}, filterGainVersion, true);
    check(TrackFilter{}, filterGainVersion, false);
    check(TrackFilter{.slope = TrackFilter::Slope::of24}, filterSlopeVersion, true);
    check(TrackFilter{.gain = FilterGain{1}}, filterSlopeVersion, false);
    check(TrackFilter{.wobble = Wobble{-1}}, filterWobbleVersion, true);
    for (const auto shape : {TrackFilter::Shape::ramp, TrackFilter::Shape::square, TrackFilter::Shape::random})
        check(TrackFilter{.shape = shape}, filterWobbleVersion, true);
    check(TrackFilter{.sync = false}, filterWobbleVersion, true);
    check(TrackFilter{.speed = WobbleSpeed{777}}, filterWobbleVersion, true);
    for (int place = 0; place < WobbleSteps::count; ++place) {
        const WobbleSteps steps = WobbleSteps::at(place);
        check(TrackFilter{.steps = steps}, filterWobbleVersion, steps != WobbleSteps{4});
    }
    check(TrackFilter{.follow = Follow{-1}}, filterFollowVersion, true);
    check(TrackFilter{.sidechain = Sidechain{1}}, filterFollowVersion, true);
    check(TubeDrive{.volume = TubeDriveVolume{25}}, louderTubeDriveVersion, true);
    check(TubeDrive{.volume = TubeDriveVolume{24}}, louderTubeDriveVersion, false);
    CHECK(tubeDriveModesVersion == 31);
    CHECK(songFile.version >= tubeDriveModesVersion);
    check(TubeDrive{.cleanBass = TubeDriveBass{60}}, tubeDriveModesVersion, true);
    check(TubeDrive{.cleanBass = TubeDriveBass{500}}, tubeDriveModesVersion, true);
    check(TubeDrive{.mode = TubeDrive::Mode::tape}, tubeDriveModesVersion, true);
    check(TubeDrive{.mode = TubeDrive::Mode::transistor}, tubeDriveModesVersion, true);
    check(TubeDrive{.isOn = false, .cleanBass = TubeDriveBass{150}, .mode = TubeDrive::Mode::tape},
        tubeDriveModesVersion, true);
    check(TubeDrive{.volume = TubeDriveVolume{25}}, tubeDriveModesVersion, false);
    check(Compressor{.mix = CompressorMix{99}}, sidechainVersion, true);
    check(Compressor{.sidechain = CompressorSidechain{1}}, sidechainVersion, true);
    check(Compressor{.gain = CompressorGain{1}}, sidechainVersion, false);
    CHECK(bassCutVersion == 30);
    CHECK(autoGainVersion == 30);
    CHECK(songFile.version >= std::max(bassCutVersion, autoGainVersion));
    check(Compressor{.bassCut = CompressorBassCut{30}}, bassCutVersion, true);
    check(Compressor{.bassCut = CompressorBassCut{500}}, bassCutVersion, true);
    check(Compressor{.autoGain = true}, autoGainVersion, true);
    check(Compressor{.bassCut = CompressorBassCut{120}, .autoGain = true, .isOn = false}, bassCutVersion, true);
    check(Compressor{.mix = CompressorMix{80}}, bassCutVersion, false);
    check(Pumper{.sidechain = Sidechain{1}}, pumperSidechainVersion, true);
    check(Pumper{.bassOnly = PumperBass{60}}, pumperBassVersion, true);
    check(Pumper{.shift = PumperShift{1}}, std::min(pumperSidechainVersion, pumperBassVersion), false);
    check(Delay{.duck = DuckAmount{1}}, duckVersion, true);
    check(Delay{.repeats = Repeats{1}}, duckVersion, false);
    check(Delay{.pingPong = true, .isOn = false}, pingPongVersion, true);
    check(Delay{.left = EchoSteps{7}}, pingPongVersion, false);
    check(Delay{.tape = TapeAmount{1}}, tapeVersion, true);
    check(Delay{.duck = DuckAmount{1}, .pingPong = true, .tape = TapeAmount{100}}, tapeVersion, true);
    check(Delay{.volume = Volume{100}}, tapeVersion, false);
    check(Reverb{.duck = DuckAmount{100}, .isOn = false}, duckVersion, true);
    check(Reverb{.shimmer = ShimmerAmount{1}}, shimmerVersion, true);
    check(Reverb{.length = ReverbLength{1000}}, std::min(duckVersion, shimmerVersion), false);
    check(Gate{.range = GateRange{60}}, gateRangeVersion, true);
    check(Gate{.sidechain = Sidechain{1}}, gateSidechainVersion, true);
    check(Gate{.release = GateRelease{51}}, std::min(gateRangeVersion, gateSidechainVersion), false);
    CHECK(sweetSpotVersion > 27); // Test 67 reads up to this one, and would lose the Sweet spot.
    for (const int hertz : {AmpSweetSpot::lowest, 524, 526, AmpSweetSpot::highest})
        check(Amp{.sweetSpot = AmpSweetSpot{hertz}}, sweetSpotVersion, true);
    check(Amp{.mid = AmpMid{0}}, ampVersion, true);
    CHECK(ampModelVersion > 28); // Test 68 reads up to this one, and would lose the model.
    for (const auto model : {Amp::Model::acoustic, Amp::Model::metal, Amp::Model::bass, Amp::Model::tinyRadio})
        check(Amp{.sweetSpot = AmpSweetSpot{2000}, .model = model}, ampModelVersion, true);
    CHECK(moreAmpModelsVersion > 29); // Test 69 reads up to this one, and would lose these models.
    for (const auto model : {Amp::Model::americanClean, Amp::Model::americanTweed, Amp::Model::britishChime})
        check(Amp{.sweetSpot = AmpSweetSpot{2000}, .model = model}, moreAmpModelsVersion, true);
    CHECK(ampCabMicVersion == 31);
    CHECK(songFile.version >= ampCabMicVersion);
    for (const auto box : {Amp::Box::smallBox, Amp::Box::open, Amp::Box::wall, Amp::Box::direct})
        check(Amp{.box = box}, ampCabMicVersion, true);
    for (const auto mic : {Amp::Mic::nearRim, Amp::Mic::farCenter, Amp::Mic::farRim})
        check(Amp{.mic = mic}, ampCabMicVersion, true);
    check(Amp{.model = Amp::Model::britishChime, .isOn = false, .box = Amp::Box::wall, .mic = Amp::Mic::farRim},
        ampCabMicVersion, true);
    check(Amp{.model = Amp::Model::britishChime}, ampCabMicVersion, false);
    CHECK(partsOfStepVersion > sidechainVersion);
    CHECK(songFile.version >= partsOfStepVersion);
    for (int place = 0; place < EchoSteps::count; ++place) {
        CAPTURE(place);
        const EchoSteps time = EchoSteps::at(place);
        check(Delay{.left = time}, partsOfStepVersion, !time.isWhole());
        check(Delay{.right = time}, partsOfStepVersion, !time.isWhole());
        for (const bool sync : {true, false}) { // Speed in steps stays in the file without Sync, too.
            check(Pumper{.sync = sync, .steps = time}, partsOfStepVersion, !time.isWhole());
            check(Tremolo{.sync = sync, .steps = time}, partsOfStepVersion, !time.isWhole());
        }
    }
}

TEST_CASE("whole steps are written as they always were, and a third as the number that it is")
{
    Song song = opened(test::sampleSong()).song;
    song.effects[0] = Delay{.left = EchoSteps{5}, .right = EchoSteps{1, 3}};
    const std::string text = textOfSong(song);
    CHECK(has(text, "\"left\": 5,"));
    CHECK(has(text, "\"right\": 0.3333333333333333,"));
    song.effects[0] = Pumper{.steps = PumperSteps{8, 3}};
    song.effects[1] = Tremolo{.steps = TremoloSteps{5}};
    CHECK(has(textOfSong(song), "\"speed_steps\": 2.6666666666666665,"));
    CHECK(has(textOfSong(song), "\"speed_steps\": 5,"));
}

TEST_CASE("each half decibel of the Gain of a filter comes back from the file as it was")
{
    Song song = opened(test::songWithFilter()).song;
    for (int half = 0; half <= FilterGain::highest; ++half) {
        song.effects[7] = TrackFilter{.gain = FilterGain{half}};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"gain\"") == (half > 0)); // An older RibBit does not know the field.
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("a song with a compressor opens, and is written back as it is")
{
    const std::string text = test::songWithCompressor();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Compressor{CompressorThreshold{-23}, CompressorRatio{7}, CompressorAttack{45}, CompressorRelease{678},
            CompressorGain{15}, CompressorMix{100}, CompressorSidechain{0}, std::nullopt, false, false}});
}

TEST_CASE("only a song with a compressor gets the number of the compressor, also beside a filter")
{
    CHECK(compressorVersion > filterVersion);
    CHECK(songFile.version >= compressorVersion);
    Song song = opened(test::songWithFilter()).song;
    song.effects[3] = Compressor{.isOn = false};
    CHECK(has(textOfSong(song), numbered(compressorVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(filterVersion) + ","));
}

TEST_CASE("a song with a compressor and an EQ gets the higher number of the two")
{
    Song song = opened(test::songWithCompressor()).song;
    song.effects[3] = Eq{};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(std::max(compressorVersion, eqVersion)) + ","));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("each half of a ratio and each half decibel of a compressor comes back from the file as it was")
{
    Song song = opened(test::songWithCompressor()).song;
    for (int half = 0; half <= CompressorGain::highest; ++half) {
        song.effects[7] = Compressor{.ratio = CompressorRatio::clamped(half), .gain = CompressorGain{half}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("each Mix and each Sidechain comes back from the file, which has them only when they do something")
{
    Song song = opened(test::songWithCompressor()).song;
    const auto check = [&](int mix, int track) {
        CAPTURE(mix);
        CAPTURE(track);
        song.effects[7] = Compressor{.mix = CompressorMix{mix}, .sidechain = CompressorSidechain{track}};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"mix\"") == (mix < 100));
        CHECK(has(text, "\"sidechain\"") == (track > 0));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    };
    for (int mix = 0; mix <= CompressorMix::highest; ++mix)
        check(mix, mix % 2);
    for (int track = 0; track <= trackCount; ++track)
        check(100, track);
}

TEST_CASE("each Bass cut and Auto Gain comes back from the file, which has them only when they are on")
{
    Song song = opened(test::songWithCompressor()).song;
    const auto check = [&](std::optional<CompressorBassCut> bassCut, bool autoGain) {
        CAPTURE(bassCut.has_value());
        CAPTURE(autoGain);
        song.effects[7] = Compressor{.bassCut = bassCut, .autoGain = autoGain};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"bass_cut\"") == bassCut.has_value());
        CHECK(has(text, "\"auto_gain\"") == autoGain);
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    };
    check(std::nullopt, false);
    check(std::nullopt, true);
    for (const int hertz : {30, 80, 120, 250, 500}) {
        check(CompressorBassCut{hertz}, false);
        check(CompressorBassCut{hertz}, true);
    }
}

TEST_CASE("the settings of a compressor that another program has written wrong are repaired")
{
    const Compressor good = std::get<Compressor>(opened(test::songWithCompressor()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Compressor&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithCompressor(), right, wrong));
        Compressor expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"threshold\": -23", "\"threshold\": 1", "threshold",
        [](Compressor& compressor) { compressor.threshold = CompressorThreshold{0}; });
    check("\"ratio\": 3.5", "\"ratio\": 0", "ratio",
        [](Compressor& compressor) { compressor.ratio = CompressorRatio{CompressorRatio::lowest}; });
    check("\"ratio\": 3.5", "\"ratio\": 3.6", "ratio", [](Compressor&) {});
    check("\"ratio\": 3.5", "\"ratio\": \"4:1\"", "ratio",
        [](Compressor& compressor) { compressor.ratio = Compressor{}.ratio; });
    check("\"attack_ms\": 45", "\"attack_ms\": 0", "attack_ms",
        [](Compressor& compressor) { compressor.attack = CompressorAttack{1}; });
    check("\"release_ms\": 678", "\"release_ms\": -678", "release_ms",
        [](Compressor& compressor) { compressor.release = CompressorRelease{20}; });
    check("\"release_ms\": 678", "\"release_ms\": 5000", "release_ms",
        [](Compressor& compressor) { compressor.release = CompressorRelease{2000}; });
    check("\"gain\": 7.5", "\"gain\": 1e300", "gain",
        [](Compressor& compressor) { compressor.gain = CompressorGain{48}; });
    check("\"gain\": 7.5", "\"gain\": 7.5, \"mix\": -1", "mix",
        [](Compressor& compressor) { compressor.mix = CompressorMix{0}; });
    check("\"gain\": 7.5", "\"gain\": 7.5, \"sidechain\": \"Kick\"", "sidechain", [](Compressor&) {});
    check("\"gain\": 7.5", "\"gain\": 7.5, \"bass_cut\": 10", "bass_cut",
        [](Compressor& compressor) { compressor.bassCut = CompressorBassCut{CompressorBassCut::lowest}; });
    check("\"gain\": 7.5", "\"gain\": 7.5, \"bass_cut\": 900", "bass_cut",
        [](Compressor& compressor) { compressor.bassCut = CompressorBassCut{CompressorBassCut::highest}; });
    check("\"gain\": 7.5", "\"gain\": 7.5, \"bass_cut\": \"low\"", "bass_cut", [](Compressor&) {});
    check("\"gain\": 7.5", "\"gain\": 7.5, \"auto_gain\": \"yes\"", "auto_gain", [](Compressor&) {});
    check("\"on\": false", "\"on\": \"no\"", "on", [](Compressor& compressor) { compressor.isOn = true; });
}

TEST_CASE("a setting that a file lacks is as in a new compressor, and the report names it")
{
    const Compressor good = std::get<Compressor>(opened(test::songWithCompressor()).song.effects[7]);
    const auto check = [](const std::string& leftOut, const Compressor& expected, const Lines& repairs) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithCompressor(), leftOut, ""));
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    Compressor compressor = good;
    compressor.threshold = Compressor{}.threshold;
    check("\"threshold\": -23,", compressor, {"FX 8: threshold missing"});
    compressor = good;
    compressor.ratio = Compressor{}.ratio;
    check("\"ratio\": 3.5,", compressor, {"FX 8: ratio missing"});
    compressor = good;
    compressor.attack = Compressor{}.attack;
    check("\"attack_ms\": 45,", compressor, {"FX 8: attack_ms missing"});
    compressor = good;
    compressor.release = Compressor{}.release;
    check("\"release_ms\": 678,", compressor, {"FX 8: release_ms missing"});
    compressor = good;
    compressor.gain = Compressor{}.gain;
    check(",\n        \"gain\": 7.5", compressor, {"FX 8: gain missing"});
    compressor = good;
    compressor.isOn = true;
    check("\"on\": false,", compressor, {});
}

TEST_CASE("a song with a pumper opens, and is written back as it is")
{
    const std::string text = test::songWithPumper();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Pumper{false, PumperSteps{12}, PumperSpeed{37}, PumperDepth{85}, PumperAttack{7}, PumperHold{13},
            PumperRelease{45}, PumperShape{23}, PumperShift{-9}, Sidechain{0}, std::nullopt, false}});
}

TEST_CASE("only a song with a pumper gets the number of that, also beside an EQ")
{
    CHECK(songFile.version >= pumperVersion);
    Song song = opened(test::songWithEq()).song;
    song.effects[3] = Pumper{.isOn = false};
    CHECK(has(textOfSong(song), numbered(pumperVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(eqVersion) + ","));
}

TEST_CASE("each tenth of a hertz of a pumper comes back from the file as it was")
{
    Song song = opened(test::songWithPumper()).song;
    for (int tenths = PumperSpeed::lowest; tenths <= PumperSpeed::highest; ++tenths) {
        song.effects[7] = Pumper{.sync = tenths % 2 == 0, .speed = PumperSpeed{tenths}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("each Follow and each Sidechain of a filter comes back from the file, which has them only when they are set")
{
    Song song = opened(test::songWithFilter()).song;
    for (int percent = Follow::lowest; percent <= Follow::highest; ++percent) {
        CAPTURE(percent);
        const int track = (percent + 100) % (trackCount + 1);
        song.effects[7] = TrackFilter{.follow = Follow{percent}, .sidechain = Sidechain{track}};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"follow\"") == (percent != 0));
        CHECK(has(text, "\"sidechain\"") == (track > 0));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("each Sidechain of a pumper comes back from the file, which has it only when it is not off")
{
    Song song = opened(test::songWithPumper()).song;
    for (int track = 0; track <= trackCount; ++track) {
        CAPTURE(track);
        song.effects[7] = Pumper{.sidechain = Sidechain{track}};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"sidechain\"") == (track > 0));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("Bass only of a pumper comes back from the file, which has it only when it is not off")
{
    Song song = opened(test::songWithPumper()).song;
    for (const std::optional<PumperBass> bass :
        {std::optional<PumperBass>(), std::optional(PumperBass{60}), std::optional(PumperBass{500})}) {
        song.effects[7] = Pumper{.bassOnly = bass};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"bass_only\"") == bass.has_value());
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("the settings of a pumper that another program has written wrong are repaired")
{
    const Pumper good = std::get<Pumper>(opened(test::songWithPumper()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Pumper&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithPumper(), right, wrong));
        Pumper expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"sync\": false", "\"sync\": 1", "sync", [](Pumper& pumper) { pumper.sync = true; });
    check("\"speed_steps\": 12", "\"speed_steps\": 0", "speed_steps",
        [](Pumper& pumper) { pumper.steps = PumperSteps::shortest(); });
    check("\"speed_hz\": 3.7", "\"speed_hz\": 3.71", "speed_hz", [](Pumper&) {});
    check("\"speed_hz\": 3.7", "\"speed_hz\": 1e300", "speed_hz",
        [](Pumper& pumper) { pumper.speed = PumperSpeed{100}; });
    check("\"speed_hz\": 3.7", "\"speed_hz\": \"fast\"", "speed_hz",
        [](Pumper& pumper) { pumper.speed = Pumper{}.speed; });
    check("\"depth\": 85", "\"depth\": 101", "depth", [](Pumper& pumper) { pumper.depth = PumperDepth{100}; });
    check("\"attack\": 7", "\"attack\": 51", "attack", [](Pumper& pumper) { pumper.attack = PumperAttack{50}; });
    check("\"hold\": 13", "\"hold\": 100", "hold", [](Pumper& pumper) { pumper.hold = PumperHold{50}; });
    check("\"release\": 45", "\"release\": null", "release",
        [](Pumper& pumper) { pumper.release = Pumper{}.release; });
    check("\"shape\": 23", "\"shape\": -1", "shape", [](Pumper& pumper) { pumper.shape = PumperShape{0}; });
    check("\"shift\": -9", "\"shift\": -90", "shift", [](Pumper& pumper) { pumper.shift = PumperShift{-50}; });
    check("\"shift\": -9", "\"shift\": -9, \"sidechain\": 17", "sidechain",
        [](Pumper& pumper) { pumper.sidechain = Sidechain{16}; });
    check("\"shift\": -9", "\"shift\": -9, \"bass_only\": 20", "bass_only",
        [](Pumper& pumper) { pumper.bassOnly = PumperBass{60}; });
    check("\"shift\": -9", "\"shift\": -9, \"bass_only\": \"much\"", "bass_only", [](Pumper&) {});
    check("\"on\": false", "\"on\": \"no\"", "on", [](Pumper& pumper) { pumper.isOn = true; });
}

TEST_CASE("a setting that a file lacks is as in a new pumper, and the report names it")
{
    const Pumper good = std::get<Pumper>(opened(test::songWithPumper()).song.effects[7]);
    const auto check = [&](const std::string& leftOut, const Lines& repairs,
                           const std::function<void(Pumper&)>& change) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithPumper(), leftOut, ""));
        Pumper expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const Pumper usual;
    check("\"sync\": false,", {"FX 8: sync missing"}, [&](Pumper& pumper) { pumper.sync = usual.sync; });
    check("\"speed_steps\": 12,", {"FX 8: speed_steps missing"}, [&](Pumper& pumper) { pumper.steps = usual.steps; });
    check("\"speed_hz\": 3.7,", {"FX 8: speed_hz missing"}, [&](Pumper& pumper) { pumper.speed = usual.speed; });
    check("\"depth\": 85,", {"FX 8: depth missing"}, [&](Pumper& pumper) { pumper.depth = usual.depth; });
    check("\"attack\": 7,", {"FX 8: attack missing"}, [&](Pumper& pumper) { pumper.attack = usual.attack; });
    check("\"hold\": 13,", {"FX 8: hold missing"}, [&](Pumper& pumper) { pumper.hold = usual.hold; });
    check("\"release\": 45,", {"FX 8: release missing"}, [&](Pumper& pumper) { pumper.release = usual.release; });
    check("\"shape\": 23,", {"FX 8: shape missing"}, [&](Pumper& pumper) { pumper.shape = usual.shape; });
    check(",\n        \"shift\": -9", {"FX 8: shift missing"}, [&](Pumper& pumper) { pumper.shift = usual.shift; });
    check("\"on\": false,", {}, [](Pumper& pumper) { pumper.isOn = true; });
}

TEST_CASE("a song with a tremolo opens, and is written back as it is")
{
    const std::string text = test::songWithTremolo();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Tremolo{false, TremoloSteps{3}, TremoloSpeed{47}, TremoloDepth{85}, TremoloShape{23},
            TremoloStereo{45}, false}});
}

TEST_CASE("only a song with a tremolo gets the number of that, also on Master")
{
    CHECK(tremoloVersion > gateVersion);
    CHECK(songFile.version >= tremoloVersion);
    Song song = opened(test::songWithGate()).song;
    CHECK(has(textOfSong(song), numbered(gateVersion) + ","));
    song.effects[3] = Tremolo{.isOn = false};
    CHECK(has(textOfSong(song), numbered(tremoloVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    song.masterEffects[1] = Tremolo{.sync = false, .shape = TremoloShape{70}};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(tremoloVersion) + ","));
    CHECK(opened(text).song == song);
}

TEST_CASE("each tenth of a hertz of a tremolo comes back from the file as it was")
{
    Song song = opened(test::songWithTremolo()).song;
    for (int tenths = TremoloSpeed::lowest; tenths <= TremoloSpeed::highest; ++tenths) {
        song.effects[7] = Tremolo{.sync = tenths % 2 == 0, .speed = TremoloSpeed{tenths}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("the settings of a tremolo that another program has written wrong are repaired")
{
    const Tremolo good = std::get<Tremolo>(opened(test::songWithTremolo()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Tremolo&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithTremolo(), right, wrong));
        Tremolo expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"sync\": false", "\"sync\": 1", "sync", [](Tremolo& tremolo) { tremolo.sync = true; });
    check("\"speed_steps\": 3", "\"speed_steps\": 17", "speed_steps",
        [](Tremolo& tremolo) { tremolo.steps = TremoloSteps{16}; });
    check("\"speed_hz\": 4.7", "\"speed_hz\": 0.1", "speed_hz",
        [](Tremolo& tremolo) { tremolo.speed = TremoloSpeed{5}; });
    check("\"speed_hz\": 4.7", "\"speed_hz\": \"fast\"", "speed_hz",
        [](Tremolo& tremolo) { tremolo.speed = Tremolo{}.speed; });
    check("\"depth\": 85", "\"depth\": 101", "depth", [](Tremolo& tremolo) { tremolo.depth = TremoloDepth{100}; });
    check("\"shape\": 23", "\"shape\": -1", "shape", [](Tremolo& tremolo) { tremolo.shape = TremoloShape{0}; });
    check("\"stereo\": 45", "\"stereo\": null", "stereo",
        [](Tremolo& tremolo) { tremolo.stereo = Tremolo{}.stereo; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](Tremolo& tremolo) { tremolo.isOn = true; });
}

TEST_CASE("tremolo Steps, pattern length, and step levels round-trip at v31 and stay omitted when default")
{
    CHECK(tremoloStepsVersion == 31);
    CHECK(songFile.version >= tremoloStepsVersion);
    Song song = opened(test::songWithTremolo()).song;
    const std::string baselineText = textOfSong(song);
    CHECK(has(baselineText, numbered(tremoloVersion) + ","));
    CHECK_FALSE(has(baselineText, "\"steps\": true"));
    CHECK_FALSE(has(baselineText, "\"steps\": false"));
    CHECK_FALSE(has(baselineText, "\"pattern_length\""));
    CHECK_FALSE(has(baselineText, "\"step_levels\""));

    // Turning Steps on writes v31 and only "steps": true when length & levels remain default.
    Tremolo stepped = std::get<Tremolo>(song.effects[7]);
    stepped.useSteps = true;
    song.effects[7] = stepped;
    const std::string stepsOnText = textOfSong(song);
    CHECK(has(stepsOnText, numbered(tremoloStepsVersion) + ","));
    CHECK(has(stepsOnText, "\"steps\": true"));
    CHECK_FALSE(has(stepsOnText, "\"pattern_length\""));
    CHECK_FALSE(has(stepsOnText, "\"step_levels\""));
    const OpenedSong reopenedOn = opened(stepsOnText);
    CHECK_FALSE(reopenedOn.report.keepOriginal());
    CHECK(reopenedOn.song == song);

    // Custom pattern length or step levels write v31 even when Steps is off.
    for (const TremoloPatternLength length :
        {TremoloPatternLength::of4, TremoloPatternLength::of8, TremoloPatternLength::of12}) {
        CAPTURE(stepCountOf(length));
        Tremolo custom = std::get<Tremolo>(opened(test::songWithTremolo()).song.effects[7]);
        custom.useSteps = false;
        custom.patternLength = length;
        song.effects[7] = custom;
        const std::string text = textOfSong(song);
        CHECK(has(text, numbered(tremoloStepsVersion) + ","));
        CHECK_FALSE(has(text, "\"steps\": true"));
        CHECK_FALSE(has(text, "\"steps\": false"));
        CHECK(has(text, "\"pattern_length\": " + std::to_string(stepCountOf(length))));
        CHECK_FALSE(has(text, "\"step_levels\""));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }

    Tremolo withLevels = std::get<Tremolo>(opened(test::songWithTremolo()).song.effects[7]);
    withLevels.useSteps = true;
    withLevels.patternLength = TremoloPatternLength::of12;
    for (std::size_t i = 0; i < tremoloStepCount; ++i)
        withLevels.stepLevels[i] = TremoloStepLevel{static_cast<int>((i * 7) % 101)};
    song.effects[7] = withLevels;
    const std::string fullText = textOfSong(song);
    CHECK(has(fullText, numbered(tremoloStepsVersion) + ","));
    CHECK(has(fullText, "\"steps\": true"));
    CHECK(has(fullText, "\"pattern_length\": 12"));
    CHECK(has(fullText, "\"step_levels\": ["));
    const OpenedSong fullAgain = opened(fullText);
    CHECK_FALSE(fullAgain.report.keepOriginal());
    CHECK(fullAgain.song == song);

    // Damaged pattern_length or step_levels are repaired cleanly.
    const OpenedSong badLength = opened(with(fullText, "\"pattern_length\": 12", "\"pattern_length\": 7"));
    CHECK(std::get<Tremolo>(badLength.song.effects[7]).patternLength == TremoloPatternLength::of16);
    CHECK(badLength.report.repairs.kept() == Lines{"FX 8: pattern_length"});

    const OpenedSong clampedLevel = opened(with(fullText, "\"step_levels\": [\n          0,", "\"step_levels\": [\n          150,"));
    CHECK(std::get<Tremolo>(clampedLevel.song.effects[7]).stepLevels[0] == TremoloStepLevel{100});
    CHECK(clampedLevel.report.repairs.kept() == Lines{"FX 8: step_levels"});
}

TEST_CASE("a setting that a file lacks is as in a new tremolo, and the report names it")
{
    const Tremolo good = std::get<Tremolo>(opened(test::songWithTremolo()).song.effects[7]);
    const auto check = [&](const std::string& leftOut, const Lines& repairs,
                           const std::function<void(Tremolo&)>& change) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithTremolo(), leftOut, ""));
        Tremolo expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const Tremolo usual;
    check("\"sync\": false,", {"FX 8: sync missing"}, [&](Tremolo& tremolo) { tremolo.sync = usual.sync; });
    check("\"speed_steps\": 3,", {"FX 8: speed_steps missing"},
        [&](Tremolo& tremolo) { tremolo.steps = usual.steps; });
    check("\"speed_hz\": 4.7,", {"FX 8: speed_hz missing"}, [&](Tremolo& tremolo) { tremolo.speed = usual.speed; });
    check("\"depth\": 85,", {"FX 8: depth missing"}, [&](Tremolo& tremolo) { tremolo.depth = usual.depth; });
    check("\"shape\": 23,", {"FX 8: shape missing"}, [&](Tremolo& tremolo) { tremolo.shape = usual.shape; });
    check(",\n        \"stereo\": 45", {"FX 8: stereo missing"},
        [&](Tremolo& tremolo) { tremolo.stereo = usual.stereo; });
    check("\"on\": false,", {}, [](Tremolo& tremolo) { tremolo.isOn = true; });
}

TEST_CASE("a song with a crusher opens, and is written back as it is")
{
    const std::string text = test::songWithCrusher();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Crusher{CrusherBits{6}, CrusherRate{11000}, CrusherJitter{25}, CrusherTone{35}, CrusherBass{150},
            CrusherVolume{-9}, false}});
}

TEST_CASE("only a song with a crusher gets the number of that, also on Master")
{
    CHECK(crusherVersion > partsOfStepVersion); // A release that reads up to this one does not know the crusher.
    CHECK(songFile.version >= crusherVersion);
    Song song = opened(test::songWithTremolo()).song;
    const std::string before = textOfSong(song);
    CHECK(has(before, numbered(tremoloVersion) + ","));
    song.effects[3] = Crusher{.isOn = false};
    CHECK(has(textOfSong(song), numbered(crusherVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    song.masterEffects[1] = Crusher{.bits = CrusherBits{1}, .rate = CrusherRate{1000}};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(crusherVersion) + ","));
    CHECK(opened(text).song == song);
    song.masterEffects[1] = NoEffect{};
    song.trackGroups[2].effects[1] = Crusher{};
    CHECK(has(textOfSong(song), numbered(crusherVersion) + ","));
    CHECK(opened(textOfSong(song)).song == song);
    song.trackGroups[2].effects[1] = NoEffect{};
    CHECK(textOfSong(song) == before);
}

TEST_CASE("each rate of a crusher comes back from the file as it was, also one that no slider has")
{
    Song song = opened(test::songWithCrusher()).song;
    std::vector<int> rates(crusherHertz.begin(), crusherHertz.end());
    rates.push_back(7777);
    for (const int hertz : rates) {
        song.effects[7] = Crusher{.rate = CrusherRate{hertz}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("each volume of a crusher comes back from the file as it was")
{
    Song song = opened(test::songWithCrusher()).song;
    for (int halves = CrusherVolume::lowest; halves <= CrusherVolume::highest; ++halves) {
        song.effects[7] = Crusher{.volume = CrusherVolume{halves}};
        CHECK(opened(textOfSong(song)).song == song);
    }
}

TEST_CASE("the file of a crusher keeps Clean bass, and says nothing about it when it is off")
{
    Song song = opened(test::songWithCrusher()).song;
    for (const std::optional<CrusherBass> bass :
        {std::optional<CrusherBass>(), std::optional(CrusherBass{60}), std::optional(CrusherBass{500})}) {
        song.effects[7] = Crusher{.cleanBass = bass};
        CHECK(has(textOfSong(song), "clean_bass") == bass.has_value());
        CHECK(opened(textOfSong(song)).song == song);
    }
}

TEST_CASE("the settings of a crusher that another program has written wrong are repaired")
{
    const Crusher good = std::get<Crusher>(opened(test::songWithCrusher()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Crusher&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithCrusher(), right, wrong));
        Crusher expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"bits\": 6", "\"bits\": 0", "bits", [](Crusher& crusher) { crusher.bits = CrusherBits{1}; });
    check("\"bits\": 6", "\"bits\": \"few\"", "bits", [](Crusher& crusher) { crusher.bits = Crusher{}.bits; });
    check("\"rate_hz\": 11000", "\"rate_hz\": 96000", "rate_hz",
        [](Crusher& crusher) { crusher.rate = CrusherRate{48000}; });
    check("\"rate_hz\": 11000", "\"rate_hz\": null", "rate_hz",
        [](Crusher& crusher) { crusher.rate = Crusher{}.rate; });
    check("\"jitter\": 25", "\"jitter\": 101", "jitter",
        [](Crusher& crusher) { crusher.jitter = CrusherJitter{100}; });
    check("\"tone\": 35", "\"tone\": 101", "tone", [](Crusher& crusher) { crusher.tone = CrusherTone{100}; });
    check("\"clean_bass\": 150", "\"clean_bass\": 20", "clean_bass",
        [](Crusher& crusher) { crusher.cleanBass = CrusherBass{60}; });
    check("\"volume\": -4.5", "\"volume\": -13.0", "volume",
        [](Crusher& crusher) { crusher.volume = CrusherVolume{-24}; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](Crusher& crusher) { crusher.isOn = true; });
}

TEST_CASE("a setting that a file lacks is as in a new crusher, and the report names it")
{
    const Crusher good = std::get<Crusher>(opened(test::songWithCrusher()).song.effects[7]);
    const auto check = [&](const std::string& leftOut, const Lines& repairs,
                           const std::function<void(Crusher&)>& change) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithCrusher(), leftOut, ""));
        Crusher expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const Crusher usual;
    check("\"bits\": 6,", {"FX 8: bits missing"}, [&](Crusher& crusher) { crusher.bits = usual.bits; });
    check("\"rate_hz\": 11000,", {"FX 8: rate_hz missing"}, [&](Crusher& crusher) { crusher.rate = usual.rate; });
    check("\"jitter\": 25,", {"FX 8: jitter missing"}, [&](Crusher& crusher) { crusher.jitter = usual.jitter; });
    check("\"tone\": 35,", {"FX 8: tone missing"}, [&](Crusher& crusher) { crusher.tone = usual.tone; });
    check("\"clean_bass\": 150,", {}, [&](Crusher& crusher) { crusher.cleanBass = usual.cleanBass; });
    check(",\n        \"volume\": -4.5", {"FX 8: volume missing"},
        [&](Crusher& crusher) { crusher.volume = usual.volume; });
    check("\"on\": false,", {}, [](Crusher& crusher) { crusher.isOn = true; });
}

TEST_CASE("Vinyl and its automation require version 33")
{
    Song song = opened(test::sampleSong()).song;
    const auto original = textOfSong(song);
    CHECK(has(original, numbered(2) + ","));
    SUBCASE("Master") { song.masterEffects[1] = Vinyl{}; }
    SUBCASE("strip") { song.trackGroups[2].effects[1] = Vinyl{}; }
    SUBCASE("automation alone")
    {
        song.patterns.front().automation[{0, 0}].changes =
            {{"effect.1.vinyl.stop", "on"}, {"master.effect.2.vinyl.year", 1990.0}};
    }
    const auto text = textOfSong(song);
    CHECK(has(text, numbered(33) + ","));
    CHECK(opened(text).song == song);
}

TEST_CASE("Vinyl survives a version 33 file with Stop engaged")
{
    const std::string text = test::songWithVinyl();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(rowMixOf(song.song.effects[7]) == 65);
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
}

TEST_CASE("a song with a distortion opens, and is written back as it is")
{
    const std::string text = test::songWithDistortion();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Distortion{DistortionGain{75}, DistortionBass{60}, DistortionTreble{40}, DistortionScoop{-35},
            DistortionSweetSpot{1200}, DistortionVolume{-9}, DistortionMagic{70}, Distortion::Ball::shoot, false,
            DistortionSteps{4}, DistortionSpeed{25}, false}});
}

TEST_CASE("only a song with a distortion gets the number of that, also on groups and Master")
{
    CHECK(distortionVersion > 30); // Test 70 reads up to 30, and would lose Distortion.
    CHECK(distortionVersion > crusherVersion);
    CHECK(songFile.version >= distortionVersion);
    const Song plain = opened(test::sampleSong()).song;
    CHECK(has(textOfSong(plain), "\"formatVersion\": 2,"));

    Song song = plain;
    song.effects[3] = Distortion{.isOn = false};
    CHECK(has(textOfSong(song), numbered(distortionVersion) + ","));

    song = plain;
    song.masterEffects[1] = Distortion{.gain = DistortionGain{100}, .scoop = DistortionScoop{80}};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(distortionVersion) + ","));
    CHECK(opened(text).song == song);

    song = plain;
    song.trackGroups[2].effects[1] = Distortion{};
    CHECK(has(textOfSong(song), numbered(distortionVersion) + ","));
}

TEST_CASE("each volume of a distortion comes back from the file as it was")
{
    Song song = opened(test::songWithDistortion()).song;
    for (int halves = DistortionVolume::lowest; halves <= DistortionVolume::highest; ++halves) {
        song.effects[7] = Distortion{.volume = DistortionVolume{halves}};
        CHECK(opened(textOfSong(song)).song == song);
    }
}

TEST_CASE("the settings of a distortion that another program has written wrong are repaired")
{
    const Distortion good = std::get<Distortion>(opened(test::songWithDistortion()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& field,
                           const std::function<void(Distortion&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithDistortion(), right, wrong));
        Distortion expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + field});
    };
    check("\"gain\": 75", "\"gain\": 101", "gain", [](Distortion& d) { d.gain = DistortionGain{100}; });
    check("\"bass\": 60", "\"bass\": -5", "bass", [](Distortion& d) { d.bass = DistortionBass{0}; });
    check("\"treble\": 40", "\"treble\": \"high\"", "treble", [](Distortion& d) { d.treble = Distortion{}.treble; });
    check("\"scoop\": -35", "\"scoop\": -150", "scoop", [](Distortion& d) { d.scoop = DistortionScoop{-100}; });
    check("\"sweet_spot\": 1200", "\"sweet_spot\": 5000", "sweet_spot",
        [](Distortion& d) { d.sweetSpot = DistortionSweetSpot{4000}; });
    check("\"volume\": -4.5", "\"volume\": -99", "volume", [](Distortion& d) { d.volume = DistortionVolume{-24}; });
    check("\"magic\": 70", "\"magic\": 120", "magic", [](Distortion& d) { d.magic = DistortionMagic{100}; });
    check("\"ball\": \"shoot\"", "\"ball\": \"bounce\"", "ball", [](Distortion& d) { d.ball = Distortion{}.ball; });
    check("\"sync\": false", "\"sync\": 2", "sync", [](Distortion& d) { d.sync = Distortion{}.sync; });
    check("\"speed_steps\": 4", "\"speed_steps\": 99", "speed_steps",
        [](Distortion& d) { d.steps = DistortionSteps{16}; });
    check("\"speed_hz\": 2.5", "\"speed_hz\": 50.0", "speed_hz",
        [](Distortion& d) { d.speed = DistortionSpeed{DistortionSpeed::highest}; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](Distortion& d) { d.isOn = true; });
}

TEST_CASE("a setting that a file lacks is as in a new distortion, and the report names it")
{
    const Distortion good = std::get<Distortion>(opened(test::songWithDistortion()).song.effects[7]);
    const auto check = [&](const std::string& leftOut, const Lines& repairs,
                           const std::function<void(Distortion&)>& change) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithDistortion(), leftOut, ""));
        Distortion expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const Distortion usual;
    check("\"gain\": 75,", {"FX 8: gain missing"}, [&](Distortion& d) { d.gain = usual.gain; });
    check("\"bass\": 60,", {"FX 8: bass missing"}, [&](Distortion& d) { d.bass = usual.bass; });
    check("\"treble\": 40,", {"FX 8: treble missing"}, [&](Distortion& d) { d.treble = usual.treble; });
    check("\"scoop\": -35,", {"FX 8: scoop missing"}, [&](Distortion& d) { d.scoop = usual.scoop; });
    check("\"sweet_spot\": 1200,", {"FX 8: sweet_spot missing"}, [&](Distortion& d) { d.sweetSpot = usual.sweetSpot; });
    check("\"volume\": -4.5,", {"FX 8: volume missing"}, [&](Distortion& d) { d.volume = usual.volume; });
    check("\"magic\": 70,", {"FX 8: magic missing"}, [&](Distortion& d) { d.magic = usual.magic; });
    check("\"ball\": \"shoot\",", {"FX 8: ball missing"}, [&](Distortion& d) { d.ball = usual.ball; });
    check("\"sync\": false,", {"FX 8: sync missing"}, [&](Distortion& d) { d.sync = usual.sync; });
    check("\"speed_steps\": 4,", {"FX 8: speed_steps missing"}, [&](Distortion& d) { d.steps = usual.steps; });
    check(",\n        \"speed_hz\": 2.5", {"FX 8: speed_hz missing"}, [&](Distortion& d) { d.speed = usual.speed; });
    check("\"on\": false,", {}, [](Distortion& d) { d.isOn = true; });
}

TEST_CASE("a song with a ring mod opens, and is written back as it is")
{
    const std::string text = test::songWithRingMod();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{RingMod{.frequency = RingModFrequency{640},
            .transpose = RingModTranspose{7},
            .wave = RingModWave{67},
            .direction = RingMod::Direction::up,
            .wobble = RingModWobble{45},
            .sync = true,
            .steps = RingModSteps{32},
            .speed = RingModSpeed{125},
            .followNotes = true,
            .mix = RingModMix{70},
            .isOn = false}});
}

TEST_CASE("a song with a ring mod gets version 33, while older songs stay byte-identical")
{
    CHECK(ringModVersion == 33);
    CHECK(songFile.version >= ringModVersion);
    const std::string plainText = test::sampleSong();
    const Song plain = opened(plainText).song;
    CHECK(withoutAppVersion(textOfSong(plain)) == withoutAppVersion(plainText));
    CHECK(has(textOfSong(plain), "\"formatVersion\": 2,"));

    const std::string distText = test::songWithDistortion();
    CHECK(withoutAppVersion(textOfSong(opened(distText).song)) == withoutAppVersion(distText));

    Song song = plain;
    song.effects[3] = RingMod{.isOn = false};
    CHECK(has(textOfSong(song), numbered(ringModVersion) + ","));

    song = plain;
    song.masterEffects[1] = RingMod{.direction = RingMod::Direction::down, .mix = RingModMix{80}};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(ringModVersion) + ","));
    CHECK(opened(text).song == song);

    song = plain;
    song.trackGroups[2].effects[1] = RingMod{.followNotes = true, .mix = RingModMix{30}};
    CHECK(has(textOfSong(song), numbered(ringModVersion) + ","));
    CHECK(opened(textOfSong(song)).song == song);
}

TEST_CASE("the settings of a ring mod that another program has written wrong are repaired")
{
    const RingMod good = std::get<RingMod>(opened(test::songWithRingMod()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& field,
                           const std::function<void(RingMod&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithRingMod(), right, wrong));
        RingMod expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + field});
    };
    check("\"frequency_hz\": 640", "\"frequency_hz\": 5000", "frequency_hz",
        [](RingMod& r) { r.frequency = RingModFrequency{4000}; });
    check("\"transpose\": 7", "\"transpose\": -99", "transpose",
        [](RingMod& r) { r.transpose = RingModTranspose{-24}; });
    check("\"wave\": 67", "\"wave\": 150", "wave", [](RingMod& r) { r.wave = RingModWave{100}; });
    check("\"direction\": \"up\"", "\"direction\": \"sideways\"", "direction",
        [](RingMod& r) { r.direction = RingMod{}.direction; });
    check("\"wobble\": 45", "\"wobble\": -10", "wobble", [](RingMod& r) { r.wobble = RingModWobble{0}; });
    check("\"sync\": true", "\"sync\": 2", "sync", [](RingMod& r) { r.sync = RingMod{}.sync; });
    check("\"speed_steps\": 32", "\"speed_steps\": 99", "speed_steps",
        [](RingMod& r) { r.steps = RingModSteps{32}; });
    check("\"speed_hz\": 1.25", "\"speed_hz\": 50.0", "speed_hz",
        [](RingMod& r) { r.speed = RingModSpeed{RingModSpeed::highest}; });
    check("\"follow_notes\": true", "\"follow_notes\": \"yes\"", "follow_notes",
        [](RingMod& r) { r.followNotes = RingMod{}.followNotes; });
    check("\"mix\": 70", "\"mix\": 120", "mix", [](RingMod& r) { r.mix = RingModMix{100}; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](RingMod& r) { r.isOn = true; });
}

TEST_CASE("a setting that a file lacks is as in a new ring mod, and the report names it")
{
    const RingMod good = std::get<RingMod>(opened(test::songWithRingMod()).song.effects[7]);
    const auto check = [&](const std::string& leftOut, const Lines& repairs,
                           const std::function<void(RingMod&)>& change) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithRingMod(), leftOut, ""));
        RingMod expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const RingMod usual;
    check("\"frequency_hz\": 640,", {"FX 8: frequency_hz missing"}, [&](RingMod& r) { r.frequency = usual.frequency; });
    check("\"transpose\": 7,", {"FX 8: transpose missing"}, [&](RingMod& r) { r.transpose = usual.transpose; });
    check("\"wave\": 67,", {"FX 8: wave missing"}, [&](RingMod& r) { r.wave = usual.wave; });
    check("\"direction\": \"up\",", {"FX 8: direction missing"}, [&](RingMod& r) { r.direction = usual.direction; });
    check("\"wobble\": 45,", {"FX 8: wobble missing"}, [&](RingMod& r) { r.wobble = usual.wobble; });
    check("\"sync\": true,", {"FX 8: sync missing"}, [&](RingMod& r) { r.sync = usual.sync; });
    check("\"speed_steps\": 32,", {"FX 8: speed_steps missing"}, [&](RingMod& r) { r.steps = usual.steps; });
    check("\"speed_hz\": 1.25,", {"FX 8: speed_hz missing"}, [&](RingMod& r) { r.speed = usual.speed; });
    check("\"follow_notes\": true,", {"FX 8: follow_notes missing"},
        [&](RingMod& r) { r.followNotes = usual.followNotes; });
    check(",\n        \"mix\": 70", {"FX 8: mix missing"}, [&](RingMod& r) { r.mix = usual.mix; });
    check("\"on\": false,", {}, [](RingMod& r) { r.isOn = true; });
}

TEST_CASE("a song with a gate opens, and is written back as it is")
{
    const std::string text = test::songWithGate();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Gate{.threshold = GateThreshold{-23},
            .attack = GateAttack{45},
            .hold = GateHold{123},
            .release = GateRelease{678},
            .isOn = false}});
}

TEST_CASE("only a song with a gate gets the number of that, also beside a pumper")
{
    CHECK(gateVersion > pumperVersion);
    CHECK(songFile.version >= gateVersion);
    Song song = opened(test::songWithPumper()).song;
    song.effects[3] = Gate{.isOn = false};
    CHECK(has(textOfSong(song), numbered(gateVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(pumperVersion) + ","));
}

TEST_CASE("a gate on Master comes back from the file as it was, with the number of the effects there")
{
    Song song = opened(test::sampleSong()).song;
    song.masterEffects[1] = Gate{.threshold = GateThreshold{-23}, .hold = GateHold{123}, .isOn = false};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(masterEffectsVersion) + ","));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("the Range and the Sidechain of a gate come back from the file, which has them only when they do something")
{
    Song song = opened(test::songWithGate()).song;
    const auto check = [&](int range, int track) {
        CAPTURE(range);
        CAPTURE(track);
        song.effects[7] = Gate{.range = GateRange{range}, .sidechain = Sidechain{track}};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"range\"") == (range < GateRange::highest));
        CHECK(has(text, "\"sidechain\"") == (track > 0));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    };
    for (int range = GateRange::lowest; range <= GateRange::highest; ++range)
        check(range, range % 2);
    for (int track = 0; track <= trackCount; ++track)
        check(GateRange::highest, track);
}

TEST_CASE("the settings of a gate that another program has written wrong are repaired")
{
    const Gate good = std::get<Gate>(opened(test::songWithGate()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Gate&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithGate(), right, wrong));
        Gate expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"threshold\": -23", "\"threshold\": 1", "threshold",
        [](Gate& gate) { gate.threshold = GateThreshold{0}; });
    check("\"threshold\": -23", "\"threshold\": -61", "threshold",
        [](Gate& gate) { gate.threshold = GateThreshold{-60}; });
    check("\"attack_ms\": 45", "\"attack_ms\": 0", "attack_ms", [](Gate& gate) { gate.attack = GateAttack{1}; });
    check("\"hold_ms\": 123", "\"hold_ms\": 1e300", "hold_ms", [](Gate& gate) { gate.hold = GateHold{1000}; });
    check("\"hold_ms\": 123", "\"hold_ms\": \"long\"", "hold_ms", [](Gate& gate) { gate.hold = Gate{}.hold; });
    check("\"release_ms\": 678", "\"release_ms\": 9", "release_ms",
        [](Gate& gate) { gate.release = GateRelease{10}; });
    check("\"release_ms\": 678", "\"release_ms\": null", "release_ms",
        [](Gate& gate) { gate.release = Gate{}.release; });
    check("\"release_ms\": 678", "\"release_ms\": 678, \"range\": 0", "range",
        [](Gate& gate) { gate.range = GateRange{1}; });
    check("\"release_ms\": 678", "\"release_ms\": 678, \"range\": \"half\"", "range", [](Gate&) {});
    check("\"release_ms\": 678", "\"release_ms\": 678, \"sidechain\": 17", "sidechain",
        [](Gate& gate) { gate.sidechain = Sidechain{16}; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](Gate& gate) { gate.isOn = true; });
}

TEST_CASE("a setting that a file lacks is as in a new gate, and the report names it")
{
    const Gate good = std::get<Gate>(opened(test::songWithGate()).song.effects[7]);
    const auto check = [&](const std::string& leftOut, const Lines& repairs,
                           const std::function<void(Gate&)>& change) {
        CAPTURE(leftOut);
        const OpenedSong song = opened(with(test::songWithGate(), leftOut, ""));
        Gate expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const Gate usual;
    check("\"threshold\": -23,", {"FX 8: threshold missing"}, [&](Gate& gate) { gate.threshold = usual.threshold; });
    check("\"attack_ms\": 45,", {"FX 8: attack_ms missing"}, [&](Gate& gate) { gate.attack = usual.attack; });
    check("\"hold_ms\": 123,", {"FX 8: hold_ms missing"}, [&](Gate& gate) { gate.hold = usual.hold; });
    check(",\n        \"release_ms\": 678", {"FX 8: release_ms missing"},
        [&](Gate& gate) { gate.release = usual.release; });
    check("\"on\": false,", {}, [](Gate& gate) { gate.isOn = true; });
}

TEST_CASE("a song with an EQ opens, and is written back as it is")
{
    using Type = EqBand::Type;
    const std::string text = test::songWithEq();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    const Eq expected{.bands = {{{Type::highPass, EqFrequency{20}, EqGain{0}, EqQ{3}},
                          {Type::bell, EqFrequency{345}, EqGain{-15}, EqQ{13}},
                          {Type::bell, EqFrequency{1000}, EqGain{1}, EqQ{10}},
                          {Type::bell, EqFrequency{6789}, EqGain{36}, EqQ{100}},
                          {Type::highShelf, EqFrequency{20000}, EqGain{-36}, EqQ{7}}}},
        .isOn = false};
    CHECK(song.song.effects[7] == Effect{expected});
}

TEST_CASE("only a song with an EQ gets the number of the EQ, also beside a filter")
{
    CHECK(eqVersion > filterVersion);
    CHECK(songFile.version >= eqVersion);
    Song song = opened(test::songWithFilter()).song;
    song.effects[3] = Eq{.isOn = false};
    CHECK(has(textOfSong(song), numbered(eqVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(filterVersion) + ","));
}

TEST_CASE("each band of an EQ comes back with each type, and only a type that older apps do not know there needs a new number")
{
    using Type = EqBand::Type;
    struct Case {
        Type type;
        std::string atTheLowEnd, inTheMiddle, atTheHighEnd; ///< What the file calls it on band 1, 2 to 4 and 5.
        std::vector<std::size_t> oldPlaces;
    };
    const std::vector<Case> all{{Type::off, "off", "off", "off", {}},
        {Type::bell, "bell", "bell", "bell", {0, 1, 2, 3, 4}},
        {Type::lowPass, "low_pass", "low_pass", "pass", {4}},
        {Type::highPass, "pass", "high_pass", "high_pass", {0}},
        {Type::bandPass, "band_pass", "band_pass", "band_pass", {}},
        {Type::lowShelf, "shelf", "low_shelf", "low_shelf", {0}},
        {Type::highShelf, "high_shelf", "high_shelf", "shelf", {4}}};
    for (const Case& each : all)
        for (std::size_t band = 0; band < Eq::bandCount; ++band) {
            CAPTURE(each.inTheMiddle);
            CAPTURE(band);
            Eq eq;
            for (EqBand& other : eq.bands)
                other.type = Type::bell;
            eq.bands[band] = {each.type, EqFrequency{345}, EqGain{-7}, EqQ{13}};
            Song song = opened(test::songWithEq()).song;
            song.effects[7] = eq;
            const std::string text = textOfSong(song);
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
            const std::string& name = band == 0 ? each.atTheLowEnd : band == 4 ? each.atTheHighEnd : each.inTheMiddle;
            CHECK(has(text, "\"type\": \"" + name + "\",\n            \"frequency\": 345,"));
            const bool isOld = std::ranges::find(each.oldPlaces, band) != each.oldPlaces.end();
            CHECK(has(text, numbered(isOld ? eqVersion : eqTypesVersion) + ","));
        }
    CHECK(eqTypesVersion > trackGroupsVersion);
    CHECK(songFile.version >= eqTypesVersion);
}

TEST_CASE("each slope of a band comes back, and only another one than 12 is in the file and needs a new number")
{
    using Slope = EqBand::Slope;
    const std::vector<std::pair<Slope, std::string>> all{
        {Slope::of12, ""}, {Slope::of24, "24"}, {Slope::of36, "36"}, {Slope::of48, "48"}};
    for (const auto& [slope, number] : all)
        for (std::size_t band = 0; band < Eq::bandCount; ++band) { // A Bell keeps its slope for later.
            CAPTURE(number);
            CAPTURE(band);
            Song song = opened(test::songWithEq()).song;
            std::get<Eq>(song.effects[7]).bands[band].slope = slope;
            const std::string text = textOfSong(song);
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
            CHECK(has(text, "\"slope\"") == !number.empty());
            CHECK(has(text, "\"slope\": " + number + "\n") == !number.empty());
            CHECK(has(text, numbered(number.empty() ? eqVersion : eqTypesVersion) + ","));
        }
}

TEST_CASE("each shift of a band comes back, and only another one than 0 is in the file and needs a new number")
{
    Song song = opened(test::songWithEq()).song;
    for (int shift = EqShift::lowest; shift <= EqShift::highest; ++shift) {
        CAPTURE(shift);
        EqBand& band = std::get<Eq>(song.effects[7]).bands[static_cast<std::size_t>(shift + 100) % 5];
        band.shift = EqShift{shift};
        const std::string text = textOfSong(song);
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
        CHECK(has(text, "\"shift\"") == (shift != 0));
        CHECK(has(text, "\"shift\": " + std::to_string(shift) + "\n") == (shift != 0));
        CHECK(has(text, numbered(shift == 0 ? eqVersion : eqTypesVersion) + ","));
        band.shift = EqShift{0};
    }
}

TEST_CASE("a slope that no band has counts as 12")
{
    const OpenedSong good = opened(test::songWithEq());
    for (const std::string wrong : {"13", "0", "-24", "24.5", "1e300", "\"24\"", "null", "[]"}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithEq(), "\"q\": 1.3", "\"q\": 1.3, \"slope\": " + wrong));
        CHECK(song.report.repairs.kept() == Lines{"FX 8, band 2: slope"});
        CHECK(song.song == good.song);
    }
}

TEST_CASE("an EQ on Master with a new type gives the song the new number too")
{
    Song song = opened(test::songWithMasterEffects()).song;
    Eq eq;
    song.masterEffects[0] = eq;
    CHECK(has(textOfSong(song), numbered(masterEffectsVersion) + ","));
    eq.bands[1].type = EqBand::Type::bandPass;
    song.masterEffects[0] = eq;
    CHECK(has(textOfSong(song), numbered(eqTypesVersion) + ","));
}

TEST_CASE("Middle and Sides of a band come back, and Stereo is left out so old songs keep their number")
{
    CHECK(eqPartVersion == 30);
    CHECK(songFile.version >= eqPartVersion);
    using Part = EqBand::Part;
    const std::vector<std::pair<Part, std::string>> all{
        {Part::stereo, ""}, {Part::middle, "middle"}, {Part::sides, "sides"}};
    for (const auto& [part, word] : all)
        for (std::size_t band = 0; band < Eq::bandCount; ++band) {
            CAPTURE(word);
            CAPTURE(band);
            Song song = opened(test::songWithEq()).song;
            std::get<Eq>(song.effects[7]).bands[band].part = part;
            const std::string text = textOfSong(song);
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
            CHECK(has(text, "\"part\"") == !word.empty());
            CHECK(has(text, "\"part\": \"" + word + "\"\n") == !word.empty());
            CHECK(has(text, numbered(word.empty() ? eqVersion : eqPartVersion) + ","));
        }
}

TEST_CASE("a part that no band has counts as Stereo, and Stereo written in a file opens cleanly")
{
    const OpenedSong good = opened(test::songWithEq());
    const OpenedSong explicitStereo = opened(with(test::songWithEq(), "\"q\": 1.3", "\"q\": 1.3, \"part\": \"stereo\""));
    CHECK_FALSE(explicitStereo.report.keepOriginal());
    CHECK(explicitStereo.song == good.song);
    for (const std::string wrong : {"\"left\"", "\"mono\"", "1", "null", "[]"}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithEq(), "\"q\": 1.3", "\"q\": 1.3, \"part\": " + wrong));
        CHECK(song.report.repairs.kept() == Lines{"FX 8, band 2: part"});
        CHECK(song.song == good.song);
    }
}

TEST_CASE("an EQ on Master with Middle or Sides gives the song version 30")
{
    Song song = opened(test::songWithMasterEffects()).song;
    Eq eq;
    eq.bands[0].part = EqBand::Part::sides;
    song.masterEffects[0] = eq;
    CHECK(has(textOfSong(song), numbered(eqPartVersion) + ","));
}

TEST_CASE("Threshold of a band comes back, and Off is left out so old songs keep their number")
{
    CHECK(eqThresholdVersion == 30);
    CHECK(songFile.version >= eqThresholdVersion);
    for (const int decibels : {eqThresholdOff, EqThreshold::lowest, -30, -1, EqThreshold::highest})
        for (std::size_t band = 0; band < Eq::bandCount; ++band) {
            CAPTURE(decibels);
            CAPTURE(band);
            Song song = opened(test::songWithEq()).song;
            std::get<Eq>(song.effects[7]).bands[band].threshold
                = decibels < EqThreshold::lowest ? std::nullopt : std::optional(EqThreshold{decibels});
            const std::string text = textOfSong(song);
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
            const bool isOn = decibels >= EqThreshold::lowest;
            CHECK(has(text, "\"threshold\"") == isOn);
            CHECK(has(text, "\"threshold\": " + std::to_string(decibels) + "\n") == isOn);
            CHECK(has(text, numbered(isOn ? eqThresholdVersion : eqVersion) + ","));
        }
}

TEST_CASE("a Threshold outside its range or of the wrong kind is repaired")
{
    const OpenedSong good = opened(test::songWithEq());
    for (const std::string wrong : {"\"off\"", "null", "[]"}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithEq(), "\"q\": 1.3", "\"q\": 1.3, \"threshold\": " + wrong));
        CHECK(song.report.repairs.kept() == Lines{"FX 8, band 2: threshold"});
        CHECK(song.song == good.song);
    }
    const OpenedSong clamped = opened(with(test::songWithEq(), "\"q\": 1.3", "\"q\": 1.3, \"threshold\": -90"));
    CHECK(clamped.report.repairs.kept() == Lines{"FX 8, band 2: threshold"});
    CHECK(std::get<Eq>(clamped.song.effects[7]).bands[1].threshold == EqThreshold{EqThreshold::lowest});
}

TEST_CASE("a file may use the new name of a type on every band, and an old one in the middle is a Bell, as it sounded")
{
    const std::string old = with(test::songWithEq(), "\"type\": \"pass\"", "\"type\": \"high_pass\"");
    const OpenedSong same = opened(old);
    CHECK_FALSE(same.report.keepOriginal());
    CHECK(same.song == opened(test::songWithEq()).song);
    for (const std::string wrong : {"shelf", "pass"}) {
        const std::string second = "\"type\": \"bell\",\n            \"frequency\": 345";
        const OpenedSong song = opened(
            with(test::songWithEq(), second, "\"type\": \"" + wrong + "\",\n            \"frequency\": 345"));
        CHECK(song.report.repairs.kept() == Lines{"FX 8, band 2: type"});
        CHECK(song.song == same.song);
    }
}

TEST_CASE("each gain and each Q of an EQ comes back from the file as it was")
{
    Song song = opened(test::songWithEq()).song;
    for (int step = 0; step <= EqQ::highest - EqQ::lowest; ++step) {
        const EqGain gain{EqGain::lowest + step % (EqGain::highest - EqGain::lowest + 1)};
        Eq eq;
        eq.bands.fill({.gain = gain, .q = EqQ{EqQ::lowest + step}});
        song.effects[7] = eq;
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("the bands of an EQ that another program has written wrong are repaired")
{
    const Eq good = std::get<Eq>(opened(test::songWithEq()).song.effects[7]);
    const auto check = [](const std::string& right, const std::string& wrong, const std::string& what, const Eq& eq) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithEq(), right, wrong));
        CHECK(song.song.effects[7] == Effect{eq});
        CHECK(song.report.repairs.kept() == Lines{what});
    };
    const auto withSecond = [&](const std::function<void(EqBand&)>& change) {
        Eq eq = good;
        change(eq.bands[1]);
        return eq;
    };
    check("\"gain\": -7.5", "\"gain\": -7.4", "FX 8, band 2: gain", good);
    check("\"gain\": -7.5", "\"gain\": 1e300", "FX 8, band 2: gain",
        withSecond([](EqBand& band) { band.gain = EqGain{36}; }));
    check("\"gain\": -7.5", "\"gain\": \"loud\"", "FX 8, band 2: gain",
        withSecond([](EqBand& band) { band.gain = EqGain{0}; }));
    check("\"q\": 1.3", "\"q\": 0", "FX 8, band 2: q", withSecond([](EqBand& band) { band.q = EqQ{3}; }));
    check("\"q\": 1.3", "\"q\": 1.3, \"shift\": 101", "FX 8, band 2: shift",
        withSecond([](EqBand& band) { band.shift = EqShift{100}; }));
    check("\"q\": 1.3", "\"q\": 1.3, \"shift\": \"left\"", "FX 8, band 2: shift", good);
    check("\"frequency\": 345", "\"frequency\": 19", "FX 8, band 2: frequency",
        withSecond([](EqBand& band) { band.frequency = EqFrequency{20}; }));

    Eq usualType = good;
    usualType.bands[0].type = EqBand::Type::lowShelf;
    check("\"type\": \"pass\"", "\"type\": \"wall\"", "FX 8, band 1: type", usualType);

    const std::string text = test::songWithEq();
    const std::size_t lastBand = text.find(",\n          {\n            \"type\": \"shelf\"");
    REQUIRE(lastBand != std::string::npos);
    const std::size_t end = text.find("\n        ]", lastBand);
    const std::string band = text.substr(lastBand, end - lastBand);
    Eq usualLast = good;
    usualLast.bands[4] = Eq{}.bands[4];
    check(band, "", "FX 8: bands", usualLast);
    check(band, band + band, "FX 8: bands", good);
    check(band, ",\n          7", "FX 8, band 5: all of it", usualLast);
}

TEST_CASE("a song with effects on Master opens, and is written back as it is")
{
    const std::string text = test::songWithMasterEffects();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));

    Song expected = opened(test::songWithEffects()).song;
    expected.masterEffects[1] = TrackFilter{TrackFilter::Type::high, Cutoff{45}, Resonance{12}};
    expected.masterEffects[3] =
        Delay{EchoSteps{3}, EchoSteps{5}, Repeats{25}, HighCut{4321}, Volume{19}, DuckAmount{0}, false,
            TapeAmount{0}, false};
    CHECK(song.song == expected);
}

TEST_CASE("only a song with an effect on Master gets the number for it, and without it the file is as before")
{
    CHECK(masterEffectsVersion > songFile.laterSpeedVersion);
    CHECK(songFile.version >= masterEffectsVersion);
    const Song before = opened(test::sampleSong()).song;
    Song song = before;
    song.masterEffects[2] = Compressor{.isOn = false};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(masterEffectsVersion) + ","));
    CHECK(has(text, "\"oldestReader\": 2,"));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
    song.masterEffects[2] = NoEffect{};
    CHECK(textOfSong(song) == textOfSong(before));
}

TEST_CASE("only a song with an effect on Master 5 to 8 gets the number for that, and all eight come back")
{
    Song song = opened(test::sampleSong()).song;
    const auto number = [&song](std::size_t place) {
        song.masterEffects[place] = Compressor{.threshold = CompressorThreshold{-10 - static_cast<int>(place)}};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"oldestReader\": 2,"));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
        return has(text, numbered(moreMasterPlacesVersion) + ",") ? moreMasterPlacesVersion
            : has(text, numbered(masterEffectsVersion) + ",")     ? masterEffectsVersion
                                                                  : 0;
    };
    for (std::size_t place = 0; place < masterPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(number(place) == (place < 4 ? masterEffectsVersion : moreMasterPlacesVersion));
    }
    std::fill_n(song.masterEffects.begin(), 4, NoEffect{});
    CHECK(number(7) == moreMasterPlacesVersion);
}

TEST_CASE("an effect of a later version leaves its place on Master empty, and the file stays as it is")
{
    const std::string known =
        with(test::songWithMasterEffects(), numbered(masterEffectsVersion), numbered(songFile.version + 1));
    const OpenedSong song = opened(with(known, "\"kind\": \"filter\"", "\"kind\": \"shimmer\""));
    CHECK(song.song.masterEffects[1] == Effect{NoEffect{}});
    CHECK(song.song.masterEffects[3] == opened(known).song.masterEffects[3]);
    CHECK(song.report.losesParts);
    CHECK(song.report.keepOriginal());
    CHECK(song.report.repairs.empty());
    CHECK(song.report.newerParts.kept() == Lines{"Master FX 2: shimmer"});
}

TEST_CASE("effects on Master that another program has written wrong are repaired")
{
    const std::string text = test::songWithMasterEffects();
    const auto repairsOf = [](const OpenedSong& song) { return song.report.repairs.kept(); };
    const std::string filterIn = "\"place\": 2,\n        \"kind\": \"filter\"";

    const OpenedSong places = opened(with(text, filterIn, "\"place\": 9,\n        \"kind\": \"filter\""));
    CHECK(places.song.masterEffects[1] == Effect{NoEffect{}});
    CHECK(places.song.masterEffects[3] == opened(text).song.masterEffects[3]);
    CHECK(places.song.effects == opened(text).song.effects);
    CHECK(repairsOf(places) == Lines{"Left out: 1 effect without a valid place of its own"});

    const OpenedSong setting = opened(with(text, "\"cutoff\": 45", "\"cutoff\": 4"));
    CHECK(std::get<TrackFilter>(setting.song.masterEffects[1]).cutoff == Cutoff{Cutoff::lowest});
    CHECK(repairsOf(setting) == Lines{"Master FX 2: cutoff"});

    const OpenedSong noList = opened(with(test::sampleSong(), "\"master\": {", "\"master\": {\n    \"effects\": 5,"));
    CHECK(noList.song.masterEffects == MasterPlaces{});
    CHECK(repairsOf(noList) == Lines{"The master: effects"});
}

TEST_CASE("a song with a maximizer on Master opens, and is written back as it is")
{
    const std::string text = test::songWithMaximizer();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.masterEffects[0]
        == Effect{Maximizer{MaximizerLoudness{19}, MaximizerCeiling{-6}, MaximizerRelease{234}, false}});
    CHECK(songFile.version >= maximizerVersion);
    CHECK(maximizerVersion >= masterEffectsVersion); // Or a song with one would not say that it has it.
}

TEST_CASE("each half decibel of a maximizer comes back from the file as it was")
{
    Song song = opened(test::songWithMaximizer()).song;
    for (int half = MaximizerLoudness::lowest; half <= MaximizerLoudness::highest; ++half) {
        song.masterEffects[0] =
            Maximizer{.loudness = MaximizerLoudness{half}, .ceiling = MaximizerCeiling::clamped(-half)};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("the settings of a maximizer that another program has written wrong or left out are repaired")
{
    const Maximizer good = std::get<Maximizer>(opened(test::songWithMaximizer()).song.masterEffects[0]);
    const auto check = [&](const std::string& right, const std::string& wrong, const Lines& repairs,
                           const std::function<void(Maximizer&)>& change) {
        CAPTURE(right);
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithMaximizer(), right, wrong));
        Maximizer expected = good;
        change(expected);
        CHECK(song.song.masterEffects[0] == Effect{expected});
        CHECK(song.report.repairs.kept() == repairs);
    };
    const Maximizer usual;
    const auto loudness = [](int halves) {
        return [halves](Maximizer& maximizer) { maximizer.loudness = MaximizerLoudness{halves}; };
    };
    check("\"loudness\": 9.5", "\"loudness\": 24.5", {"Master FX 1: loudness"}, loudness(48));
    check("\"loudness\": 9.5", "\"loudness\": -1", {"Master FX 1: loudness"}, loudness(0));
    check("\"loudness\": 9.5", "\"loudness\": 9.6", {"Master FX 1: loudness"}, loudness(19));
    check("\"loudness\": 9.5,", "", {"Master FX 1: loudness missing"}, loudness(usual.loudness.value()));
    check("\"ceiling\": -3.0", "\"ceiling\": 0", {"Master FX 1: ceiling"},
        [](Maximizer& maximizer) { maximizer.ceiling = MaximizerCeiling{-2}; });
    check("\"ceiling\": -3.0,", "", {"Master FX 1: ceiling missing"},
        [&](Maximizer& maximizer) { maximizer.ceiling = usual.ceiling; });
    check("\"release_ms\": 234", "\"release_ms\": 1e300", {"Master FX 1: release_ms"},
        [](Maximizer& maximizer) { maximizer.release = MaximizerRelease{1000}; });
    check("\"release_ms\": 234", "\"release_ms\": \"slow\"", {"Master FX 1: release_ms"},
        [&](Maximizer& maximizer) { maximizer.release = usual.release; });
    const std::string kind = "\"kind\": \"maximizer\",\n        \"on\": ";
    check(kind + "false", kind + "0", {"Master FX 1: on"}, [](Maximizer& maximizer) { maximizer.isOn = true; });
}

TEST_CASE("a maximizer in FX 1 to 8 leaves its place empty, and the file stays as it is")
{
    const std::string text =
        with(with(test::songWithPumper(), "\"kind\": \"pumper\"", "\"kind\": \"maximizer\""), "\"sync\": false,", "");
    const OpenedSong song = opened(text);
    CHECK(song.song.effects[7] == Effect{NoEffect{}});
    CHECK(song.report.losesParts);
    CHECK(song.report.keepOriginal());
    CHECK(textOfSong(song.song).find("maximizer") == std::string::npos);
}

TEST_CASE("a song with a tube drive opens, and is written back as it is")
{
    const std::string text = test::songWithTubeDrive();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{TubeDrive{TubeDriveAmount{78}, TubeDriveTone{34}, TubeDriveVolume{-9}, false}});
}

TEST_CASE("only a song with a tube drive gets its number, also beside an EQ")
{
    CHECK(songFile.version >= tubeDriveVersion);
    Song song = opened(test::songWithEq()).song;
    song.effects[3] = TubeDrive{.isOn = false};
    CHECK(has(textOfSong(song), numbered(tubeDriveVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(eqVersion) + ","));
}

TEST_CASE("a tube drive on Master comes back from the file as it was, with the number of the effects there")
{
    Song song = opened(test::sampleSong()).song;
    song.masterEffects[1] = TubeDrive{TubeDriveAmount{78}, TubeDriveTone{34}, TubeDriveVolume{-9}, false};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(masterEffectsVersion) + ","));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("each half decibel of a tube drive comes back from the file as it was")
{
    Song song = opened(test::songWithTubeDrive()).song;
    for (int half = TubeDriveVolume::lowest; half <= TubeDriveVolume::highest; ++half) {
        song.effects[7] = TubeDrive{.volume = TubeDriveVolume{half}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("the settings of a tube drive that another program has written wrong are repaired")
{
    const TubeDrive good = std::get<TubeDrive>(opened(test::songWithTubeDrive()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(TubeDrive&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithTubeDrive(), right, wrong));
        TubeDrive expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"drive\": 78", "\"drive\": 101", "drive", [](TubeDrive& drive) { drive.drive = TubeDriveAmount{100}; });
    check("\"drive\": 78,", "", "drive missing", [](TubeDrive& drive) { drive.drive = TubeDrive{}.drive; });
    check("\"tone\": 34", "\"tone\": -1", "tone", [](TubeDrive& drive) { drive.tone = TubeDriveTone{0}; });
    check("\"tone\": 34", "\"tone\": \"dark\"", "tone", [](TubeDrive& drive) { drive.tone = TubeDrive{}.tone; });
    check("\"volume\": -4.5", "\"volume\": -4.4", "volume", [](TubeDrive&) {});
    check("\"volume\": -4.5", "\"volume\": 1e300", "volume",
        [](TubeDrive& drive) { drive.volume = TubeDriveVolume{48}; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](TubeDrive& drive) { drive.isOn = true; });
    check("\"tone\": 34", "\"tone\": 34, \"clean_bass\": 10", "clean_bass",
        [](TubeDrive& drive) { drive.cleanBass = TubeDriveBass{60}; });
    check("\"tone\": 34", "\"tone\": 34, \"clean_bass\": 900", "clean_bass",
        [](TubeDrive& drive) { drive.cleanBass = TubeDriveBass{500}; });
    check("\"tone\": 34", "\"tone\": 34, \"clean_bass\": \"low\"", "clean_bass", [](TubeDrive&) {});
    check("\"tone\": 34", "\"tone\": 34, \"mode\": \"fuzz\"", "mode", [](TubeDrive&) {});
}

TEST_CASE("a tube drive without Clean bass and in Tube mode writes no new fields and stays at its older version")
{
    Song song = opened(test::sampleSong()).song;
    song.effects[2] = TubeDrive{.drive = TubeDriveAmount{65}, .tone = TubeDriveTone{40}};
    const std::string plain = textOfSong(song);
    CHECK(has(plain, numbered(tubeDriveVersion) + ","));
    CHECK_FALSE(has(plain, "clean_bass"));
    CHECK_FALSE(has(plain, "\"mode\""));

    song.effects[2] = TubeDrive{.drive = TubeDriveAmount{65},
        .tone = TubeDriveTone{40},
        .cleanBass = TubeDriveBass{150},
        .mode = TubeDrive::Mode::transistor};
    const std::string upgraded = textOfSong(song);
    CHECK(has(upgraded, numbered(tubeDriveModesVersion) + ","));
    CHECK(has(upgraded, "\"clean_bass\": 150"));
    CHECK(has(upgraded, "\"mode\": \"transistor\""));
    const OpenedSong again = opened(upgraded);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("a song with an amp opens, and is written back as it is")
{
    const std::string text = test::songWithAmp();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Amp{AmpGain{78}, AmpBass{34}, AmpMid{12}, AmpTreble{91}, AmpVolume{7}, AmpSweetSpot{525},
            Amp::Model::britishCrunch, false}});
}

TEST_CASE("a song with a fuzz opens, and is written back as it is")
{
    const std::string text = test::songWithFuzz();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7] == Effect{Fuzz{FuzzDrive{82}, FuzzAmount{45}, FuzzTone{37}, FuzzVolume{7}, false}});
}

TEST_CASE("only a song with an amp gets its number, also beside a tube drive")
{
    CHECK(ampVersion > groupEffectsVersion); // Releases without the amp read up to this one, and call the song newer.
    CHECK(songFile.version >= ampVersion);
    Song song = opened(test::songWithTubeDrive()).song;
    song.effects[3] = Amp{.isOn = false};
    CHECK(has(textOfSong(song), numbered(ampVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(tubeDriveVersion) + ","));
}

TEST_CASE("only a song with a fuzz gets its number, also beside a tube drive")
{
    CHECK(songFile.version >= fuzzVersion);
    CHECK(fuzzVersion > 24); // Test 63 knows songs up to that one, so it says that a song with a fuzz is newer.
    Song song = opened(test::songWithTubeDrive()).song;
    song.effects[3] = Fuzz{.isOn = false};
    CHECK(has(textOfSong(song), numbered(fuzzVersion) + ","));
    CHECK(has(textOfSong(song), "\"oldestReader\": 2,"));
    song.effects[3] = Tremolo{};
    CHECK(has(textOfSong(song), numbered(tremoloVersion) + ","));
    song.effects[3] = NoEffect{};
    CHECK(has(textOfSong(song), numbered(tubeDriveVersion) + ","));
    song.trackGroups[2].effects[1] = Fuzz{};
    CHECK(has(textOfSong(song), numbered(fuzzVersion) + ","));
}

TEST_CASE("a fuzz on Master comes back from the file as it was, with its own number and not that of the effects there")
{
    Song song = opened(test::sampleSong()).song;
    song.masterEffects[1] = Fuzz{FuzzDrive{82}, FuzzAmount{45}, FuzzTone{37}, FuzzVolume{7}, false};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(std::max(fuzzVersion, masterEffectsVersion)) + ","));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("each half decibel of a fuzz comes back from the file as it was")
{
    Song song = opened(test::songWithFuzz()).song;
    for (int half = FuzzVolume::lowest; half <= FuzzVolume::highest; ++half) {
        song.effects[7] = Fuzz{.volume = FuzzVolume{half}};
        const OpenedSong again = opened(textOfSong(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("an amp on Master and each half decibel of its Volume come back from the file as they were")
{
    Song song = opened(test::sampleSong()).song;
    for (int half = AmpVolume::lowest; half <= AmpVolume::highest; ++half) {
        song.masterEffects[1] =
            Amp{AmpGain{78}, AmpBass{34}, AmpMid{12}, AmpTreble{91}, AmpVolume{half}, AmpSweetSpot{525},
                Amp::Model::britishCrunch, half % 2 == 0};
        const std::string text = textOfSong(song);
        CHECK(has(text, numbered(ampVersion) + ","));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
}

TEST_CASE("each model of an amp comes back from the file, and the file says nothing of the one at the start")
{
    using Model = Amp::Model;
    Song song = opened(test::sampleSong()).song;
    const auto check = [&](Model model, const std::string& name) {
        song.masterEffects[1] = Amp{.model = model};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"model\": \"" + name + "\""));
        const OpenedSong again = opened(text);
        CHECK(again.song.masterEffects[1] == song.masterEffects[1]);
        CHECK(again.report.repairs.empty());
    };
    check(Model::acoustic, "acoustic");
    check(Model::metal, "metal");
    check(Model::bass, "bass");
    check(Model::tinyRadio, "tiny_radio");
    check(Model::americanClean, "american_clean");
    check(Model::americanTweed, "american_tweed");
    check(Model::britishChime, "british_chime");
    song.masterEffects[1] = Amp{};
    CHECK_FALSE(has(textOfSong(song), "\"model\""));
    CHECK_FALSE(has(textOfSong(song), "\"box\""));
    CHECK_FALSE(has(textOfSong(song), "\"mic\""));
}

TEST_CASE("each Box and Mic of an amp comes back from the file, and defaults are omitted")
{
    using Box = Amp::Box;
    using Mic = Amp::Mic;
    Song song = opened(test::sampleSong()).song;
    const auto checkBox = [&](Box box, const std::string& name) {
        song.masterEffects[1] = Amp{.box = box};
        const std::string text = textOfSong(song);
        CHECK(has(text, "\"box\": \"" + name + "\""));
        CHECK_FALSE(has(text, "\"mic\""));
        CHECK(has(text, numbered(ampCabMicVersion) + ","));
        const OpenedSong again = opened(text);
        CHECK(again.song.masterEffects[1] == song.masterEffects[1]);
        CHECK(again.report.repairs.empty());
    };
    checkBox(Box::smallBox, "small");
    checkBox(Box::open, "open");
    checkBox(Box::wall, "wall");
    checkBox(Box::direct, "direct");

    const auto checkMic = [&](Mic mic, const std::string& name) {
        song.masterEffects[1] = Amp{.mic = mic};
        const std::string text = textOfSong(song);
        CHECK_FALSE(has(text, "\"box\""));
        CHECK(has(text, "\"mic\": \"" + name + "\""));
        CHECK(has(text, numbered(ampCabMicVersion) + ","));
        const OpenedSong again = opened(text);
        CHECK(again.song.masterEffects[1] == song.masterEffects[1]);
        CHECK(again.report.repairs.empty());
    };
    checkMic(Mic::nearRim, "near_rim");
    checkMic(Mic::farCenter, "far_center");
    checkMic(Mic::farRim, "far_rim");

    song.masterEffects[1] = Amp{.model = Amp::Model::metal, .box = Box::wall, .mic = Mic::farCenter};
    const std::string bothText = textOfSong(song);
    CHECK(has(bothText, "\"box\": \"wall\""));
    CHECK(has(bothText, "\"mic\": \"far_center\""));
    const OpenedSong bothAgain = opened(bothText);
    CHECK(bothAgain.song.masterEffects[1] == song.masterEffects[1]);
    CHECK(bothAgain.report.repairs.empty());
}

TEST_CASE("the settings of an amp that another program has written wrong are repaired")
{
    const Amp good = std::get<Amp>(opened(test::songWithAmp()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Amp&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithAmp(), right, wrong));
        Amp expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"gain\": 78", "\"gain\": 101", "gain", [](Amp& amp) { amp.gain = AmpGain{100}; });
    check("\"gain\": 78,", "", "gain missing", [](Amp& amp) { amp.gain = Amp{}.gain; });
    check("\"bass\": 34", "\"bass\": -1", "bass", [](Amp& amp) { amp.bass = AmpBass{0}; });
    check("\"mid\": 12", "\"mid\": \"some\"", "mid", [](Amp& amp) { amp.mid = Amp{}.mid; });
    check("\"treble\": 91", "\"treble\": 1e300", "treble", [](Amp& amp) { amp.treble = AmpTreble{100}; });
    check("\"volume\": 3.5", "\"volume\": -99", "volume",
        [](Amp& amp) { amp.volume = AmpVolume{AmpVolume::lowest}; });
    check("\"volume\": 3.5", "\"volume\": 3.5, \"sweet_spot\": 100", "sweet_spot",
        [](Amp& amp) { amp.sweetSpot = AmpSweetSpot{AmpSweetSpot::lowest}; });
    check("\"volume\": 3.5", "\"volume\": 3.5, \"sweet_spot\": \"low\"", "sweet_spot", [](Amp&) {});
    check("\"volume\": 3.5", "\"volume\": 3.5, \"model\": \"glass\"", "model", [](Amp&) {});
    check("\"volume\": 3.5", "\"volume\": 3.5, \"box\": \"huge\"", "box", [](Amp&) {});
    check("\"volume\": 3.5", "\"volume\": 3.5, \"mic\": \"behind\"", "mic", [](Amp&) {});
    check("\"volume\": 3.5", "\"volume\": 3.5, \"model\": 2", "model", [](Amp&) {});
    check("\"on\": false", "\"on\": \"no\"", "on", [](Amp& amp) { amp.isOn = true; });
}

TEST_CASE("the settings of a fuzz that another program has written wrong are repaired")
{
    const Fuzz good = std::get<Fuzz>(opened(test::songWithFuzz()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Fuzz&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithFuzz(), right, wrong));
        Fuzz expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"drive\": 82", "\"drive\": 101", "drive", [](Fuzz& fuzz) { fuzz.drive = FuzzDrive{100}; });
    check("\"fuzz\": 45", "\"fuzz\": -1", "fuzz", [](Fuzz& fuzz) { fuzz.fuzz = FuzzAmount{0}; });
    check("\"fuzz\": 45,", "", "fuzz missing", [](Fuzz& fuzz) { fuzz.fuzz = Fuzz{}.fuzz; });
    check("\"tone\": 37", "\"tone\": \"dark\"", "tone", [](Fuzz& fuzz) { fuzz.tone = Fuzz{}.tone; });
    check("\"volume\": 3.5", "\"volume\": 3.6", "volume", [](Fuzz&) {});
    check("\"volume\": 3.5", "\"volume\": -1e300", "volume", [](Fuzz& fuzz) { fuzz.volume = FuzzVolume{-24}; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](Fuzz& fuzz) { fuzz.isOn = true; });
}

TEST_CASE("row Mix is saved only when not 100%, bumps formatVersion to 31, and leaves default songs byte-identical")
{
    CHECK(effectMixVersion > 30); // Test 70 reads up to 30, and would lose row Mix.
    CHECK(songFile.version >= effectMixVersion);
    const std::vector<Effect> defaults{TrackFilter{}, Eq{}, TubeDrive{}, Pumper{}, Gate{}, Tremolo{}, Amp{}, Fuzz{},
        Crusher{}, Distortion{}};
    const std::vector<Effect> halfWet{TrackFilter{.mix = EffectMix{55}}, Eq{.mix = EffectMix{55}},
        TubeDrive{.mix = EffectMix{55}}, Pumper{.mix = EffectMix{55}}, Gate{.mix = EffectMix{55}},
        Tremolo{.mix = EffectMix{55}}, Amp{.mix = EffectMix{55}}, Fuzz{.mix = EffectMix{55}},
        Crusher{.mix = EffectMix{55}}, Distortion{.mix = EffectMix{55}}};

    // Existing song with a strip and Master filter at 100% writes no "mix" field and stays below version 31.
    Song plain = opened(test::sampleSong()).song;
    plain.trackGroups[0].effects[0] = TrackFilter{.cutoff = Cutoff{1200}};
    plain.masterEffects[0] = TubeDrive{.drive = TubeDriveAmount{40}};
    const std::string plainText = textOfSong(plain);
    CHECK_FALSE(has(plainText, "\"mix\""));
    CHECK_FALSE(has(plainText, numbered(effectMixVersion) + ","));
    CHECK(opened(plainText).song == plain);

    // Every mixable effect at 100% writes no "mix", and at 55% writes "mix": 55 with formatVersion 31.
    for (std::size_t i = 0; i < defaults.size(); ++i) {
        CAPTURE(i);
        Song atFull = opened(test::sampleSong()).song;
        atFull.masterEffects[0] = defaults[i];
        atFull.trackGroups[1].effects[0] = defaults[i];
        const std::string fullText = textOfSong(atFull);
        CHECK_FALSE(has(fullText, "\"mix\""));
        CHECK(opened(fullText).song == atFull);

        Song atHalf = opened(test::sampleSong()).song;
        atHalf.masterEffects[0] = halfWet[i];
        atHalf.trackGroups[1].effects[0] = halfWet[i];
        const std::string halfText = textOfSong(atHalf);
        CHECK(has(halfText, "\"mix\": 55"));
        CHECK(has(halfText, numbered(effectMixVersion) + ","));
        const OpenedSong loaded = opened(halfText);
        CHECK_FALSE(loaded.report.keepOriginal());
        CHECK(loaded.report.repairs.empty());
        CHECK(loaded.song == atHalf);
    }

    // Invalid mix values are repaired cleanly.
    Song withMix = opened(test::sampleSong()).song;
    withMix.masterEffects[0] = TrackFilter{.mix = EffectMix{40}};
    const std::string good = textOfSong(withMix);
    const OpenedSong tooHigh = opened(with(good, "\"mix\": 40", "\"mix\": 150"));
    CHECK(std::get<TrackFilter>(tooHigh.song.masterEffects[0]).mix == EffectMix{100});
    CHECK(tooHigh.report.repairs.kept() == Lines{"Master FX 1: mix"});
    const OpenedSong wrongType = opened(with(good, "\"mix\": 40", "\"mix\": \"half\""));
    CHECK(std::get<TrackFilter>(wrongType.song.masterEffects[0]).mix == EffectMix{100});
    CHECK(wrongType.report.repairs.kept() == Lines{"Master FX 1: mix"});
}

TEST_CASE("fuzz Octave and Starve are omitted at 0%, bump formatVersion to 31 when non-zero, and repair cleanly")
{
    CHECK(fuzzOctaveStarveVersion == 31);
    CHECK(songFile.version >= fuzzOctaveStarveVersion);

    // At 0%/0%, existing Fuzz songs stay byte-identical at fuzzVersion (25) with neither field written.
    const OpenedSong baseline = opened(test::songWithFuzz());
    CHECK(std::get<Fuzz>(baseline.song.effects[7]).octave == FuzzOctave{0});
    CHECK(std::get<Fuzz>(baseline.song.effects[7]).starve == FuzzStarve{0});
    const std::string baselineText = textOfSong(baseline.song);
    CHECK(baselineText == test::songWithFuzz());
    CHECK_FALSE(has(baselineText, "\"octave\""));
    CHECK_FALSE(has(baselineText, "\"starve\""));

    // Octave alone, Starve alone, and both together bump formatVersion to 31 and round-trip cleanly.
    for (const auto& [octave, starve] : std::vector<std::pair<int, int>>{{80, 0}, {0, 75}, {80, 75}}) {
        CAPTURE(octave);
        CAPTURE(starve);
        Song song = baseline.song;
        auto& fuzz = std::get<Fuzz>(song.effects[7]);
        fuzz.octave = FuzzOctave{octave};
        fuzz.starve = FuzzStarve{starve};
        const std::string text = textOfSong(song);
        CHECK(has(text, numbered(fuzzOctaveStarveVersion) + ","));
        CHECK(has(text, "\"octave\": " + std::to_string(octave)) == (octave != 0));
        CHECK(has(text, "\"starve\": " + std::to_string(starve)) == (starve != 0));
        const OpenedSong loaded = opened(text);
        CHECK_FALSE(loaded.report.keepOriginal());
        CHECK(loaded.report.repairs.empty());
        CHECK(loaded.song == song);
    }

    // Out-of-range or wrong-type values are repaired cleanly.
    Song both = baseline.song;
    std::get<Fuzz>(both.effects[7]).octave = FuzzOctave{80};
    std::get<Fuzz>(both.effects[7]).starve = FuzzStarve{75};
    const std::string good = textOfSong(both);
    const OpenedSong highOctave = opened(with(good, "\"octave\": 80", "\"octave\": 150"));
    CHECK(std::get<Fuzz>(highOctave.song.effects[7]).octave == FuzzOctave{100});
    CHECK(highOctave.report.repairs.kept() == Lines{"FX 8: octave"});
    const OpenedSong badStarve = opened(with(good, "\"starve\": 75", "\"starve\": \"dead\""));
    CHECK(std::get<Fuzz>(badStarve.song.effects[7]).starve == FuzzStarve{0});
    CHECK(badStarve.report.repairs.kept() == Lines{"FX 8: starve"});
}

TEST_CASE("pumper custom curve is omitted when off, bumps formatVersion to 32 when set, and repairs cleanly")
{
    CHECK(pumperCurveVersion == 32);
    CHECK(songFile.version >= pumperCurveVersion);

    // Without a custom curve, existing Pumper songs remain 100% byte-identical at pumperVersion (20).
    const OpenedSong baseline = opened(test::songWithPumper());
    CHECK_FALSE(std::get<Pumper>(baseline.song.effects[7]).customCurve.has_value());
    const std::string baselineText = textOfSong(baseline.song);
    CHECK(baselineText == test::songWithPumper());
    CHECK(has(baselineText, numbered(pumperVersion) + ","));
    CHECK_FALSE(has(baselineText, "\"custom_curve\""));

    // With a custom curve in FX 1-8, 4-track strip, or Master, formatVersion bumps to 32 and round-trips cleanly.
    const PumperCurve curve = doublePumperCurve();
    for (int rack = 0; rack < 3; ++rack) {
        CAPTURE(rack);
        Song song = opened(test::sampleSong()).song;
        Pumper withCurve{.depth = PumperDepth{85}, .isOn = false, .customCurve = curve};
        (rack == 0 ? song.effects[3] : rack == 1 ? song.trackGroups[2].effects[1] : song.masterEffects[0]) = withCurve;
        const std::string text = textOfSong(song);
        CHECK(has(text, numbered(pumperCurveVersion) + ","));
        CHECK(has(text, "\"custom_curve\": ["));
        const OpenedSong loaded = opened(text);
        CHECK_FALSE(loaded.report.keepOriginal());
        CHECK(loaded.report.repairs.empty());
        CHECK(loaded.song == song);
    }

    // Damaged custom_curve values repair cleanly and report FX 8: custom_curve.
    Song withCustom = baseline.song;
    std::get<Pumper>(withCustom.effects[7]).customCurve =
        makePumperCurve({{PumperCurveX{0}, PumperCurveY{10}}, {PumperCurveX{50}, PumperCurveY{60}},
            {PumperCurveX{100}, PumperCurveY{95}}});
    const std::string good = textOfSong(withCustom);

    const OpenedSong clampedY = opened(with(good, "\"y\": 60", "\"y\": 180"));
    REQUIRE(std::get<Pumper>(clampedY.song.effects[7]).customCurve.has_value());
    CHECK(std::get<Pumper>(clampedY.song.effects[7]).customCurve->points[1].y == PumperCurveY{100});
    CHECK(clampedY.report.repairs.kept() == Lines{"FX 8: custom_curve"});

    const OpenedSong unsorted = opened(with(good, "\"x\": 50", "\"x\": 100"));
    const OpenedSong reversed = opened(with(unsorted.song == withCustom ? good : good, "\"x\": 0", "\"x\": 80"));
    REQUIRE(std::get<Pumper>(reversed.song.effects[7]).customCurve.has_value());
    CHECK(std::get<Pumper>(reversed.song.effects[7]).customCurve->isValid());
    CHECK(reversed.report.repairs.kept() == Lines{"FX 8: custom_curve"});

    const std::size_t curveStart = good.find("\"custom_curve\": [");
    REQUIRE(curveStart != std::string::npos);
    const std::size_t curveEnd = good.find("]", curveStart);
    REQUIRE(curveEnd != std::string::npos);
    const std::string onePoint =
        good.substr(0, curveStart) + "\"custom_curve\": [{\"x\": 0, \"y\": 50}]" + good.substr(curveEnd + 1);
    const OpenedSong tooFew = opened(onePoint);
    CHECK_FALSE(std::get<Pumper>(tooFew.song.effects[7]).customCurve.has_value());
    CHECK(tooFew.report.repairs.kept() == Lines{"FX 8: custom_curve"});
}

TEST_CASE("chorus round-trips at formatVersion 33, omits clean_bass when off, repairs bad fields, and keeps older songs byte-identical")
{
    CHECK(chorusVersion == 33);
    CHECK(songFile.version >= chorusVersion);

    // Older songs without Chorus stay byte-identical and keep their original formatVersion.
    const std::string olderBefore = test::songWithDistortion();
    const OpenedSong olderLoaded = opened(olderBefore);
    CHECK_FALSE(olderLoaded.report.keepOriginal());
    CHECK(textOfSong(olderLoaded.song) == olderBefore);

    // Hand-written v33 Chorus song opens cleanly and round-trips byte-identically.
    const OpenedSong loaded = opened(test::songWithChorus());
    CHECK_FALSE(loaded.report.keepOriginal());
    CHECK(loaded.report.repairs.empty());
    const Chorus expected{.sync = true,
        .steps = ChorusSteps{32},
        .speed = ChorusSpeed{125},
        .depth = ChorusDepth{65},
        .voices = ChorusVoices{6},
        .stereo = ChorusStereo{90},
        .cleanBass = ChorusBass{150},
        .warm = true,
        .mix = ChorusMix{75},
        .isOn = false};
    CHECK(loaded.song.effects[7] == Effect{expected});
    CHECK(textOfSong(loaded.song) == test::songWithChorus());

    // Default Chorus with cleanBass off omits "clean_bass" and still writes formatVersion 33 across all racks.
    Song song = opened(test::sampleSong()).song;
    song.effects[0] = Pumper{.customCurve = doublePumperCurve()};
    const std::string curveOnly = textOfSong(song);
    CHECK(has(curveOnly, numbered(32) + ","));
    CHECK(textOfSong(opened(curveOnly).song) == curveOnly);
    song.effects[1] = RingMod{.mix = RingModMix{25}};
    song.effects[2] = Chorus{};
    song.trackGroups[0].effects[1] = Chorus{.voices = ChorusVoices{1}, .mix = ChorusMix{100}};
    song.masterEffects[3] = Chorus{.sync = true, .steps = ChorusSteps{1, 4}, .cleanBass = ChorusBass{80}, .warm = true};
    const std::string written = textOfSong(song);
    CHECK(has(written, numbered(chorusVersion) + ","));
    const OpenedSong back = opened(written);
    CHECK_FALSE(back.report.keepOriginal());
    CHECK(back.report.repairs.empty());
    CHECK(back.song == song);

    // Clean bass omitted when off.
    Song onlyDefault = opened(test::sampleSong()).song;
    onlyDefault.masterEffects[0] = Chorus{};
    const std::string defaultText = textOfSong(onlyDefault);
    CHECK_FALSE(has(defaultText, "\"clean_bass\""));
    CHECK(opened(defaultText).song == onlyDefault);

    // Out-of-range and wrong-type values repair cleanly.
    const std::string base = test::songWithChorus();
    const OpenedSong badVoices = opened(with(base, "\"voices\": 6", "\"voices\": 99"));
    CHECK(std::get<Chorus>(badVoices.song.effects[7]).voices == ChorusVoices{8});
    CHECK(badVoices.report.repairs.kept() == Lines{"FX 8: voices"});
    const OpenedSong badBass = opened(with(base, "\"clean_bass\": 150", "\"clean_bass\": 10"));
    CHECK(std::get<Chorus>(badBass.song.effects[7]).cleanBass == ChorusBass{60});
    CHECK(badBass.report.repairs.kept() == Lines{"FX 8: clean_bass"});
    const OpenedSong badWarm = opened(with(base, "\"warm\": true", "\"warm\": 123"));
    CHECK(std::get<Chorus>(badWarm.song.effects[7]).warm == false);
    CHECK(badWarm.report.repairs.kept() == Lines{"FX 8: warm"});
    const OpenedSong badMix = opened(with(base, "\"mix\": 75", "\"mix\": -5"));
    CHECK(std::get<Chorus>(badMix.song.effects[7]).mix == ChorusMix{0});
    CHECK(badMix.report.repairs.kept() == Lines{"FX 8: mix"});
}

TEST_CASE("Tiny speaker needs version 33 only while the song uses it")
{
    Song song = opened(test::sampleSong()).song;
    const auto original = textOfSong(song);
    const auto previous = song.masterEffects[1];
    using Speaker = TinySpeaker::Speaker;
    for (auto speaker : {Speaker::phone, Speaker::pocketRadio, Speaker::toy, Speaker::oldTv, Speaker::megaphone}) {
        song.masterEffects[1] = TinySpeaker{.speaker = speaker, .size{0}, .dirt{81}, .battery{7},
            .noise{100}, .volume{-143}, .isOn = false, .mix{42}};
        const auto text = textOfSong(song);
        CHECK(has(text, numbered(33)));
        auto again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
    }
    song.masterEffects[1] = previous;
    CHECK(textOfSong(song) == original);
}

TEST_CASE("stutter automation alone needs v33 and preserves the Hold note")
{
    Song song = opened(test::sampleSong()).song;
    song.patterns[0].automation[{0, 1}].changes = {{"effect.1.stutter.hold", "on"}};
    const auto text = textOfSong(song);
    CHECK(has(text, numbered(33) + ","));
    CHECK(opened(text).song == song);
}

TEST_CASE("stutter settings round trip on every rack in v33")
{
    Song song = opened(test::sampleSong()).song;
    const Stutter fill{.length = StutterLength{10}, .every = StutterEvery{6}, .chance = StutterChance{43},
        .pitch = StutterPitch{-8}, .fade = StutterFade{-50}, .slowDown = StutterSlow{60}, .reverse = true,
        .chop = true, .isOn = false, .mix = EffectMix{72}};
    song.effects[7] = song.trackGroups[3].effects[0] = song.masterEffects[1] = fill;
    const auto text = textOfSong(song);
    CHECK(has(text, numbered(33) + ","));
    CHECK(opened(text).song == song);
}

TEST_CASE("a mixed v33 song keeps six distinct effects and their automation names")
{
    Song song = opened(test::sampleSong()).song;
    song.masterEffects[0] = Pumper{.customCurve = doublePumperCurve()};
    const auto original = textOfSong(song);
    REQUIRE(has(original, numbered(32) + ","));
    const auto previous = song.effects;
    song.effects[0] = RingMod{.frequency = RingModFrequency{640}};
    song.effects[1] = Chorus{.warm = true};
    song.effects[2] = TinySpeaker{.speaker = TinySpeaker::Speaker::toy};
    song.effects[3] = Stutter{.pitch = StutterPitch{7}, .chop = true};
    song.effects[4] = Flanger{.feedback = FlangerFeedback{-35}, .throughZero = true};
    song.effects[5] = Vinyl{.year = VinylYear{1950}, .noise = VinylNoise{12}};
    auto& notes = song.patterns[0].automation;
    const auto previousNotes = notes;
    notes[{0, 1}].changes = {{"effect.1.ring_mod.wave", 41.0}, {"effect.2.chorus.depth", 65.0},
        {"effect.3.tiny_speaker.noise", 12.0}, {"effect.4.stutter.hold", "on"},
        {"effect.5.flanger.feedback", -42.0}, {"effect.6.vinyl.stop", "on"}};
    const auto text = textOfSong(song);
    CHECK(has(text, numbered(33) + ","));
    for (const std::string kind : {"ring_mod", "chorus", "tiny_speaker", "stutter", "flanger", "vinyl"})
        CHECK(has(text, "\"kind\": \"" + kind + "\""));
    auto loaded = opened(text);
    CHECK(loaded.report.repairs.empty());
    CHECK(loaded.song == song);
    CHECK(textOfSong(loaded.song) == text);
    loaded.song.effects = previous;
    loaded.song.patterns[0].automation = previousNotes;
    CHECK(textOfSong(loaded.song) == original);
}

TEST_CASE("a song with a flanger opens at v33, round-trips byte-identically, and leaves older songs unchanged")
{
    CHECK(flangerVersion == 33);
    CHECK(songFile.version >= flangerVersion);

    // Existing songs without Flanger stay byte-identical at their original version.
    const OpenedSong older = opened(test::songWithDistortion());
    CHECK(withoutAppVersion(textOfSong(older.song)) == withoutAppVersion(test::songWithDistortion()));
    const OpenedSong plain = opened(test::sampleSong());
    CHECK(withoutAppVersion(textOfSong(plain.song)) == withoutAppVersion(test::sampleSong()));

    // A song with a Flanger in FX 8 opens at v33 and writes back byte-identically.
    const std::string text = test::songWithFlanger();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(song.report.repairs.empty());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Flanger{.sync = true,
            .steps = FlangerSteps{32},
            .speed = FlangerSpeed{125},
            .depth = FlangerDepth{75},
            .delay = FlangerDelay{25},
            .feedback = FlangerFeedback{-65},
            .stereo = FlangerStereo{80},
            .mix = FlangerMix{55},
            .throughZero = true,
            .isOn = false}});

    // Flanger on a 4-track strip and on Master also uses v33 and round-trips cleanly.
    Song onStripAndMaster = plain.song;
    onStripAndMaster.trackGroups[1].effects[2] = Flanger{.mix = FlangerMix{30}, .throughZero = true};
    onStripAndMaster.masterEffects[0] = Flanger{.delay = FlangerDelay{100}, .feedback = FlangerFeedback{95}};
    const std::string stripMasterText = textOfSong(onStripAndMaster);
    CHECK(has(stripMasterText, numbered(flangerVersion) + ","));
    const OpenedSong reopened = opened(stripMasterText);
    CHECK_FALSE(reopened.report.keepOriginal());
    CHECK(reopened.report.repairs.empty());
    CHECK(reopened.song == onStripAndMaster);
}

TEST_CASE("the settings of a flanger that another program has written wrong are repaired")
{
    const Flanger good = std::get<Flanger>(opened(test::songWithFlanger()).song.effects[7]);
    const auto check = [&](const std::string& right, const std::string& wrong, const std::string& name,
                           const std::function<void(Flanger&)>& change) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(test::songWithFlanger(), right, wrong));
        Flanger expected = good;
        change(expected);
        CHECK(song.song.effects[7] == Effect{expected});
        CHECK(song.report.repairs.kept() == Lines{"FX 8: " + name});
    };
    check("\"sync\": true", "\"sync\": \"yes\"", "sync", [](Flanger& f) { f.sync = false; });
    check("\"speed_steps\": 32", "\"speed_steps\": 128", "speed_steps", [](Flanger& f) { f.steps = FlangerSteps{64}; });
    check("\"speed_hz\": 1.25", "\"speed_hz\": 99", "speed_hz", [](Flanger& f) { f.speed = FlangerSpeed{1000}; });
    check("\"depth\": 75", "\"depth\": -5", "depth", [](Flanger& f) { f.depth = FlangerDepth{0}; });
    check("\"delay_ms\": 2.5", "\"delay_ms\": 0.05", "delay_ms", [](Flanger& f) { f.delay = FlangerDelay{2}; });
    check("\"feedback\": -65", "\"feedback\": -100", "feedback", [](Flanger& f) { f.feedback = FlangerFeedback{-95}; });
    check("\"feedback\": -65", "\"feedback\": 100", "feedback", [](Flanger& f) { f.feedback = FlangerFeedback{95}; });
    check("\"stereo\": 80", "\"stereo\": 150", "stereo", [](Flanger& f) { f.stereo = FlangerStereo{100}; });
    check("\"mix\": 55", "\"mix\": -1", "mix", [](Flanger& f) { f.mix = FlangerMix{0}; });
    check("\"through_zero\": true", "\"through_zero\": 1", "through_zero", [](Flanger& f) { f.throughZero = false; });
    check("\"on\": false", "\"on\": \"no\"", "on", [](Flanger& f) { f.isOn = true; });
}
