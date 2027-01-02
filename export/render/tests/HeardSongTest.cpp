#include "export/render/HeardSong.h"

#include "core/edit/Editor.h"
#include "core/edit/TrackLockCommands.h"
#include "core/model/Racks.h"
#include "export/render/RenderForExport.h"
#include "export/render/tests/TestSound.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <string>
#include <variant>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Two tracks. Track 2 has a glide, a stop and a break that makes the pattern shorter, and a sound that rings on for a
/// long time.
Song twoTracks()
{
    Song song = songWithFourPatterns();
    song.name = "Two tracks";
    song.instruments.push_back({.name = "Long", .controls = {{"release", 3000.0}}});
    auto& pattern = song.patterns[0];
    pattern.at({0, 0}) = Note{};
    pattern.at({0, 2}) = Stop{};
    const InstrumentNumber longOne{2};
    pattern.at({1, 1}) = Note{.pitch = Pitch{50}, .instrument = longOne};
    pattern.at({1, 3}) = Note{.pitch = Pitch{62}, .instrument = longOne, .glide = true};
    pattern.at({1, 5}) = Stop{};
    pattern.at({1, 6}) = Note{.pitch = Pitch{57}, .instrument = longOne};
    pattern.at({1, 9}) = PatternBreak{};
    song.order.push_back(Column::with(pattern.id));
    return song;
}

/// The same with a track in the second row, so that it is number 5 of the song.
Song twoRows()
{
    Song song = twoTracks();
    song.patterns[1].at({0, 0}) = Note{.pitch = Pitch{64}};
    song.patterns[1].at({0, 4}) = Note{.pitch = Pitch{67}};
    song.order.back().at(1) = song.patterns[1].id;
    return song;
}

/// The breaks stay, because they still end the pattern.
Song withoutNotesOfFirstPattern(Song song)
{
    for (auto& track : song.patterns[0].slots)
        for (Slot& slot : track)
            if (!std::holds_alternative<PatternBreak>(slot))
                slot = Empty{};
    return song;
}

Sound playback(const Song& song, double tailSeconds)
{
    Sound sound;
    const RenderOptions options{.sampleRate = 44100, .longestTailSeconds = tailSeconds};
    REQUIRE(renderSong(song, options, [&](StereoBlock block) -> Status {
        sound.add(block);
        return Done{};
    }).ok());
    return sound;
}

Sound exported(const Song& song)
{
    const TemporaryFolder folder;
    auto rendered = renderForExport(song, {.scratchFolder = folder.path});
    REQUIRE(rendered.ok());
    RenderedSong sound = std::move(rendered).value();
    return playAll(sound);
}

std::string reason(const Song& song)
{
    const auto why = whyNothingToExport(song);
    return why ? why->message : "";
}

/// With Track Lock on, and with one pattern in two rows. Each track has a pitch of its own.
Song lockedSong()
{
    Song song = twoTracks();
    song.order.at(1).at(2) = song.patterns[0].id;
    song.instruments.clear();
    for (int number = 1; number <= trackCount; ++number)
        song.instruments.push_back({.name = "Sound", .controls = {{"tune", static_cast<double>(number)}}});
    Editor editor{song};
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    return editor.song();
}

} // namespace

TEST_CASE("a file has the same samples as playback when a track is silent, and its break still ends the pattern")
{
    Song song = twoTracks();
    SUBCASE("muted") { song.tracks[1].mute = true; }
    SUBCASE("another track is on solo") { song.tracks[0].solo = true; }
    SUBCASE("its volume is 0") { song.tracks[1].volume = Volume{0}; }
    const Sound played = playback(song, 0);
    const Sound file = exported(song);
    REQUIRE(played.left.size() == static_cast<std::size_t>(songFrames(song, 44100)));
    REQUIRE(played.left.size() < 44100 * 3); // Twice 9 steps and not twice 32.
    REQUIRE(*std::ranges::max_element(played.left) > 0.05f);
    REQUIRE(file.left.size() >= played.left.size());
    CHECK(std::equal(played.left.begin(), played.left.end(), file.left.begin()));
    CHECK(std::equal(played.right.begin(), played.right.end(), file.right.begin()));
}

TEST_CASE("four tracks that are silent together are left out and named, and the file sounds as playback does")
{
    Song song = twoRows();
    SUBCASE("muted")
    {
        song.trackGroups[0].mute = true;
        CHECK(leftOutTracks(song).muted == std::vector{0, 1});
        CHECK(leftOutTracks(song).throughSolo.empty());
    }
    SUBCASE("others are on solo")
    {
        song.trackGroups[1].solo = true;
        song.tracks[1].mute = true;
        CHECK(leftOutTracks(song).muted == std::vector{1});
        CHECK(leftOutTracks(song).throughSolo == std::vector{0});
    }
    const Sound file = exported(song), played = playback(song, 0);
    REQUIRE(*std::ranges::max_element(file.left) > 0.05f);
    REQUIRE(file.left.size() >= played.left.size());
    CHECK(std::equal(played.left.begin(), played.left.end(), file.left.begin()));

    CHECK(file.left == exported(withoutNotesOfFirstPattern(song)).left);
}

TEST_CASE("four tracks that are turned down to 0 still drive shared effects in the file, as in playback")
{
    Song song = twoRows();
    SUBCASE("a compressor")
    {
        song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}};
    }
    SUBCASE("an EQ with Threshold")
    {
        Eq eq;
        eq.bands[0] = {.type = EqBand::Type::lowShelf, .frequency = EqFrequency{2000},
            .gain = EqGain{-24}, .threshold = EqThreshold{-24}};
        song.effects[0] = eq;
        song.tracks[4].volume = Volume{20};
        SUBCASE("Threshold comes from an automation note")
        {
            std::get<Eq>(song.effects[0]).bands[0].threshold.reset();
            song.patterns[1].automation[{0, 0}].changes["effect.1.eq.band.1.threshold"] = -24.0;
        }
        SUBCASE("Threshold is set in the mixer") {}
    }
    SUBCASE("a filter with Follow")
    {
        song.effects[0] = TrackFilter{.cutoff = Cutoff{200}, .follow = Follow{100}};
        song.tracks[4].volume = Volume{40}; // By itself, it does not open the filter all the way.
    }
    for (const std::size_t track : {0, 1, 4})
        song.tracks[track].sends[0] = Volume{100};
    song.trackGroups[0].volume = Volume{0};
    CHECK(leftOutTracks(song).muted.empty());
    const Sound file = exported(song), played = playback(song, 0);
    REQUIRE(*std::ranges::max_element(played.left) > 0.01f);
    REQUIRE(file.left.size() >= played.left.size());
    CHECK(std::equal(played.left.begin(), played.left.end(), file.left.begin()));
    song.trackGroups[0].mute = true;
    CHECK(exported(song).left != file.left);
}

TEST_CASE("four tracks that are turned down to 0 make a file longer only where they squash a track that is heard")
{
    Song song = twoRows();
    const auto send = [&song](std::initializer_list<std::size_t> tracks) {
        for (const std::size_t track : tracks)
            song.tracks[track].sends[2] = Volume{100};
    };
    const Compressor strong{.threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}};
    song.effects[2] = strong;
    song.trackGroups[0].volume = Volume{0};
    bool isNeeded = false;
    SUBCASE("through no compressor") {}
    SUBCASE("only they go through one") { send({0, 1}); }
    SUBCASE("only the others do") { send({4}); }
    SUBCASE("the compressor is off")
    {
        send({0, 1, 4});
        song.effects[2] = Compressor{.isOn = false};
    }
    SUBCASE("it is another effect")
    {
        send({0, 1, 4});
        song.effects[2] = TubeDrive{};
    }
    SUBCASE("it is a filter without Follow")
    {
        send({0, 1, 4});
        song.effects[2] = TrackFilter{.wobble = Wobble{50}};
    }
    SUBCASE("the other track is muted, and a third one goes past the compressor")
    {
        send({0, 1, 4});
        song.patterns[1].at({1, 0}) = Note{.pitch = Pitch{64}};
        song.tracks[4].mute = true;
    }
    SUBCASE("together with a track that is heard")
    {
        send({0, 1, 4});
        isNeeded = true;
    }
    SUBCASE("the same, but an automation note sends the other track there")
    {
        send({0, 1});
        song.patterns[1].automation[{0, 0}] = {.changes = {{"track.5.send_3", 100.0}}};
        isNeeded = true;
    }
    const Sound file = exported(song), played = playback(song, 0);
    REQUIRE(*std::ranges::max_element(played.left) > 0.01f);
    REQUIRE(file.left.size() >= played.left.size());
    CHECK(std::equal(played.left.begin(), played.left.end(), file.left.begin()));

    const Sound without = exported(withoutNotesOfFirstPattern(song));
    CHECK((file.left == without.left) == !isNeeded);
    CHECK((file.left.size() > without.left.size() + 44100) == isNeeded); // Track 2 rings on for more than a second.
}

TEST_CASE("a silent track that an effect listens to works it in the file, as in playback")
{
    Song song = twoRows();
    const auto listenIn = [&song](int place, int sidechain = 1) {
        effectAt(song, place) = Compressor{.threshold = CompressorThreshold{-36},
            .ratio = CompressorRatio{40},
            .sidechain = CompressorSidechain{sidechain}};
    };
    const auto duckIn = [&song](int place) { effectAt(song, place) = Pumper{.sidechain = Sidechain{1}}; };
    const auto followIn = [&song](int place, int percent) {
        effectAt(song, place) =
            TrackFilter{.cutoff = Cutoff{200}, .follow = Follow{percent}, .sidechain = Sidechain{1}};
    };
    const auto gateIn = [&song](int place) {
        // Range leaves a quieter sound without the sidechain track, or renderForExport refuses the silent song.
        effectAt(song, place) =
            Gate{.threshold = GateThreshold{-36}, .range = GateRange{12}, .sidechain = Sidechain{1}};
    };
    const auto check = [&song](bool isNeeded) {
        const Sound file = exported(song), played = playback(song, 0);
        REQUIRE(*std::ranges::max_element(played.left) > 0.001f);
        REQUIRE(file.left.size() >= played.left.size());
        CHECK(std::equal(played.left.begin(), played.left.end(), file.left.begin()));
        CHECK((file.left == exported(withoutNotesOfFirstPattern(song)).left) == !isNeeded);
    };
    const auto checkSilenced = [&](bool isNeeded) {
        const Song heard = song;
        song.tracks[0].mute = song.tracks[1].mute = true;
        check(isNeeded);
        CHECK(leftOutTracks(song).muted == std::vector{0, 1}); // Nobody hears them.
        song = heard;
        song.tracks[4].solo = true;
        check(isNeeded);
        song = heard;
        song.tracks[0].volume = song.tracks[1].volume = Volume{0};
        check(isNeeded);
        song = heard;
        song.trackGroups[0].volume = Volume{0};
        check(isNeeded);
    };
    SUBCASE("in FX 1 to 8")
    {
        listenIn(2);
        checkSilenced(false); // Nothing goes through.
        song.tracks[4].sends[2] = Volume{100};
        checkSilenced(true);
        duckIn(2);
        checkSilenced(true);
        followIn(2, 100);
        checkSilenced(true);
        followIn(2, 0);
        checkSilenced(false);
        song.patterns[1].automation[{0, 0}] = {.changes = {{"effect.3.filter.follow", 100.0}}};
        checkSilenced(true);
        song.patterns[1].automation.clear();
        gateIn(2);
        checkSilenced(true);
    }
    SUBCASE("for four tracks")
    {
        listenIn(firstPlaceOf(Rack::group2));
        checkSilenced(true);
        followIn(firstPlaceOf(Rack::group2), 100);
        checkSilenced(true);
        gateIn(firstPlaceOf(Rack::group2));
        checkSilenced(true);
    }
    SUBCASE("for four other tracks, which are silent")
    {
        listenIn(firstPlaceOf(Rack::group3));
        checkSilenced(false);
    }
    SUBCASE("on Master")
    {
        listenIn(firstPlaceOf(Rack::master));
        checkSilenced(true);
        std::get<Compressor>(song.masterEffects[0]).isOn = false;
        checkSilenced(false);
        duckIn(firstPlaceOf(Rack::master));
        checkSilenced(true);
        followIn(firstPlaceOf(Rack::master), 100);
        checkSilenced(true);
        gateIn(firstPlaceOf(Rack::master));
        checkSilenced(true);
    }
    const auto listenFromNoteOn = [&song](const std::string& name, int track) {
        song.patterns[1].automation[{0, 0}].changes[name] = static_cast<double>(track);
    };
    SUBCASE("on Master, from an automation note on")
    {
        listenIn(firstPlaceOf(Rack::master), 0);
        listenFromNoteOn("master.effect.1.compressor.sidechain", 2);
        checkSilenced(true);
    }
    SUBCASE("in the rack, from an automation note of a pumper on")
    {
        effectAt(song, 2) = Pumper{};
        song.tracks[4].sends[2] = Volume{100};
        checkSilenced(false);
        listenFromNoteOn("effect.3.pumper.sidechain", 1);
        checkSilenced(true);
    }
    SUBCASE("in the rack, from an automation note of a gate on")
    {
        effectAt(song, 2) = Gate{.threshold = GateThreshold{-36}, .range = GateRange{12}};
        song.tracks[4].sends[2] = Volume{100};
        checkSilenced(false);
        listenFromNoteOn("effect.3.gate.sidechain", 1);
        checkSilenced(true);
    }
    SUBCASE("for four tracks, from an automation note on that calls them its own")
    {
        listenIn(firstPlaceOf(Rack::group2), 0);
        listenFromNoteOn("own_group.effect.2.compressor.sidechain", 1); // There is none.
        checkSilenced(false);
        listenFromNoteOn("own_group.effect.1.compressor.sidechain", 1);
        checkSilenced(true);
    }
}

TEST_CASE("a silent track adds no silence at the end")
{
    Song song = twoTracks();
    const auto withBoth = exported(song).left.size();
    Song without = song;
    for (Slot& slot : without.patterns[0].slots[1])
        if (!std::holds_alternative<PatternBreak>(slot))
            slot = Empty{};
    const auto withoutIt = exported(without).left.size();
    REQUIRE(withoutIt + 44100 < withBoth); // It rings on for more than a second.

    song.tracks[1].mute = true;
    CHECK(exported(song).left.size() == withoutIt);
    song.tracks[1] = {.volume = Volume{0}};
    CHECK(exported(song).left.size() == withoutIt);
}

TEST_CASE("an effect that is turned down or off adds no silence at the end")
{
    Song song = shortSong();
    const Sound dry = exported(song);
    song.effects[0] = Delay{.repeats = Repeats{80}, .volume = Volume{0}};
    song.tracks[0].sends[0] = Volume{100};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Delay{.repeats = Repeats{80}, .isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Delay{.repeats = Repeats{80}, .volume = Volume{1}};
    CHECK(exported(song).left.size() > dry.left.size() + 44100);

    song.effects[0] = Reverb{.volume = Volume{0}};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Reverb{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = TrackFilter{.type = TrackFilter::Type::high};
    CHECK(exported(song).left != dry.left);
    constexpr Compressor strongest{.threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}};
    song.effects[0] = strongest;
    CHECK(exported(song).left != dry.left);
    CHECK(exported(song).left.size() == dry.left.size());
    song.effects[0] = Compressor{.threshold = strongest.threshold, .ratio = strongest.ratio, .isOn = false};
    CHECK(exported(song).left == dry.left);
    Eq eq;
    eq.bands[0].type = EqBand::Type::highPass;
    song.effects[0] = eq;
    CHECK(exported(song).left != dry.left);
    eq.isOn = false;
    song.effects[0] = eq;
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Gate{};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Gate{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Tremolo{};
    CHECK(exported(song).left != dry.left);
    CHECK(exported(song).left.size() == dry.left.size());
    song.effects[0] = Tremolo{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Crusher{.volume = CrusherVolume{CrusherVolume::lowest}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Crusher{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Distortion{.gain = DistortionGain{80}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Distortion{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = RingMod{.direction = RingMod::Direction::up, .mix = RingModMix{80}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = RingMod{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Chorus{.depth = ChorusDepth{70}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Chorus{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Flanger{.feedback = FlangerFeedback{70}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Flanger{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = TubeDrive{}; // Its Volume of 0 dB silences nothing, and neither does a lower one.
    const Sound dirty = exported(song);
    CHECK(dirty.left != dry.left);
    song.effects[0] = TubeDrive{.volume = TubeDriveVolume{TubeDriveVolume::lowest}};
    const Sound dirtyAndQuiet = exported(song);
    CHECK(dirtyAndQuiet.left != dry.left);
    CHECK(dirtyAndQuiet.left != dirty.left);
    song.effects[0] = TubeDrive{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Amp{.volume = AmpVolume{AmpVolume::lowest}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Amp{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Fuzz{.volume = FuzzVolume{FuzzVolume::lowest}};
    CHECK(exported(song).left != dry.left);
    song.effects[0] = Fuzz{.isOn = false};
    CHECK(exported(song).left == dry.left);
    song.effects[0] = Reverb{.volume = Volume{1}};
    CHECK(exported(song).left.size() > dry.left.size() + 44100);
}

TEST_CASE("a file has the same samples as playback when a reverb goes into a delay, also through one that is not heard")
{
    Song song = shortSong();
    song.effects = {Delay{}, Delay{.volume = Volume{40}}, Reverb{}, Delay{.left = EchoSteps{5}}};
    for (Volume& amount : song.tracks[0].sends)
        amount = Volume{70};
    song.effectGoals[2] = ToEffect{0};
    const Sound without = exported(song);
    song.effectGoals[0] = ToEffect{3};
    SUBCASE("three that are heard") {}
    SUBCASE("the middle one is off") { std::get<Delay>(song.effects[0]).isOn = false; }
    SUBCASE("the middle one is turned down") { std::get<Delay>(song.effects[0]).volume = Volume{0}; }
    const Sound file = exported(song);
    const Sound live = playback(song, 30);
    REQUIRE(file.left.size() <= live.left.size());
    CHECK(std::ranges::equal(file.left, std::span(live.left).first(file.left.size())));
    CHECK(std::ranges::equal(file.right, std::span(live.right).first(file.right.size())));
    CHECK(file.left != without.left);
}

TEST_CASE("a file has the same samples as playback with Duck, also when what is played goes into a reverb nobody hears")
{
    Song song = shortSong();
    song.patterns[0].at({1, 1}) = Note{.pitch = Pitch{64}};
    song.patterns[0].at({1, 2}) = Stop{};
    Delay delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}};
    song.effects = {Reverb{}, delay};
    song.effectGoals[0] = ToEffect{1};
    song.tracks[0].sends[0] = song.tracks[1].sends[1] = Volume{70};
    SUBCASE("a reverb that is heard") {}
    SUBCASE("one that is off") { std::get<Reverb>(song.effects[0]).isOn = false; }
    SUBCASE("one that is turned down") { std::get<Reverb>(song.effects[0]).volume = Volume{0}; }
    const Sound without = exported(song);
    delay.duck = DuckAmount{100};
    song.effects[1] = delay;
    const Sound file = exported(song);
    const Sound live = playback(song, 30);
    REQUIRE(file.left.size() <= live.left.size());
    CHECK(std::ranges::equal(file.left, std::span(live.left).first(file.left.size())));
    CHECK(file.left != without.left);
}

TEST_CASE("a delay that is turned down adds no silence at the end, also when a reverb goes into it")
{
    Song song = shortSong();
    song.effects = {Reverb{.length = ReverbLength{300}}, Delay{.repeats = Repeats{80}, .volume = Volume{0}}};
    song.tracks[0].sends[0] = Volume{100};
    const Sound toMaster = exported(song);
    song.effectGoals[0] = ToEffect{1};
    const Sound intoDelay = exported(song);
    REQUIRE(intoDelay.left.size() == toMaster.left.size());
    for (std::size_t frame = 0; frame < toMaster.left.size(); ++frame)
        REQUIRE(intoDelay.left[frame] == doctest::Approx(toMaster.left[frame]).epsilon(1e-5).scale(1));
}

TEST_CASE("a file has the same samples as playback when a reverb goes to four tracks, heard or not")
{
    Song song = twoRows();
    song.effects = {Reverb{.length = ReverbLength{600}}, Delay{.repeats = Repeats{60}}};
    song.tracks[0].sends[0] = song.tracks[4].sends[1] = Volume{70};
    song.effectGoals = {ToGroup{1}, ToGroup{0}};
    song.trackGroups[0].effects = {Compressor{.threshold = CompressorThreshold{-36}}};
    song.trackGroups[1].volume = Volume{60};
    bool isHeard = false;
    SUBCASE("both") { isHeard = true; }
    SUBCASE("the delay goes to four that are muted") { song.trackGroups[0].mute = true; }
    SUBCASE("the delay goes to four that are turned down") { song.trackGroups[0].volume = Volume{0}; }
    SUBCASE("the delay is off") { std::get<Delay>(song.effects[1]).isOn = false; }
    SUBCASE("a track that is not heard squashes only what goes there")
    {
        song.tracks[0].mute = song.tracks[1].mute = true;
        song.trackGroups[0].effects = {
            Compressor{.threshold = CompressorThreshold{-36}, .sidechain = CompressorSidechain{1}}};
        isHeard = true;
    }
    const Sound file = exported(song);
    const Sound live = playback(song, 30);
    REQUIRE(file.left.size() <= live.left.size());
    CHECK(std::ranges::equal(file.left, std::span(live.left).first(file.left.size())));
    CHECK(std::ranges::equal(file.right, std::span(live.right).first(file.right.size())));

    song.effects[1] = NoEffect{};
    song.effectGoals[1] = ToMaster{};
    CHECK((file.left.size() > exported(song).left.size()) == isHeard); // Without a delay, no silence at the end.
}

TEST_CASE("a file has the same samples as playback when tracks are sent through effects that usually stand on Insert")
{
    Song song = twoRows();
    song.effects = {Fuzz{}, Compressor{.threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}},
        Reverb{.length = ReverbLength{400}}, TrackFilter{}};
    song.effectsTurnedAround = {true, true, false, true};
    song.effectGoals = {ToEffect{1}, ToMaster{}, ToEffect{3}, ToGroup{1}};
    song.tracks[0].sends[0] = song.tracks[0].sends[2] = Volume{60};
    song.tracks[4].sends[1] = song.tracks[4].sends[3] = Volume{40};
    SUBCASE("all are on") {}
    SUBCASE("the fuzz is off, and the others still wait for it") { std::get<Fuzz>(song.effects[0]).isOn = false; }
    SUBCASE("the filter is off, and the reverb goes past it") { std::get<TrackFilter>(song.effects[3]).isOn = false; }
    SUBCASE("a track that is turned down with its group still works the compressor, through the fuzz")
    {
        song.trackGroups[1].volume = Volume{0};
        song.effectGoals[3] = ToMaster{};
    }
    const Sound file = exported(song);
    const Sound live = playback(song, 30);
    REQUIRE(*std::ranges::max_element(file.left) > 0.01f);
    REQUIRE(file.left.size() <= live.left.size());
    CHECK(std::ranges::equal(file.left, std::span(live.left).first(file.left.size())));
    CHECK(std::ranges::equal(file.right, std::span(live.right).first(file.right.size())));
}

TEST_CASE("a file has the same samples as playback when a delay and a reverb stand on Insert")
{
    Song song = twoRows();
    song.effects = {Delay{.repeats = Repeats{60}}, TrackFilter{.cutoff = Cutoff{800}},
        Reverb{.length = ReverbLength{400}}, Delay{.repeats = Repeats{30}}};
    song.effectsTurnedAround = {true, false, true};
    song.effectGoals[3] = ToGroup{0};
    song.tracks[0].sends[0] = song.tracks[0].sends[1] = song.tracks[4].sends[2] = Volume{80};
    song.tracks[0].sends[2] = song.tracks[0].sends[3] = Volume{40};
    bool isHeard = true;
    SUBCASE("with an amount") {}
    SUBCASE("a track that only an automation note lets in")
    {
        song.tracks[0].sends[0] = Volume{0};
        song.patterns.front().automation[SlotPosition{.step = 2}].changes = {{"track.1.send_1", 80.0}};
    }
    SUBCASE("both are off, and only the delay on Send is left")
    {
        std::get<Delay>(song.effects[0]).isOn = false;
        std::get<Reverb>(song.effects[2]).isOn = false;
        isHeard = false;
    }
    REQUIRE(findProblem(song) == std::nullopt);
    const Sound file = exported(song);
    const Sound live = playback(song, 30);
    REQUIRE(*std::ranges::max_element(file.left) > 0.01f);
    REQUIRE(file.left.size() <= live.left.size());
    CHECK(std::ranges::equal(file.left, std::span(live.left).first(file.left.size())));
    CHECK(std::ranges::equal(file.right, std::span(live.right).first(file.right.size())));

    song.effects[0] = song.effects[2] = NoEffect{};
    song.effectsTurnedAround = {};
    CHECK(std::ranges::equal(file.left, exported(song).left) != isHeard);
}

TEST_CASE("an effect on Master that is turned down or off adds no silence at the end")
{
    Song song = shortSong();
    const Sound dry = exported(song);
    for (const Effect& unheard : {Effect{Delay{.repeats = Repeats{80}, .volume = Volume{0}}},
             Effect{Delay{.repeats = Repeats{80}, .isOn = false}}, Effect{Reverb{.volume = Volume{0}}},
             Effect{Reverb{.isOn = false}}, Effect{TrackFilter{.type = TrackFilter::Type::high, .isOn = false}}}) {
        song.masterEffects[2] = unheard;
        CHECK(exported(song).left == dry.left);
    }
    song.masterEffects[2] = Delay{.repeats = Repeats{80}, .volume = Volume{1}};
    CHECK(exported(song).left.size() > dry.left.size() + 44100);
    song.masterEffects[2] = TrackFilter{.type = TrackFilter::Type::high};
    CHECK(exported(song).left != dry.left);
}

TEST_CASE("an effect of four tracks that is turned down or off adds no silence at the end")
{
    Song song = twoRows();
    song.masterVolume = Volume{20};
    const Sound dry = exported(song);
    Effect& effect = song.trackGroups[1].effects[2];
    for (const Effect& unheard : {Effect{Delay{.repeats = Repeats{80}, .volume = Volume{0}}},
             Effect{Delay{.repeats = Repeats{80}, .isOn = false}}, Effect{Reverb{.isOn = false}},
             Effect{Maximizer{.isOn = false}}}) {
        effect = unheard;
        CHECK(exported(song).left == dry.left);
    }
    effect = Delay{.repeats = Repeats{80}, .volume = Volume{1}};
    CHECK(exported(song).left.size() > dry.left.size() + 44100);
}

TEST_CASE("an effect of four tracks that is off stays in the export when an automation note switches it on")
{
    Song song = twoRows();
    song.trackGroups[1].effects[2] = TrackFilter{.type = TrackFilter::Type::high, .isOn = false};
    const auto switchedBy = [&song](std::size_t pattern, const std::string& name) {
        Song automated = song;
        automated.patterns.at(pattern).automation[{0, 0}].changes[name] = std::string("on");
        return withoutSilentTracks(automated).trackGroups[1].effects[2];
    };
    CHECK(withoutSilentTracks(song).trackGroups[1].effects[2] == Effect{NoEffect{}});
    CHECK(switchedBy(0, "group.2.effect.3.filter.on") == song.trackGroups[1].effects[2]);
    CHECK(switchedBy(1, "own_group.effect.3.filter.on") == song.trackGroups[1].effects[2]);
    for (const char* other : {"group.1.effect.3.filter.on", "group.2.effect.2.filter.on", "effect.3.filter.on",
             "master.effect.3.filter.on", "own_group.effect.2.filter.on"}) {
        CAPTURE(other);
        CHECK(switchedBy(1, other) == Effect{NoEffect{}});
    }
}

TEST_CASE("only tracks with notes that play are named as left out, with the reason")
{
    Song song = twoTracks();
    slotIn(song, 0, {4, 2}) = Note{};
    slotIn(song, 0, {5, 20}) = Note{}; // After the break.
    slotIn(song, 0, {6, 2}) = Stop{};
    CHECK(leftOutTracks(song).muted.empty());
    CHECK(leftOutTracks(song).throughSolo.empty());

    song.tracks[1].mute = true;
    for (const std::size_t track : {5, 6, 7})
        song.tracks[track].mute = true;
    CHECK(leftOutTracks(song).muted == std::vector{1});
    CHECK(leftOutTracks(song).throughSolo.empty());

    song.tracks[0].solo = true;
    CHECK(leftOutTracks(song).muted == std::vector{1});
    CHECK(leftOutTracks(song).throughSolo == std::vector{4});
}

TEST_CASE("a song in which nothing can be heard says why")
{
    Song song = twoTracks();
    CHECK(reason(song).empty());
    SUBCASE("no notes")
    {
        CHECK(reason(songWithFourPatterns()) == "There are no notes to export.");
    }
    SUBCASE("only muted tracks")
    {
        song.tracks[0].mute = song.tracks[1].mute = true;
        CHECK(reason(song) == "All tracks with notes are muted, or silent because of SOLO.");
    }
    SUBCASE("four tracks that are muted together")
    {
        song.trackGroups[0].mute = true;
        CHECK(reason(song) == "All tracks with notes are muted, or silent because of SOLO.");
    }
    SUBCASE("an empty track is on solo")
    {
        song.tracks[7].solo = true;
        CHECK(reason(song) == "All tracks with notes are muted, or silent because of SOLO.");
    }
    SUBCASE("notes without an instrument")
    {
        for (auto& track : song.patterns[0].slots)
            for (Slot& slot : track)
                if (Note* note = std::get_if<Note>(&slot))
                    note->instrument = InstrumentNumber{7};
        CHECK(reason(song) == "The notes have no instrument, so nothing can be heard.");
    }
    SUBCASE("volume at 0")
    {
        song.tracks[1].mute = true;
        SUBCASE("of the only track that is left")
        {
            song.tracks[0].volume = Volume{0};
            CHECK(reason(song) ==
                  "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO.");
        }
        SUBCASE("of the four tracks together")
        {
            song.trackGroups[0].volume = Volume{0};
            CHECK(reason(song) ==
                  "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO.");
        }
        SUBCASE("of one track, and of the others together")
        {
            song = twoRows();
            song.tracks[4].volume = Volume{0};
            CHECK(reason(song).empty());
            song.trackGroups[0].volume = Volume{0};
            CHECK(reason(song) ==
                  "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO.");
        }
        SUBCASE("of the whole song")
        {
            song.masterVolume = Volume{0};
            CHECK(reason(song) == "Master is at 0 in the Mixer, so nothing can be heard.");
        }
        CHECK_FALSE(whyNoNotesToExport(song));
        return;
    }
    // A file with only the notes needs all but a volume.
    const auto why = whyNoNotesToExport(song);
    CHECK((why ? why->message : "") == reason(song));
}

TEST_CASE("positions in which only four tracks at 0 play have nothing to export")
{
    Song song = twoRows();
    song.order.front() = Column::with(song.patterns[0].id);
    song.trackGroups[0].volume = Volume{0};
    CHECK(reason(song).empty());
    CHECK_FALSE(whyNothingToExport(song, PositionRange{1, 1}));
    const auto why = whyNothingToExport(song, PositionRange{0, 0});
    REQUIRE(why);
    CHECK(why->message == "All tracks with notes have their volume at 0, or are silent because of MUTE or SOLO.");
}

TEST_CASE("a song that turns out to be silent makes no file")
{
    Song song = shortSong();
    song.instruments[0].controls = {{"volume", 0.0}};
    REQUIRE(reason(song).empty());
    const TemporaryFolder folder;
    const auto rendered = renderForExport(song, {.scratchFolder = folder.path});
    REQUIRE_FALSE(rendered.ok());
    CHECK(rendered.error().kind == ErrorKind::refused);
    CHECK(rendered.error().message == "Nothing in this song can be heard.");
    CHECK(folder.fileCount() == 0);
}

TEST_CASE("a file sounds the same with Track Lock on, after switching it off, and with any numbers in the notes")
{
    Song locked = lockedSong();
    SUBCASE("all tracks") {}
    SUBCASE("a muted track") { locked.tracks[8].mute = true; }
    const Sound expected = exported(locked);
    REQUIRE(*std::ranges::max_element(expected.left) > 0.05f);

    Editor editor{locked};
    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    Song otherNumbers = locked;
    for (auto& track : otherNumbers.patterns[0].slots)
        for (Slot& slot : track)
            if (auto* note = std::get_if<Note>(&slot))
                note->instrument = InstrumentNumber{99};
    CHECK(reason(otherNumbers).empty());
    for (const Song& song : {editor.song(), otherNumbers}) {
        const Sound sound = exported(song);
        const bool isSame = sound.left == expected.left && sound.right == expected.right;
        CHECK(isSame);
    }

    Song withoutCopies = locked;
    withoutCopies.trackLock = false;
    const bool isSameWithoutCopies = exported(withoutCopies).left == expected.left;
    CHECK_FALSE(isSameWithoutCopies);
}

TEST_CASE("Shark Bite (Compressor) Bass cut and Auto Gain match identically between live playback and export")
{
    Song song = twoRows();
    song.instruments[0].controls = {
        {"waveform", "sine"}, {"attack", 1.0}, {"decay", 200.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{36}}; // 65 Hz bass note.
    song.patterns[0].at({0, 8}) = Note{.pitch = Pitch{36}};
    song.tracks[0].sends[0] = Volume{100};
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-24},
        .ratio = CompressorRatio{8},
        .attack = CompressorAttack{5},
        .release = CompressorRelease{80},
        .bassCut = CompressorBassCut{150},
        .autoGain = true};
    song.masterEffects[0] = Compressor{.threshold = CompressorThreshold{-18},
        .ratio = CompressorRatio{6},
        .bassCut = CompressorBassCut{120},
        .autoGain = true};

    const Sound file = exported(song);
    const Sound live = playback(song, 0);
    REQUIRE(file.left.size() >= live.left.size());
    CHECK(std::equal(live.left.begin(), live.left.end(), file.left.begin()));
    CHECK(std::equal(live.right.begin(), live.right.end(), file.right.begin()));

    // Verify both features actually affect the exported file.
    Song plain = song;
    std::get<Compressor>(plain.effects[0]).bassCut = std::nullopt;
    std::get<Compressor>(plain.masterEffects[0]).bassCut = std::nullopt;
    CHECK(exported(plain).left != file.left);

    Song noAuto = song;
    std::get<Compressor>(noAuto.effects[0]).autoGain = false;
    std::get<Compressor>(noAuto.masterEffects[0]).autoGain = false;
    CHECK(exported(noAuto).left != file.left);
}

TEST_CASE("Hot Rod (Tube drive) Clean bass and dirt modes match identically between live playback and export")
{
    Song song = twoRows();
    song.instruments[0].controls = {
        {"waveform", "saw"}, {"attack", 1.0}, {"decay", 200.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{36}}; // 65 Hz bass note.
    song.patterns[0].at({0, 8}) = Note{.pitch = Pitch{43}};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[0].sends[1] = Volume{50};
    song.effects[0] = TubeDrive{.drive = TubeDriveAmount{80},
        .tone = TubeDriveTone{55},
        .cleanBass = TubeDriveBass{150},
        .mode = TubeDrive::Mode::tape};
    song.effects[1] = TubeDrive{.drive = TubeDriveAmount{75},
        .tone = TubeDriveTone{60},
        .cleanBass = TubeDriveBass{200},
        .mode = TubeDrive::Mode::transistor};
    song.effectsTurnedAround[1] = true; // Parallel FX Send path.
    song.trackGroups[0].effects[0] = TubeDrive{.drive = TubeDriveAmount{65},
        .mix = EffectMix{50},
        .cleanBass = TubeDriveBass{120},
        .mode = TubeDrive::Mode::transistor};
    song.masterEffects[0] = TubeDrive{.drive = TubeDriveAmount{55},
        .mix = EffectMix{60},
        .cleanBass = TubeDriveBass{140},
        .mode = TubeDrive::Mode::tape};
    song.patterns[0].automation[{0, 4}] = {
        .changes = {{"effect.1.tube_drive.clean_bass", 300.0}, {"master.effect.1.tube_drive.mode", std::string("transistor")}},
        .glide = true};

    const Sound file = exported(song);
    const Sound live = playback(song, 0);
    REQUIRE(file.left.size() >= live.left.size());
    CHECK(std::equal(live.left.begin(), live.left.end(), file.left.begin()));
    CHECK(std::equal(live.right.begin(), live.right.end(), file.right.begin()));

    // Verify Clean bass and mode each change the exported audio.
    Song noCleanBass = song;
    std::get<TubeDrive>(noCleanBass.effects[0]).cleanBass = std::nullopt;
    std::get<TubeDrive>(noCleanBass.masterEffects[0]).cleanBass = std::nullopt;
    CHECK(exported(noCleanBass).left != file.left);

    Song tubeOnly = song;
    std::get<TubeDrive>(tubeOnly.effects[0]).mode = TubeDrive::Mode::tube;
    std::get<TubeDrive>(tubeOnly.masterEffects[0]).mode = TubeDrive::Mode::tube;
    CHECK(exported(tubeOnly).left != file.left);
}

TEST_CASE("Grand Touring (Amp) Box and Mic match identically between live playback and export")
{
    Song song = twoRows();
    song.instruments[0].controls = {
        {"waveform", "saw"}, {"attack", 1.0}, {"decay", 200.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{40}};
    song.patterns[0].at({0, 8}) = Note{.pitch = Pitch{47}};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[0].sends[1] = Volume{50};
    song.effects[0] = Amp{.gain = AmpGain{75},
        .model = Amp::Model::britishCrunch,
        .box = Amp::Box::wall,
        .mic = Amp::Mic::nearRim};
    song.effects[1] = Amp{.gain = AmpGain{65},
        .model = Amp::Model::britishChime,
        .box = Amp::Box::open,
        .mic = Amp::Mic::farCenter};
    song.effectsTurnedAround[1] = true; // Parallel FX Send path.
    song.trackGroups[0].effects[0] = Amp{.gain = AmpGain{60},
        .model = Amp::Model::americanTweed,
        .mix = EffectMix{55},
        .box = Amp::Box::smallBox,
        .mic = Amp::Mic::farRim};
    song.masterEffects[0] = Amp{.gain = AmpGain{45},
        .model = Amp::Model::acoustic,
        .mix = EffectMix{50},
        .box = Amp::Box::direct,
        .mic = Amp::Mic::farCenter};
    song.patterns[0].automation[{0, 4}] = {
        .changes = {{"effect.1.amp.box", std::string("small")}, {"master.effect.1.amp.mic", std::string("far_rim")}},
        .glide = true};

    const Sound file = exported(song);
    const Sound live = playback(song, 0);
    REQUIRE(file.left.size() >= live.left.size());
    CHECK(std::equal(live.left.begin(), live.left.end(), file.left.begin()));
    CHECK(std::equal(live.right.begin(), live.right.end(), file.right.begin()));

    // Verify Box and Mic each change the exported audio.
    Song defaultBox = song;
    std::get<Amp>(defaultBox.effects[0]).box = Amp::Box::standard;
    std::get<Amp>(defaultBox.masterEffects[0]).box = Amp::Box::standard;
    CHECK(exported(defaultBox).left != file.left);

    Song defaultMic = song;
    std::get<Amp>(defaultMic.effects[0]).mic = Amp::Mic::nearCenter;
    std::get<Amp>(defaultMic.masterEffects[0]).mic = Amp::Mic::nearCenter;
    CHECK(exported(defaultMic).left != file.left);
}

TEST_CASE("16-Bit Master (Fuzz) Octave and Starve match identically between live playback and export")
{
    Song song = twoRows();
    song.instruments[0].controls = {
        {"waveform", "saw"}, {"attack", 1.0}, {"decay", 250.0}, {"sustain", 20.0}, {"release", 150.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{48}};
    song.patterns[0].at({0, 8}) = Note{.pitch = Pitch{55}};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[0].sends[1] = Volume{50};
    song.effects[0] = Fuzz{.drive = FuzzDrive{75},
        .fuzz = FuzzAmount{20},
        .tone = FuzzTone{55},
        .octave = FuzzOctave{80},
        .starve = FuzzStarve{0}};
    song.effects[1] = Fuzz{.drive = FuzzDrive{70},
        .fuzz = FuzzAmount{30},
        .tone = FuzzTone{60},
        .octave = FuzzOctave{0},
        .starve = FuzzStarve{75}};
    song.effectsTurnedAround[1] = true; // Parallel FX Send path.
    song.trackGroups[0].effects[0] = Fuzz{.drive = FuzzDrive{65},
        .mix = EffectMix{50},
        .octave = FuzzOctave{60},
        .starve = FuzzStarve{45}};
    song.masterEffects[0] = Fuzz{.drive = FuzzDrive{55},
        .mix = EffectMix{60},
        .octave = FuzzOctave{40},
        .starve = FuzzStarve{50}};
    song.patterns[0].automation[{0, 4}] = {
        .changes = {{"effect.1.fuzz.octave", 20.0}, {"master.effect.1.fuzz.starve", 85.0}},
        .glide = true};

    const Sound file = exported(song);
    const Sound live = playback(song, 0);
    REQUIRE(file.left.size() >= live.left.size());
    CHECK(std::equal(live.left.begin(), live.left.end(), file.left.begin()));
    CHECK(std::equal(live.right.begin(), live.right.end(), file.right.begin()));

    // Verify Octave and Starve each change the exported audio.
    Song noOctave = song;
    std::get<Fuzz>(noOctave.effects[0]).octave = FuzzOctave{0};
    std::get<Fuzz>(noOctave.trackGroups[0].effects[0]).octave = FuzzOctave{0};
    std::get<Fuzz>(noOctave.masterEffects[0]).octave = FuzzOctave{0};
    noOctave.patterns[0].automation[{0, 4}].changes.erase("effect.1.fuzz.octave");
    CHECK((exported(noOctave).left != file.left));

    Song noStarve = song;
    std::get<Fuzz>(noStarve.effects[1]).starve = FuzzStarve{0};
    std::get<Fuzz>(noStarve.trackGroups[0].effects[0]).starve = FuzzStarve{0};
    std::get<Fuzz>(noStarve.masterEffects[0]).starve = FuzzStarve{0};
    noStarve.patterns[0].automation[{0, 4}].changes.erase("master.effect.1.fuzz.starve");
    CHECK((exported(noStarve).left != file.left));
}
