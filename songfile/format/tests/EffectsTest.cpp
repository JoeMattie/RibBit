// The rack of effects in the song file.

#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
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
    expected.effects[7] = Delay{EchoSteps{6}, EchoSteps{4}, Repeats{45}, HighCut{12345}, Volume{61}, false};
    CHECK(song.song == expected);
}

TEST_CASE("the usual effects have the values that all songs without a word about them were saved with")
{
    EffectPlaces always; // Never to be changed, or old songs would sound different.
    always[0] = Delay{EchoSteps{2}, EchoSteps{3}, Repeats{30}, HighCut{4000}, Volume{70}, true};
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
    CHECK(std::get<Delay>(settings.song.effects[7]).left == EchoSteps{1});
    CHECK(repairsOf(settings) == Lines{"FX 8: left"});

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
            Volume{61}, false}});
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
        CHECK(song.song.effects[7] == Effect{TrackFilter{type, Cutoff{2345}, Resonance{67}, false}});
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
    const TrackFilter good{TrackFilter::Type::band, Cutoff{2345}, Resonance{67}, false};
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
}

TEST_CASE("a song with a compressor opens, and is written back as it is")
{
    const std::string text = test::songWithCompressor();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Compressor{CompressorThreshold{-23}, CompressorRatio{7}, CompressorAttack{45}, CompressorRelease{678},
            CompressorGain{15}, false}});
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
            PumperRelease{45}, PumperShape{23}, PumperShift{-9}, false}});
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
        [](Pumper& pumper) { pumper.steps = PumperSteps{1}; });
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

TEST_CASE("a song with a gate opens, and is written back as it is")
{
    const std::string text = test::songWithGate();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    CHECK(song.song.effects[7]
        == Effect{Gate{GateThreshold{-23}, GateAttack{45}, GateHold{123}, GateRelease{678}, false}});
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
    const Eq expected{.bands = {{{Type::pass, EqFrequency{20}, EqGain{0}, EqQ{3}},
                          {Type::bell, EqFrequency{345}, EqGain{-15}, EqQ{13}},
                          {Type::bell, EqFrequency{1000}, EqGain{1}, EqQ{10}},
                          {Type::bell, EqFrequency{6789}, EqGain{36}, EqQ{100}},
                          {Type::shelf, EqFrequency{20000}, EqGain{-36}, EqQ{7}}}},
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
    check("\"frequency\": 345", "\"frequency\": 19", "FX 8, band 2: frequency",
        withSecond([](EqBand& band) { band.frequency = EqFrequency{20}; }));

    Eq usualType = good;
    usualType.bands[0].type = EqBand::Type::shelf;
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
