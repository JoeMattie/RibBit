// A file of a song with automation notes sounds like playback, and tracks that they open are in it.

#include "export/render/HeardSong.h"

#include "core/edit/Editor.h"
#include "core/edit/TrackLockCommands.h"
#include "export/render/RenderForExport.h"
#include "export/render/tests/TestSound.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr std::size_t framesInStep = 5512; // At 120 beats per minute and 44,100 samples a second, rounded down.

/// Two columns of 8 steps, with notes on tracks 1, 2 and 5. The sounds stop soon after their notes.
Song twoColumns()
{
    Song song = songWithFourPatterns();
    song.name = "Automation";
    song.instruments[0].controls = {{"waveform", "saw"}, {"cutoff", 4000.0}, {"release", 20.0}};
    for (const int step : {0, 2, 4, 6}) {
        song.patterns[0].at({0, step}) = Note{.pitch = Pitch{48 + step}};
        song.patterns[0].at({1, step}) = Note{.pitch = Pitch{60 + step}};
        song.patterns[1].at({0, step}) = Note{.pitch = Pitch{67 + step}};
    }
    song.patterns[0].at({3, 8}) = PatternBreak{};
    Column again = song.order[0];
    again.identity = Identity();
    song.order.push_back(again);
    return song;
}

void change(Song& song, SlotPosition position, ControlChanges changes, std::size_t pattern = 0)
{
    song.patterns[pattern].automation[position] = {.changes = std::move(changes)};
    REQUIRE(findProblem(song) == std::nullopt);
}

Sound playback(const Song& song, std::optional<PositionRange> positions = {})
{
    Sound sound;
    const RenderOptions options{.sampleRate = 44100, .longestTailSeconds = 0, .positions = positions};
    REQUIRE(renderSong(song, options, [&](StereoBlock block) -> Status {
        sound.add(block);
        return Done{};
    }).ok());
    return sound;
}

Sound exported(const Song& song, std::optional<PositionRange> positions = {})
{
    const TemporaryFolder folder;
    auto rendered = renderForExport(song, {.scratchFolder = folder.path, .positions = positions});
    REQUIRE(rendered.ok());
    RenderedSong sound = std::move(rendered).value();
    return playAll(sound);
}

/// The file may be longer, because the last sounds ring on.
bool startsWith(const Sound& file, const Sound& played)
{
    REQUIRE(file.left.size() >= played.left.size());
    const auto parts = std::ranges::mismatch(played.left, file.left).in1;
    if (parts != played.left.end())
        MESSAGE("they part at frame " << parts - played.left.begin() << " of " << played.left.size());
    return parts == played.left.end() && std::equal(played.right.begin(), played.right.end(), file.right.begin());
}

float loudest(const Sound& sound, std::size_t firstStep, std::size_t lastStep)
{
    const std::size_t from = firstStep * framesInStep;
    const std::size_t to = std::min(sound.left.size(), (lastStep + 1) * framesInStep);
    REQUIRE(from < to);
    float most = 0;
    for (const float sample : std::span(sound.left).subspan(from, to - from))
        most = std::max(most, std::abs(sample));
    return most;
}

std::string reason(const Song& song, std::optional<PositionRange> positions = {})
{
    const auto why = whyNothingToExport(song, positions);
    return why ? why->message : "";
}

/// Only track 1 has notes. They play in both columns.
Song onlyTrackOne()
{
    Song song = twoColumns();
    song.patterns[0].slots[1].fill(Empty{});
    song.patterns[1].slots[0].fill(Empty{});
    return song;
}

} // namespace

TEST_CASE("a file has the same samples as playback when automation notes change the sound")
{
    Song song = twoColumns();
    const Sound without = playback(song);
    change(song, {0, 3}, {{"instrument.1.cutoff", 300.0}, {"instrument.1.waveform", "pulse"}});
    change(song, {1, 5}, {{"track.2.volume", 20.0}, {"master.volume", 50.0}});
    SUBCASE("all tracks") {}
    SUBCASE("one is muted from start to end") { song.tracks[1].mute = true; }
    SUBCASE("and what the tracks send to effects")
    {
        song.effects[1] = Reverb{};
        song.effects[4] = TrackFilter{.cutoff = Cutoff{200}};
        change(song, {2, 0}, {{"track.1.send_2", 90.0}});
        change(song, {2, 4}, {{"track.2.send_5", 100.0}, {"track.1.send_2", 10.0}});
        song.patterns[0].automation[{2, 4}].glide = true;
    }
    SUBCASE("and settings of effects")
    {
        song.effects[1] = Delay{.left = EchoSteps{1}, .right = EchoSteps{2}};
        song.effects[4] = TrackFilter{.cutoff = Cutoff{200}};
        song.tracks[0].sends[1] = Volume{80};
        song.tracks[1].sends[4] = Volume{100};
        song.effects[5] = Eq{};
        song.tracks[0].sends[5] = Volume{100};
        song.effects[6] = Tremolo{.steps = TremoloSteps{3}};
        song.tracks[0].sends[6] = Volume{100};
        change(song, {2, 0}, {{"effect.2.delay.repeats", 80.0}, {"effect.5.filter.cutoff", 300.0},
                              {"effect.5.filter.gain", 20.0}, {"effect.7.tremolo.depth", 10.0}});
        change(song, {0, 1}, {{"effect.6.eq.band.3.gain", 18.0}});
        change(song, {0, 5}, {{"effect.6.eq.band.3.frequency", 4000.0}});
        song.patterns[0].automation[{0, 5}].glide = true;
        change(song, {2, 6}, {{"effect.2.delay.volume", 100.0}, {"effect.5.filter.cutoff", 5000.0},
                              {"effect.5.filter.gain", 3.5}, {"effect.5.filter.type", std::string("band")},
                              {"effect.7.tremolo.depth", 100.0}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    SUBCASE("and settings of crushers")
    {
        song.effects[2] = Crusher{};
        song.tracks[1].sends[2] = Volume{100};
        song.masterEffects[1] = Crusher{.bits = CrusherBits{12}, .cleanBass = CrusherBass{150}};
        change(song, {2, 0}, {{"effect.3.crusher.rate_hz", 2000.0}, {"master.effect.2.crusher.tone", 20.0}});
        change(song, {2, 6}, {{"effect.3.crusher.rate_hz", 40000.0}, {"effect.3.crusher.bits", 9.0},
                              {"effect.3.crusher.jitter", 90.0}, {"effect.3.crusher.clean_bass", 300.0},
                              {"master.effect.2.crusher.bits", 5.0}, {"master.effect.2.crusher.tone", 100.0},
                              {"master.effect.2.crusher.clean_bass", 0.0}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    SUBCASE("Tiny speaker switches and glides")
    {
        song.masterEffects[1] = TinySpeaker{};
        change(song, {2, 0}, {{"master.effect.2.tiny_speaker.speaker", std::string("phone")},
            {"master.effect.2.tiny_speaker.size", 0.0}, {"master.effect.2.tiny_speaker.battery", 100.0}});
        change(song, {2, 6}, {{"master.effect.2.tiny_speaker.speaker", std::string("toy")},
            {"master.effect.2.tiny_speaker.size", 100.0}, {"master.effect.2.tiny_speaker.battery", 0.0},
            {"master.effect.2.tiny_speaker.noise", 70.0}, {"master.effect.2.tiny_speaker.volume", -4.7}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    SUBCASE("and Vinyl with Stop")
    {
        song.masterEffects[1] = Vinyl{};
        change(song, {2, 0}, {{"master.effect.2.vinyl.year", 1920.0}, {"master.effect.2.vinyl.stop", "off"}});
        change(song, {2, 1}, {{"master.effect.2.vinyl.stop", "on"}});
        change(song, {2, 7}, {{"master.effect.2.vinyl.year", 1990.0}, {"master.effect.2.vinyl.stop", "off"}});
        song.patterns[0].automation[{2, 7}].glide = true;
    }
    SUBCASE("and settings of distortions")
    {
        song.effects[2] = Distortion{};
        song.tracks[1].sends[2] = Volume{100};
        song.masterEffects[1] = Distortion{.gain = DistortionGain{40}, .scoop = DistortionScoop{50}};
        change(song, {2, 0}, {{"effect.3.distortion.gain", 85.0}, {"master.effect.2.distortion.sweet_spot", 1600.0}});
        change(song, {2, 6}, {{"effect.3.distortion.gain", 20.0}, {"effect.3.distortion.bass", 80.0},
                              {"effect.3.distortion.treble", 30.0}, {"effect.3.distortion.scoop", -60.0},
                              {"effect.3.distortion.sweet_spot", 400.0}, {"effect.3.distortion.volume", -4.5},
                              {"master.effect.2.distortion.scoop", -40.0}, {"master.effect.2.distortion.volume", 3.5}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    SUBCASE("and settings of ring mods")
    {
        song.effects[2] = RingMod{};
        song.tracks[1].sends[2] = Volume{100};
        song.masterEffects[1] = RingMod{.direction = RingMod::Direction::up, .followNotes = true, .mix = RingModMix{75}};
        change(song, {2, 0},
            {{"effect.3.ring_mod.frequency_hz", 320.0}, {"master.effect.2.ring_mod.transpose", 7.0}});
        change(song, {2, 6},
            {{"effect.3.ring_mod.frequency_hz", 1400.0},
                {"effect.3.ring_mod.wave", 80.0},
                {"effect.3.ring_mod.direction", std::string("down")},
                {"effect.3.ring_mod.wobble", 60.0},
                {"effect.3.ring_mod.sync", std::string("on")},
                {"effect.3.ring_mod.speed_steps", 8.0},
                {"effect.3.ring_mod.mix", 90.0},
                {"master.effect.2.ring_mod.transpose", -12.0},
                {"master.effect.2.ring_mod.mix", 40.0}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    SUBCASE("and settings of choruses")
    {
        song.effects[2] = Chorus{};
        song.tracks[1].sends[2] = Volume{100};
        song.masterEffects[1] = Chorus{.depth = ChorusDepth{50}, .voices = ChorusVoices{4}, .mix = ChorusMix{60}};
        change(song, {2, 0}, {{"effect.3.chorus.depth", 80.0}, {"master.effect.2.chorus.clean_bass", 150.0}});
        change(song, {2, 6}, {{"effect.3.chorus.speed_hz", 3.5}, {"effect.3.chorus.depth", 30.0},
                              {"effect.3.chorus.voices", 7.0}, {"effect.3.chorus.stereo", 100.0},
                              {"effect.3.chorus.clean_bass", 220.0}, {"effect.3.chorus.warm", std::string("on")},
                              {"effect.3.chorus.mix", 100.0}, {"master.effect.2.chorus.sync", std::string("on")},
                              {"master.effect.2.chorus.speed_steps", 4.0}, {"master.effect.2.chorus.mix", 40.0}});
    }
    SUBCASE("and settings of flangers")
    {
        song.effects[2] = Flanger{};
        song.tracks[1].sends[2] = Volume{100};
        song.masterEffects[1] = Flanger{.feedback = FlangerFeedback{-40}, .throughZero = true};
        change(song, {2, 0}, {{"effect.3.flanger.speed_hz", 1.25}, {"effect.3.flanger.through_zero", "on"},
                              {"master.effect.2.flanger.sync", "on"}, {"master.effect.2.flanger.speed_steps", 4.0}});
        change(song, {2, 6}, {{"effect.3.flanger.speed_hz", 4.5}, {"effect.3.flanger.depth", 95.0},
                              {"effect.3.flanger.delay_ms", 6.5}, {"effect.3.flanger.feedback", -80.0},
                              {"effect.3.flanger.stereo", 100.0}, {"effect.3.flanger.mix", 60.0},
                              {"master.effect.2.flanger.feedback", 85.0}, {"master.effect.2.flanger.through_zero", "off"}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    SUBCASE("and settings of effects on Master")
    {
        song.masterEffects = {TrackFilter{}, Delay{}, NoEffect{}, Maximizer{.loudness = MaximizerLoudness{0}}};
        change(song, {2, 0}, {{"master.effect.1.filter.cutoff", 300.0}, {"master.effect.2.delay.volume", 90.0}});
        change(song, {2, 3},
            {{"master.effect.4.maximizer.loudness", 20.0}, {"master.effect.4.maximizer.release_ms", 20.0}});
        change(song, {2, 6}, {{"master.effect.1.filter.cutoff", 5000.0}, {"master.effect.4.maximizer.loudness", 6.0}});
        song.patterns[0].automation[{2, 6}].glide = true;
    }
    const Sound played = playback(song);
    const bool isAnotherSound = played.left != without.left;
    CHECK(isAnotherSound);
    CHECK(startsWith(exported(song), played));
}

TEST_CASE("an effect that is off or at Volume 0 is in the file when a note turns it on or up")
{
    Song song = twoColumns();
    song.tracks[0].sends[2] = Volume{100};
    ControlChanges opening;
    SUBCASE("a delay on Master, on and up")
    {
        song.masterEffects[1] = Delay{.volume = Volume{0}, .isOn = false};
        opening = {{"master.effect.2.delay.on", std::string("on")}, {"master.effect.2.delay.volume", 90.0}};
    }
    SUBCASE("a delay, up")
    {
        song.effects[2] = Delay{.volume = Volume{0}};
        opening = {{"effect.3.delay.volume", 90.0}};
    }
    SUBCASE("a reverb, up")
    {
        song.effects[2] = Reverb{.volume = Volume{0}};
        opening = {{"effect.3.reverb.volume", 90.0}};
    }
    SUBCASE("a reverb, on")
    {
        song.effects[2] = Reverb{.isOn = false};
        opening = {{"effect.3.reverb.on", std::string("on")}};
    }
    SUBCASE("a delay, on and up")
    {
        song.effects[2] = Delay{.volume = Volume{0}, .isOn = false};
        opening = {{"effect.3.delay.on", std::string("on")}, {"effect.3.delay.volume", 90.0}};
    }
    const Sound without = exported(song);
    change(song, {2, 3}, {{"effect.4.delay.volume", 90.0}});
    CHECK(exported(song).left == without.left); // This one belongs to another place, where nothing stands.
    change(song, {2, 3}, opening);
    const Sound file = exported(song);
    CHECK(startsWith(file, playback(song)));
    CHECK(file.left.size() > without.left.size() + framesInStep); // The echoes ring on.
}

TEST_CASE("a note that switches a maximizer on or off moves nothing in time, also on the first step")
{
    Song song = twoColumns();
    const Sound without = exported(song);
    bool isOnInSong = false;
    SUBCASE("on in the song") { isOnInSong = true; }
    SUBCASE("off in the song") { isOnInSong = false; }
    CAPTURE(isOnInSong);
    // Nothing here is above its Ceiling, so it changes no sample.
    song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{0}, .isOn = isOnInSong};
    const auto to = [](bool isOn) -> ControlChanges {
        return {{"master.effect.1.maximizer.on", std::string(isOn ? "on" : "off")}};
    };
    change(song, {2, 0}, to(!isOnInSong));
    change(song, {2, 3}, to(isOnInSong));
    const Sound file = exported(song);
    CHECK(file.left == without.left);
    CHECK(file.right == without.right);
}

TEST_CASE("a file has the same samples as playback while Threshold of a gate slides past the sound")
{
    Song song = onlyTrackOne();
    song.tracks[0].volume = Volume{20}; // So it is at about -14 dB.
    song.tracks[0].sends[4] = Volume{100};
    song.effects[4] = Gate{.threshold = GateThreshold{-40}};
    const Sound without = playback(song);
    change(song, {2, 0}, {{"effect.5.gate.threshold", -40.0}});
    change(song, {2, 6}, {{"effect.5.gate.threshold", 0.0}});
    song.patterns[0].automation[{2, 6}].glide = true;

    const Sound played = playback(song);
    CHECK(loudest(played, 2, 3) == loudest(without, 2, 3));
    CHECK(loudest(without, 6, 6) > 0.01f);
    CHECK(loudest(played, 6, 6) == 0.0f); // Without Glide, the door would still be open on step 7.
    CHECK(startsWith(exported(song), played));
}

TEST_CASE("a part of a song sounds as it does in the whole song")
{
    Song song = twoColumns();
    // Only the first column has the change. The second one plays with it.
    song.patterns.push_back(song.patterns[0]);
    song.patterns.back().id = patternWithNumber(4);
    song.patterns.back().identity = Identity();
    song.order[1].at(0) = song.patterns.back().id;
    change(song, {0, 2}, {{"instrument.1.waveform", "pulse"}, {"track.5.mute", "on"}});

    Song setByHand = song;
    setByHand.patterns[0].automation.clear();
    setByHand.instruments[0].controls["waveform"] = "pulse";
    setByHand.tracks[4].mute = true;

    const Sound second = playback(song, PositionRange{1, 1});
    CHECK(startsWith(second, playback(setByHand, PositionRange{1, 1})));
    CHECK(startsWith(exported(song, PositionRange{1, 1}), second));

    // The first column begins with the settings of the song.
    const Sound first = playback(song, PositionRange{0, 0});
    const Sound whole = playback(song);
    REQUIRE(first.left.size() < whole.left.size());
    CHECK(startsWith(whole, first));
}

TEST_CASE("a part of a song slides as in the whole song, also when Glide begins before it and ends after it")
{
    Song song = twoColumns();
    song.instruments[0].controls["release"] = 10.0;
    for (const int number : {4, 5}) {
        Pattern next = song.patterns[0];
        next.id = patternWithNumber(number);
        next.identity = Identity();
        song.patterns.push_back(next);
    }
    song.order.resize(1);
    song.order[0].at(1) = std::nullopt;
    for (const int number : {4, 5})
        song.order.push_back(Column::with(patternWithNumber(number)));
    change(song, {0, 2}, {{"track.1.volume", 100.0}, {"track.2.volume", 0.0}});
    change(song, {0, 6}, {{"track.1.volume", 0.0}, {"track.2.volume", 100.0}}, 5);
    song.patterns[5].automation.at({0, 6}).glide = true;

    // In the middle of the way, the first two tracks are half as loud. A person has set them to that.
    const Sound middle = playback(song, PositionRange{1, 1});
    Song setByHand = song;
    for (Pattern& pattern : setByHand.patterns)
        pattern.automation.clear();
    setByHand.tracks[0].volume = setByHand.tracks[1].volume = Volume{50};
    const float half = loudest(playback(setByHand, PositionRange{1, 1}), 3, 4);
    CHECK(loudest(middle, 3, 4) == doctest::Approx(half).epsilon(0.1));
    CHECK(startsWith(exported(song, PositionRange{1, 1}), middle));
}

TEST_CASE("a track that an automation note opens is in the file and is not named as left out")
{
    Song song = onlyTrackOne();
    std::string control;
    ControlValue open = "off";
    SUBCASE("it is muted")
    {
        song.tracks[0].mute = true;
        control = "track.1.mute";
    }
    SUBCASE("its volume is 0")
    {
        song.tracks[0].volume = Volume{0};
        control = "track.1.volume";
        open = 70.0;
    }
    SUBCASE("another track is on solo")
    {
        song.tracks[8].solo = true;
        control = "track.9.solo";
    }
    SUBCASE("it is not on solo and gets it")
    {
        song.tracks[8].solo = true;
        control = "track.1.solo";
        open = "on";
    }
    SUBCASE("it is the own track of the pattern")
    {
        song.tracks[0].mute = true;
        control = "own_track.1.mute";
    }
    SUBCASE("its four tracks are muted")
    {
        song.trackGroups[0].mute = true;
        control = "group.1.mute";
    }
    SUBCASE("its four tracks have the volume 0")
    {
        song.trackGroups[0].volume = Volume{0};
        control = "own_group.volume";
        open = 70.0;
    }
    SUBCASE("four other tracks are on solo")
    {
        song.trackGroups[2].solo = true;
        control = "group.3.solo";
    }
    SUBCASE("the master volume is 0")
    {
        song.masterVolume = Volume{0};
        control = "master.volume";
        open = 70.0;
    }
    REQUIRE_FALSE(reason(song).empty());

    change(song, {2, 4}, {{control, open}});
    CHECK(reason(song).empty());
    CHECK_FALSE(whyNoNotesToExport(song));
    CHECK(leftOutTracks(song).muted.empty());
    CHECK(leftOutTracks(song).throughSolo.empty());
    const Sound file = exported(song);
    const auto opens = std::ranges::find_if(file.left, [](float sample) { return sample != 0; }) - file.left.begin();
    CHECK(opens >= 4 * 5512 - 221); // It takes the 5 ms before the step.
    CHECK(loudest(file, 4, 5) > 0.02f);
    CHECK(startsWith(file, playback(song)));
}

TEST_CASE("an automation note that opens one track does not bring back the others")
{
    Song song = twoColumns();
    for (const std::size_t track : {0, 1, 4})
        song.tracks[track].mute = true;
    change(song, {0, 4}, {{"track.5.mute", "off"}});
    CHECK(leftOutTracks(song).muted == std::vector{0, 1});

    // An own name counts for the row in which the pattern stands, and that is the first one.
    change(song, {0, 4}, {{"own_track.2.mute", "off"}});
    CHECK(leftOutTracks(song).muted == std::vector{0, 4});

    change(song, {0, 4}, {{"instrument.1.cutoff", 500.0}, {"a.newer.name", 1.0}, {"group.1.mute", "off"}});
    CHECK(leftOutTracks(song).muted == std::vector{0, 1, 4});
    CHECK(reason(song) == "All tracks with notes are muted, or silent because of SOLO.");
}

TEST_CASE("an automation note opens only what it changes, so a track with another reason to be silent stays left out")
{
    Song song = twoColumns();
    song.tracks[4].mute = true; // Tracks 1 and 2 are heard.
    SUBCASE("a muted track gets only a volume")
    {
        song.tracks[1].mute = true;
        change(song, {0, 4}, {{"track.2.volume", 80.0}, {"track.5.volume", 80.0}});
        CHECK(leftOutTracks(song).muted == std::vector{1, 4});
    }
    SUBCASE("while another track is on solo, MUTE goes off")
    {
        song.tracks[0].solo = true;
        change(song, {0, 4}, {{"track.5.mute", "off"}});
        CHECK(leftOutTracks(song).muted.empty());
        CHECK(leftOutTracks(song).throughSolo == std::vector{1, 4});
    }
    SUBCASE("while four others are on solo, SOLO of the track goes on")
    {
        song.trackGroups[2].solo = true;
        change(song, {0, 4}, {{"track.1.solo", "on"}});
        CHECK(leftOutTracks(song).muted == std::vector{4});
        CHECK(leftOutTracks(song).throughSolo.empty());
    }
    SUBCASE("MUTE of the track goes off, but its four tracks stay muted")
    {
        song.trackGroups[1].mute = true;
        change(song, {0, 4}, {{"track.5.mute", "off"}});
        CHECK(leftOutTracks(song).muted == std::vector{4});
    }
    SUBCASE("MUTE of four tracks goes off, but one of them stays muted")
    {
        song.trackGroups[0].mute = song.trackGroups[1].mute = true;
        song.tracks[1].mute = true;
        change(song, {0, 4}, {{"own_group.mute", "off"}});
        CHECK(leftOutTracks(song).muted == std::vector{1, 4});
    }
    SUBCASE("SOLO goes off, and the track is muted")
    {
        song.tracks[0].solo = true;
        change(song, {0, 4}, {{"track.1.solo", "off"}});
        CHECK(leftOutTracks(song).muted == std::vector{4});
        CHECK(leftOutTracks(song).throughSolo.empty());
    }
    CHECK(startsWith(exported(song), playback(song)));
}

TEST_CASE("with one pattern in two rows, a file sounds the same with Track Lock on and after switching it off")
{
    Song song = twoColumns();
    song.order.back().at(1) = song.order.back().at(0);
    change(song, {1, 3}, {{"own_instrument.2.cutoff", 200.0}, {"own_track.1.volume", 25.0}});
    Editor editor{song};
    REQUIRE(editor.apply(switchTrackLockOn({.controls = {{"waveform", "saw"}}})).ok());
    const Sound locked = playback(editor.song());
    const Sound file = exported(editor.song());
    CHECK(startsWith(file, locked));

    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    REQUIRE(editor.song().patterns.size() > song.patterns.size());
    const Sound after = exported(editor.song());
    CHECK(after.left.size() == file.left.size());
    CHECK(startsWith(after, file));
}

TEST_CASE("a song with as many automation notes as it may have is not refused because of its muted tracks")
{
    // Each pattern stands in two rows, and the muted track is in only one of them.
    Song song = onlyTrackOne();
    song.tempo = Tempo{240};
    song.tracks[0].mute = true;
    song.patterns.resize(1);
    song.order.clear();
    Pattern full = song.patterns[0];
    full.at({3, 1}) = PatternBreak{};
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            full.automation[{track, step}] = {.changes = {{"instrument.1.cutoff", 500.0}}};
    song.patterns.clear();
    const auto count = mostAutomationNotes / full.automation.size();
    for (std::size_t number = 0; number < count; ++number) {
        full.id = patternWithNumber(static_cast<int>(number));
        full.identity = Identity();
        song.patterns.push_back(full);
        Column column = Column::with(full.id);
        column.at(1) = full.id;
        song.order.push_back(column);
    }
    REQUIRE(findProblem(song) == std::nullopt);
    REQUIRE(2 * count * full.automation.size() > mostAutomationNotes);
    CHECK(reason(song).empty());
    CHECK(startsWith(exported(song), playback(song)));
}
