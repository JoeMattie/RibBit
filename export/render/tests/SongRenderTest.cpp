#include "export/render/SongRender.h"

#include "export/render/NoTinyNumbers.h"
#include "export/render/RenderForExport.h"
#include "export/render/tests/TestSound.h"
#include "synth/engine/LiveEngine.h"
#include "synth/engine/SongPlayer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <numbers>
#include <set>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

Song songOfThreeSteps()
{
    Song song = songWithFourPatterns();
    song.patterns[0].at({0, 0}) = Note{};
    song.patterns[0].at({0, 3}) = PatternBreak{};
    return song;
}

Song heldNoteSong(double releaseMs)
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls["sustain"] = 100.0;
    song.instruments[0].controls["release"] = releaseMs;
    song.patterns[0].at({0, 0}) = Note{};
    song.patterns[0].at({0, 4}) = PatternBreak{};
    return song;
}

Song shortNoteInLastBlock()
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{240};
    song.instruments[0].controls["attack"] = 1.0;
    song.instruments[0].controls["decay"] = 40.0;
    song.instruments[0].controls["sustain"] = 0.0;
    song.instruments[0].controls["release"] = 10.0;
    song.patterns[0].at({0, 3}) = Note{};
    song.patterns[0].at({0, 4}) = PatternBreak{};
    return song;
}

Song withReverb(Song song, int milliseconds)
{
    song.effects[0] = Reverb{.length = ReverbLength{milliseconds}};
    song.tracks[0].sends[0] = Volume{80};
    return song;
}

/// The echoes end within the longest tail with up to 60 % repeats.
Song withEchoes(Song song, int repeats)
{
    song.effects[0] = Delay{.left = EchoSteps{4}, .right = EchoSteps{3}, .repeats = Repeats{repeats}};
    song.tracks[0].sends[0] = Volume{80};
    return song;
}

std::vector<float> renderedLeft(const Song& song, double sampleRate, double tail = RenderOptions{}.longestTailSeconds)
{
    std::vector<float> left;
    const RenderOptions options{.sampleRate = sampleRate, .longestTailSeconds = tail};
    const Status status = renderSong(song, options, [&](StereoBlock block) -> Status {
        left.insert(left.end(), block.left.begin(), block.left.end());
        return Done{};
    });
    REQUIRE(status.ok());
    return left;
}

std::vector<float> playedLeft(const Song& song, double sampleRate, int frames)
{
    SongPlayer player(sampleRate, {.loopPattern = false, .repeatSong = false});
    player.makeRoomFor(song);
    player.play(startOfSong(song));
    std::vector<float> left(static_cast<std::size_t>(frames));
    std::vector<float> right(static_cast<std::size_t>(frames));
    const NoTinyNumbers inEffects;
    player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right});
    left.erase(left.begin(), left.begin() + player.delayFrames(song));
    return left;
}

/// How loud this tone is while the note of heldNoteSong() is held.
double levelOf(std::span<const float> sound, double hertz, double sampleRate)
{
    const auto framesIn = [&](double seconds) { return static_cast<std::size_t>(seconds * sampleRate); };
    const auto middle = sound.subspan(framesIn(0.1), framesIn(0.3));
    std::complex<double> sum;
    for (std::size_t frame = 0; frame < middle.size(); ++frame) {
        const double turns = (static_cast<double>(frame) + 0.5) / static_cast<double>(middle.size());
        const double share = 1 - std::cos(2 * std::numbers::pi * turns); // So the ends of the part make no tones.
        sum += share * middle[frame]
            * std::polar(1.0, -2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate);
    }
    return 2 * std::abs(sum) / static_cast<double>(middle.size());
}

void checkEndMatchesPlayback(const Song& song, double sampleRate)
{
    const std::vector<float> rendered = renderedLeft(song, sampleRate);
    const std::vector<float> played = playedLeft(song, sampleRate, static_cast<int>(sampleRate * 12));
    REQUIRE(rendered.size() < played.size());
    CHECK(std::ranges::equal(rendered, std::span(played).first(rendered.size())));
    CHECK(std::ranges::all_of(std::span(played).subspan(rendered.size()), [](float sample) { return sample == 0.0f; }));
}

} // namespace

TEST_CASE("without a tail, the render is exactly as long as the song")
{
    int frames = 0;
    const Status status = renderSong(songOfThreeSteps(), {.sampleRate = 48000, .longestTailSeconds = 0}, [&](StereoBlock block) -> Status {
        frames += block.frames();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(frames == 18000); // Three steps of 6000 samples.
}

TEST_CASE("the last sound fades out instead of being cut off")
{
    int frames = 0;
    float last = 1;
    const Status status = renderSong(songOfThreeSteps(), {.sampleRate = 48000}, [&](StereoBlock block) -> Status {
        frames += block.frames();
        last = block.left.back();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(frames > 18000);
    CHECK(frames < 18000 + 48000);
    CHECK(last == 0.0f);
}

TEST_CASE("a render has every sample of playback, without the delay of the limiter")
{
    const Song song = songOfThreeSteps();
    std::vector<float> rendered;
    const Status status = renderSong(song, {.sampleRate = 48000}, [&](StereoBlock block) -> Status {
        rendered.insert(rendered.end(), block.left.begin(), block.left.end());
        return Done{};
    });
    REQUIRE(status.ok());

    SongPlayer player(48000, {.loopPattern = false, .repeatSong = false});
    player.play(startOfSong(song));
    std::vector<float> played(96000);
    std::vector<float> right(played.size());
    player.render(PlayableSong(std::make_shared<const Song>(song)), {played, right});
    played.erase(played.begin(), played.begin() + player.delayFrames());

    REQUIRE(rendered.size() < played.size());
    CHECK(rendered[1] != 0.0f); // A wave may begin with one sample of silence.
    CHECK(std::ranges::equal(rendered, std::span(played).first(rendered.size())));
    CHECK(std::ranges::all_of(std::span(played).subspan(rendered.size()), [](float sample) { return sample == 0.0f; }));
}

TEST_CASE("the export has every sample of playback at the slow and the uneven speeds of the arpeggiator")
{
    Song song = heldNoteSong(50);
    song.patterns[0].at({0, 4}) = Empty{}; // So the note sounds for the whole pattern.
    ControlValues& controls = song.instruments[0].controls;
    for (const auto& [pitch, semitones] : {std::pair{"arpeggio_2", 4}, {"arpeggio_3", 7}, {"arpeggio_4", 11}})
        controls[pitch] = static_cast<double>(semitones);
    controls["arpeggio"] = "on";
    std::set<std::vector<float>> different;
    const std::vector<const char*> speeds{"4_per_step", "1_per_4_steps", "3_per_8_steps", "2_per_3_steps",
        "5_per_4_steps", "4_per_3_steps", "3_per_2_steps", "5_per_2_steps", "5_per_step"};
    for (const char* speed : speeds) {
        CAPTURE(speed);
        controls["arpeggio_speed"] = speed;
        checkEndMatchesPlayback(song, 44100);
        different.insert(renderedLeft(song, 44100));
    }
    CHECK(different.size() == speeds.size());
}

TEST_CASE("a render can be cancelled")
{
    const Status status = renderSong(
        songOfThreeSteps(), {}, [](StereoBlock) -> Status { return Done{}; },
        {.onProgress = {}, .shouldCancel = [] { return true; }});
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
}

TEST_CASE("a song that ends in silence gets no tail")
{
    int frames = 0;
    const Status status = renderSong(makeNewSong(), {.sampleRate = 48000}, [&](StereoBlock block) -> Status {
        frames += block.frames();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(frames == 192000); // 32 steps of 6000 samples.
}

TEST_CASE("the length of a song is known before it is rendered")
{
    Song song = songOfThreeSteps();
    song.order = inFirstRow({PatternId{1}, PatternId{1}});
    CHECK(songFrames(song, 48000) == 36000);
    CHECK(songFrames(song, 48000, PositionRange{1, 1}) == 18000);
    CHECK(songFrames(song, 48000, PositionRange{1, 2}) == 0);
}

TEST_CASE("a song that cannot play is refused")
{
    Song song = songOfThreeSteps();
    song.patterns[0].at({0, 0}) = PatternBreak{};
    const Status status = renderSong(song, {}, [](StereoBlock) -> Status { return Done{}; });
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
}

TEST_CASE("the length of the longest song is right to the sample")
{
    Song song = songWithFourPatterns();
    song.order.assign(mostOrderEntries, Column::with(PatternId{1}));
    song.shuffle = Shuffle{100}; // Makes no difference to a pattern with an even number of steps.
    song.tempo = Tempo{40};
    // A step at 40 BPM is 0.375 seconds.
    CHECK(songFrames(song, 48000) == std::int64_t{mostOrderEntries} * 32 * 18000);
    song.tempo = Tempo{277};
    const double seconds = mostOrderEntries * 32 * 15 / 277.0;
    CHECK(songFrames(song, 44100) == std::llround(seconds * 44100));
}

TEST_CASE("the tail of a held note is within the range the spec allows")
{
    const Song song = heldNoteSong(2000);
    for (const double sampleRate : {44100.0, 48000.0}) {
        std::int64_t frames = 0;
        const Status status = renderSong(song, {.sampleRate = sampleRate}, [&](StereoBlock block) -> Status {
            frames += block.frames();
            return Done{};
        });
        REQUIRE(status.ok());
        const double tailSeconds = static_cast<double>(frames - songFrames(song, sampleRate)) / sampleRate;
        CHECK(tailSeconds >= 3.23);
        CHECK(tailSeconds <= 3.43);
    }
}

TEST_CASE("a release of 5,950 ms ends before the longest tail, so nothing is faded")
{
    const Song song = heldNoteSong(5950);
    for (const double sampleRate : {44100.0, 48000.0}) {
        Sound played;
        const Status status = renderSong(song, {.sampleRate = sampleRate}, [&](StereoBlock block) -> Status {
            played.add(block);
            return Done{};
        });
        REQUIRE(status.ok());

        const TemporaryFolder folder;
        auto exported = renderForExport(
            song, {.end = SongEnd::soundsFadeOut, .scratchFolder = folder.path, .sampleRate = sampleRate});
        REQUIRE(exported.ok());
        RenderedSong rendered = std::move(exported).value();
        const Sound whole = playAll(rendered);
        CHECK(std::ranges::equal(whole.left, played.left));
        CHECK(std::ranges::equal(whole.right, played.right));
    }
}

TEST_CASE("the end of the held note is the end of playback without the delay")
{
    checkEndMatchesPlayback(heldNoteSong(2000), 48000);
}

TEST_CASE("the end of a short note in the last block is the end of playback without the delay")
{
    checkEndMatchesPlayback(shortNoteInLastBlock(), 48000);
}

TEST_CASE("a render waits for the last echo, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    const Song song = withEchoes(dry, 30);
    checkEndMatchesPlayback(song, 48000);
    const auto echoes = static_cast<int>(renderedLeft(song, 48000).size() - renderedLeft(dry, 48000).size());
    CHECK(echoes > 5 * 12000); // Four steps are 12,000 samples, and an echo of 30 % is 100 dB down after ten.
    CHECK(echoes < 11 * 12000);
}

TEST_CASE("a render waits for the end of the longest reverb, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    const Song song = withReverb(dry, ReverbLength::highest);
    checkEndMatchesPlayback(song, 48000);
    const auto tail = static_cast<int>(renderedLeft(song, 48000).size() - renderedLeft(dry, 48000).size());
    CHECK(tail > 4 * 48000);
    CHECK(tail < 10 * 48000);
}

TEST_CASE("a render waits for the last echo and the reverb of Master, and has every sample of playback")
{
    const Song dry = songOfThreeSteps();
    Song song = dry;
    SUBCASE("a delay") { song.masterEffects[0] = Delay{.left = EchoSteps{4}, .repeats = Repeats{50}}; }
    SUBCASE("a reverb") { song.masterEffects[3] = Reverb{.length = ReverbLength{1500}}; }
    SUBCASE("eight effects")
    {
        song.masterEffects = {Eq{}, Compressor{.threshold = CompressorThreshold{-30}}, TubeDrive{}, Tremolo{},
            Pumper{}, TrackFilter{.cutoff = Cutoff{3000}}, Maximizer{},
            Delay{.left = EchoSteps{4}, .repeats = Repeats{50}}};
    }
    CHECK(renderedLeft(song, 48000).size() > renderedLeft(dry, 48000).size() + 24000);
    checkEndMatchesPlayback(song, 48000);
}

TEST_CASE("a render waits for a filter that rings, and has every sample of playback")
{
    Song song = shortNoteInLastBlock();
    song.effects[0] = TrackFilter{.cutoff = Cutoff{Cutoff::lowest}, .resonance = Resonance{100}};
    song.tracks[0].sends[0] = Volume{100};
    checkEndMatchesPlayback(song, 48000);
}

TEST_CASE("a render has every sample of playback through a compressor, and does not wait until that lets go")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}};
    song.tracks[0].sends[0] = Volume{100};
    checkEndMatchesPlayback(song, 48000);
    const auto sound = renderedLeft(song, 48000);
    CHECK(sound.size() == renderedLeft(dry, 48000).size());
    CHECK(sound != renderedLeft(dry, 48000));
}

TEST_CASE("a render has every sample of playback through a pumper or a tremolo, and is as long as without it")
{
    Song song = heldNoteSong(1000);
    const auto dry = renderedLeft(song, 48000);
    constexpr Pumper pumper{.steps = PumperSteps{2}, .depth = PumperDepth{100}};
    constexpr Tremolo tremolo{.steps = TremoloSteps{3}, .shape = TremoloShape{50}};
    song.tracks[0].sends[0] = Volume{100};
    song.effects.fill(NoEffect{});
    SUBCASE("a pumper in the rack") { song.effects[0] = pumper; }
    SUBCASE("a pumper on Master") { song.masterEffects[0] = pumper; }
    SUBCASE("a pumper with a custom curve in the rack") { song.effects[0] = Pumper{.steps = PumperSteps{2}, .depth = PumperDepth{100}, .customCurve = doublePumperCurve()}; }
    SUBCASE("a pumper with a custom curve on Master") { song.masterEffects[0] = Pumper{.steps = PumperSteps{2}, .depth = PumperDepth{100}, .customCurve = doublePumperCurve()}; }
    SUBCASE("a tremolo in the rack") { song.effects[0] = tremolo; }
    SUBCASE("a tremolo on Master") { song.masterEffects[0] = tremolo; }
    song.shuffle = Shuffle{40};
    checkEndMatchesPlayback(song, 48000);
    const auto sound = renderedLeft(song, 48000);
    CHECK(sound.size() == dry.size());
    CHECK(sound != dry);
}

TEST_CASE("a tremolo with Steps on matches live playback after a mid-song jump and across variable block sizes")
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls["sustain"] = 100.0;
    song.instruments[0].controls["release"] = 10.0; // Previous notes fade out completely within settle window.
    song.order = inFirstRow({patternWithNumber(0), patternWithNumber(1)});
    slotIn(song, 0, {0, 0}) = Note{};
    slotIn(song, 0, {0, 8}) = Stop{}; // Silence before pattern 1 so single-position export matches whole song.
    slotIn(song, 1, {0, 5}) = Note{};
    song.tempo = Tempo{120}; // Exact 6000 frames per step (30 frames/tick) so note onsets align to whole samples.
    song.shuffle = Shuffle{40};
    Tremolo stepped{};
    stepped.useSteps = true;
    stepped.steps = TremoloSteps{1};
    stepped.depth = TremoloDepth{95};
    stepped.shape = TremoloShape{80};
    stepped.stereo = TremoloStereo{65};
    stepped.patternLength = TremoloPatternLength::of12;
    song.tracks[0].sends[0] = Volume{100};
    song.effects.fill(NoEffect{});
    SUBCASE("in the rack") { song.effects[0] = stepped; }
    SUBCASE("on Master") { song.masterEffects[0] = stepped; }

    // First verify end-of-song export parity on a short 4-step pattern too.
    {
        Song shortSong = heldNoteSong(1000);
        shortSong.tracks[0].sends[0] = Volume{100};
        shortSong.effects.fill(NoEffect{});
        shortSong.effects[0] = stepped;
        checkEndMatchesPlayback(shortSong, 48000);
    }

    // Export the whole 2-pattern song, then compare against live playback that jumps mid-song to position 1, step 5.
    std::vector<float> exportedLeft, exportedRight;
    REQUIRE(renderSong(song, {.sampleRate = 48000, .longestTailSeconds = 0}, [&](StereoBlock block) -> Status {
        exportedLeft.insert(exportedLeft.end(), block.left.begin(), block.left.end());
        exportedRight.insert(exportedRight.end(), block.right.begin(), block.right.end());
        return Done{};
    }).ok());

    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(48000, {.loopPattern = false, .repeatSong = false});
    player.makeRoomFor(song);
    const int delay = player.delayFrames(song);
    player.play({0, 0});
    std::vector<float> scratchL(512), scratchR(512);
    auto renderFor = [&](int frames, int blockSize, std::vector<float>& outL, std::vector<float>& outR) {
        int done = 0;
        while (done < frames) {
            const int count = std::min(blockSize, frames - done);
            if (static_cast<int>(scratchL.size()) < count) {
                scratchL.resize(static_cast<std::size_t>(count));
                scratchR.resize(static_cast<std::size_t>(count));
            }
            player.render(playable,
                {std::span(scratchL).first(static_cast<std::size_t>(count)),
                    std::span(scratchR).first(static_cast<std::size_t>(count))});
            outL.insert(outL.end(), scratchL.begin(), scratchL.begin() + count);
            outR.insert(outR.end(), scratchR.begin(), scratchR.begin() + count);
            done += count;
        }
    };

    // Play 2 steps, then request a jump to column 1, step 5 (song step 37).
    constexpr int stepLen = 6000;
    std::vector<float> discardL, discardR;
    renderFor(2 * stepLen + 500, 256, discardL, discardR);
    player.jumpTo({1, 5});
    // Advance until the jump takes effect on the step boundary.
    while (player.position() != PlayPosition{1, 5})
        renderFor(64, 64, discardL, discardR);
    const auto leftInStep5 = player.framesUntilNextStep(playable);
    REQUIRE(leftInStep5.has_value());
    const int framesOfStep5 = static_cast<int>(std::llround(
        exactFrame(static_cast<double>(stepStartTick(6, song.shuffle) - stepStartTick(5, song.shuffle)),
            song.tempo, 48000)));
    const int alreadyIntoStep5 = framesOfStep5 - static_cast<int>(*leftInStep5);

    // Render 6 steps after the jump with variable block sizes (73 frames) and compare against export.
    std::vector<float> liveL, liveR;
    renderFor(6 * stepLen, 73, liveL, liveR);

    const auto jumpFrame = static_cast<std::size_t>(std::llround(
        exactFrame(static_cast<double>(stepStartTick(stepCount, song.shuffle) + stepStartTick(5, song.shuffle)),
            song.tempo, 48000))) + static_cast<std::size_t>(alreadyIntoStep5);
    const std::size_t settle = static_cast<std::size_t>(delay + 1200);
    const std::size_t compareFrames = static_cast<std::size_t>(3 * stepLen);
    REQUIRE(jumpFrame + settle + compareFrames <= exportedLeft.size());
    REQUIRE(settle + compareFrames <= liveL.size());
    float maxDiff = 0;
    for (std::size_t i = 0; i < compareFrames; ++i) {
        const std::size_t exportIdx = jumpFrame + settle - static_cast<std::size_t>(delay) + i;
        maxDiff = std::max(maxDiff, std::abs(liveL[settle + i] - exportedLeft[exportIdx]));
        maxDiff = std::max(maxDiff, std::abs(liveR[settle + i] - exportedRight[exportIdx]));
    }
    CHECK(maxDiff < 0.001f);

    // Single-position export of column 1 also matches the full song export (including non-integer tempo).
    song.tempo = Tempo{118};
    const auto renderPart = [&](std::optional<PositionRange> positions) {
        std::vector<float> left;
        REQUIRE(renderSong(song, {.sampleRate = 48000, .longestTailSeconds = 0, .positions = positions},
            [&](StereoBlock block) -> Status {
                left.insert(left.end(), block.left.begin(), block.left.end());
                return Done{};
            }).ok());
        return left;
    };
    const std::vector<float> whole = renderPart({});
    const std::vector<float> second = renderPart(PositionRange{1, 1});
    REQUIRE(whole.size() >= second.size());
    const std::size_t offset = whole.size() - second.size();
    float maxPosDiff = 0;
    for (std::size_t i = 1200; i < second.size(); ++i)
        maxPosDiff = std::max(maxPosDiff, std::abs(second[i] - whole[offset + i]));
    CHECK(maxPosDiff < 0.001f);
}

TEST_CASE("a render has every sample of playback through a filter with Wobble or Follow")
{
    Song song = heldNoteSong(1000);
    song.shuffle = Shuffle{40};
    TrackFilter filter{.wobble = Wobble{80}, .shape = TrackFilter::Shape::random, .steps = WobbleSteps{1}};
    song.effects.fill(NoEffect{});
    song.tracks[0].sends[0] = Volume{100};
    SUBCASE("in the rack") { song.effects[0] = filter; }
    SUBCASE("on Master, without Sync")
    {
        filter.sync = false;
        song.masterEffects[0] = filter;
    }
    SUBCASE("in the rack, with Follow") { song.effects[0] = TrackFilter{.follow = Follow{100}}; }
    checkEndMatchesPlayback(song, 48000);
}

TEST_CASE("a position that is exported alone has the part of a long sweep that it has in the song")
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"waveform", std::string("square")}, {"sustain", 100.0}};
    song.order = inFirstRow({patternWithNumber(0), patternWithNumber(1), patternWithNumber(2)});
    slotIn(song, 2, {0, 0}) = Note{};
    song.effects.fill(NoEffect{});
    song.effects[0] =
        TrackFilter{.wobble = Wobble{100}, .shape = TrackFilter::Shape::ramp, .steps = WobbleSteps{128}};
    song.tracks[0].sends[0] = Volume{100};
    const auto soundOf = [&](std::optional<PositionRange> positions) {
        std::vector<float> left;
        const Status status = renderSong(song,
            {.sampleRate = 48000, .longestTailSeconds = 0, .positions = positions}, [&](StereoBlock block) -> Status {
                left.insert(left.end(), block.left.begin(), block.left.end());
                return Done{};
            });
        REQUIRE(status.ok());
        return left;
    };
    const std::vector<float> whole = soundOf({});
    const std::vector<float> alone = soundOf(PositionRange{2, 2});
    constexpr std::size_t length = stepCount * 6000;
    REQUIRE(whole.size() == 3 * length);
    REQUIRE(alone.size() == length);
    float loudest = 0, difference = 0;
    for (std::size_t frame = 0; frame < length; ++frame) {
        loudest = std::max(loudest, std::abs(alone[frame]));
        difference = std::max(difference, std::abs(alone[frame] - whole[2 * length + frame]));
    }
    CHECK(loudest > 0.01f);
    CHECK(difference < 0.001f * loudest);
}

TEST_CASE("a render has every sample of playback through a gate, and does not wait until that is shut")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    constexpr Gate slow{.threshold = GateThreshold{-40},
        .attack = GateAttack{20},
        .hold = GateHold{1000},
        .release = GateRelease{2000}};
    SUBCASE("in the rack")
    {
        song.effects[0] = slow;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("on Master") { song.masterEffects[0] = slow; }
    checkEndMatchesPlayback(song, 48000);
    const auto sound = renderedLeft(song, 48000);
    CHECK(sound.size() == renderedLeft(dry, 48000).size());
    CHECK(sound != renderedLeft(dry, 48000));
}

TEST_CASE("a render does not begin later or get longer with a maximizer on Master, and has every sample of playback")
{
    Song song = heldNoteSong(1000);
    song.masterVolume = Volume{20};
    const auto dry = renderedLeft(song, 48000);
    SUBCASE("that has nothing to do")
    {
        constexpr Maximizer calm{.loudness = MaximizerLoudness{0}};
        SUBCASE("one") { song.masterEffects[0] = calm; }
        SUBCASE("eight") { song.masterEffects.fill(calm); }
        SUBCASE("one that is off")
        {
            song.masterEffects[3] = Maximizer{.loudness = MaximizerLoudness{48}, .isOn = false};
        }
        CHECK((renderedLeft(song, 48000) == dry));
    }
    SUBCASE("that makes the song louder")
    {
        song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{24}};
        const auto louder = renderedLeft(song, 48000);
        CHECK(louder.size() == dry.size());
        const auto beginning = [](const std::vector<float>& sound) {
            return std::ranges::find_if(sound, [](float sample) { return sample != 0; }) - sound.begin();
        };
        CHECK(beginning(louder) == beginning(dry));
        CHECK(loudestSample(louder) > 1.5f * loudestSample(dry));
    }
    checkEndMatchesPlayback(song, 48000);
}

TEST_CASE("a render with effects of four tracks begins and ends in time, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    GroupPlaces& effects = song.trackGroups[0].effects;
    SUBCASE("a delay")
    {
        effects[1] = Delay{.left = EchoSteps{4}, .repeats = Repeats{50}};
        CHECK(renderedLeft(song, 48000).size() > renderedLeft(dry, 48000).size() + 24000);
    }
    SUBCASE("maximizers that have nothing to do")
    {
        song.masterVolume = Volume{20};
        const auto expected = renderedLeft(song, 48000);
        constexpr Maximizer calm{.loudness = MaximizerLoudness{0}};
        effects[0] = calm;
        song.trackGroups[2].effects = {calm, calm};
        song.masterEffects[3] = calm;
        CHECK((renderedLeft(song, 48000) == expected));
    }
    SUBCASE("a pumper")
    {
        song.shuffle = Shuffle{40}; // So the steps begin somewhere in a block.
        const auto plain = renderedLeft(song, 48000);
        effects[0] = Pumper{.steps = PumperSteps{2}, .depth = PumperDepth{100}};
        CHECK(renderedLeft(song, 48000).size() == plain.size());
        CHECK(renderedLeft(song, 48000) != plain);
    }
    SUBCASE("a chorus")
    {
        effects[0] = Chorus{.sync = true, .steps = ChorusSteps{8}, .depth = ChorusDepth{70}, .voices = ChorusVoices{4},
            .cleanBass = ChorusBass{150}, .warm = true, .mix = ChorusMix{65}};
        CHECK(renderedLeft(song, 48000) != renderedLeft(dry, 48000));
        CHECK(renderedLeft(song, 48000).size() < renderedLeft(dry, 48000).size() + 24000);
    }
    checkEndMatchesPlayback(song, 48000);
}

TEST_CASE("a render has every sample of playback through a chorus across rack, group, and Master")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    constexpr Chorus chorus{.sync = true,
        .steps = ChorusSteps{4},
        .depth = ChorusDepth{65},
        .voices = ChorusVoices{5},
        .stereo = ChorusStereo{90},
        .cleanBass = ChorusBass{140},
        .warm = true,
        .mix = ChorusMix{70}};
    SUBCASE("in the rack")
    {
        song.effects[0] = chorus;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("on a group") { song.trackGroups[0].effects[0] = chorus; }
    SUBCASE("on Master") { song.masterEffects[0] = chorus; }
    for (const double sampleRate : {44100.0, 48000.0}) {
        CAPTURE(sampleRate);
        checkEndMatchesPlayback(song, sampleRate);
        const auto sound = renderedLeft(song, sampleRate);
        CHECK(sound != renderedLeft(dry, sampleRate));
        CHECK(sound.size() < renderedLeft(dry, sampleRate).size() + 24000);
    }
}

TEST_CASE("a render waits for an EQ that rings, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    Eq eq;
    eq.bands[1] = {.frequency = EqFrequency{60}, .gain = EqGain{EqGain::highest}, .q = EqQ{EqQ::highest}};
    song.effects[0] = eq;
    song.tracks[0].sends[0] = Volume{100};
    checkEndMatchesPlayback(song, 48000);
    CHECK(renderedLeft(song, 48000).size() > renderedLeft(dry, 48000).size() + 24000);
}

TEST_CASE("a render waits a moment for the tubes of a tube drive, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    constexpr TubeDrive dirty{.drive = TubeDriveAmount{100}};
    SUBCASE("in the rack")
    {
        song.effects[0] = dirty;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("on Master") { song.masterEffects[0] = dirty; }
    checkEndMatchesPlayback(song, 48000);
    const auto sound = renderedLeft(song, 48000);
    CHECK(sound != renderedLeft(dry, 48000));
    CHECK(sound.size() < renderedLeft(dry, 48000).size() + 24000);
}

TEST_CASE("a render waits a moment for an amp, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    song.effects[0] = Amp{.gain = AmpGain{100}};
    song.tracks[0].sends[0] = Volume{100};
    checkEndMatchesPlayback(song, 48000);
    const auto sound = renderedLeft(song, 48000);
    CHECK(sound != renderedLeft(dry, 48000));
    CHECK(sound.size() < renderedLeft(dry, 48000).size() + 24000);

    for (const auto model : {Amp::Model::americanClean, Amp::Model::americanTweed, Amp::Model::britishChime}) {
        song.effects[0] = Amp{.gain = AmpGain{60}, .model = model};
        checkEndMatchesPlayback(song, 48000);
        CHECK(renderedLeft(song, 48000) != sound);
    }
}

TEST_CASE("a render waits a moment for a fuzz, and has every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    constexpr Fuzz torn{.drive = FuzzDrive{100}, .fuzz = FuzzAmount{100}};
    SUBCASE("in the rack")
    {
        song.effects[0] = torn;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("on Master") { song.masterEffects[0] = torn; }
    checkEndMatchesPlayback(song, 48000);
    const auto sound = renderedLeft(song, 48000);
    CHECK(sound != renderedLeft(dry, 48000));
    CHECK(sound.size() < renderedLeft(dry, 48000).size() + 24000);
}

TEST_CASE("a render has every sample of playback through a crusher, and waits only a moment for it")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    constexpr Crusher rough{.bits = CrusherBits{1}, .rate = CrusherRate{2000}, .jitter = CrusherJitter{60},
        .cleanBass = CrusherBass{80}};
    SUBCASE("in the rack")
    {
        song.effects[0] = rough;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("on Master") { song.masterEffects[0] = rough; }
    for (const double sampleRate : {44100.0, 48000.0}) {
        CAPTURE(sampleRate);
        checkEndMatchesPlayback(song, sampleRate);
        const auto sound = renderedLeft(song, sampleRate);
        CHECK(sound != renderedLeft(dry, sampleRate));
        CHECK(sound.size() < renderedLeft(dry, sampleRate).size() + 24000);
    }
}

TEST_CASE("Vinyl renders the live samples and leaves no surface noise in the tail")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    SUBCASE("Insert")
    {
        song.effects[0] = Vinyl{};
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("Send")
    {
        song.effects[0] = Vinyl{};
        song.effectsTurnedAround[0] = true;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("strip") { song.trackGroups[0].effects[0] = Vinyl{}; }
    SUBCASE("Master") { song.masterEffects[0] = Vinyl{}; }
    for (double rate : {44100.0, 192000.0}) {
        checkEndMatchesPlayback(song, rate);
        const auto sound = renderedLeft(song, rate);
        const auto plain = renderedLeft(dry, rate);
        CHECK(sound != plain);
        CHECK(sound.size() < plain.size() + static_cast<std::size_t>(rate / 2));
    }
}

TEST_CASE("a render has every sample of playback through a distortion, and waits only a moment for it")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    Distortion pedal{.gain = DistortionGain{80},
        .scoop = DistortionScoop{45},
        .sweetSpot = DistortionSweetSpot{700},
        .magic = DistortionMagic{75},
        .ball = Distortion::Ball::shoot};
    SUBCASE("shoot in the rack")
    {
        song.effects[0] = pedal;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("roll in the rack")
    {
        pedal.ball = Distortion::Ball::roll;
        song.effects[0] = pedal;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("shoot on a group") { song.trackGroups[0].effects[0] = pedal; }
    SUBCASE("shoot on Master") { song.masterEffects[0] = pedal; }
    for (const double sampleRate : {44100.0, 48000.0}) {
        CAPTURE(sampleRate);
        checkEndMatchesPlayback(song, sampleRate);
        const auto sound = renderedLeft(song, sampleRate);
        CHECK(sound != renderedLeft(dry, sampleRate));
        CHECK(sound.size() < renderedLeft(dry, sampleRate).size() + 36000);
    }
}

TEST_CASE("a render has every sample of playback through a ring mod, and waits only a moment for it")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    RingMod pedal{.frequency = RingModFrequency{330},
        .wave = RingModWave{67},
        .direction = RingMod::Direction::up,
        .wobble = RingModWobble{45},
        .sync = true,
        .steps = RingModSteps{4},
        .followNotes = true,
        .mix = RingModMix{80}};
    SUBCASE("Up with Follow notes in the rack")
    {
        song.effects[0] = pedal;
        song.tracks[0].sends[0] = Volume{100};
    }
    SUBCASE("Down on a group")
    {
        pedal.direction = RingMod::Direction::down;
        song.trackGroups[0].effects[0] = pedal;
    }
    SUBCASE("Both on Master")
    {
        pedal.direction = RingMod::Direction::both;
        song.masterEffects[0] = pedal;
    }
    for (const double sampleRate : {44100.0, 48000.0}) {
        CAPTURE(sampleRate);
        checkEndMatchesPlayback(song, sampleRate);
        const auto sound = renderedLeft(song, sampleRate);
        CHECK(sound != renderedLeft(dry, sampleRate));
        CHECK(sound.size() < renderedLeft(dry, sampleRate).size() + 36000);
    }
}

TEST_CASE("a crusher takes as many samples a second in a file of any sample rate")
{
    constexpr double rate = 3000;
    const double note = 440 * std::pow(2, (Note{}.pitch.value() - 69) / 12.0);
    Song song = heldNoteSong(10);
    song.instruments[0].controls["waveform"] = std::string("sine");
    song.effects[0] = Crusher{.bits = CrusherBits{16}, .rate = CrusherRate{3000}, .tone = CrusherTone{100}};
    song.tracks[0].sends[0] = Volume{100};
    for (const double sampleRate : {44100.0, 48000.0}) {
        CAPTURE(sampleRate);
        const auto sound = renderedLeft(song, sampleRate);
        const double level = levelOf(sound, note, sampleRate);
        REQUIRE(level > 0.01);
        // The tones that a sound gets when each of its samples stays until the next one.
        for (const double hertz : {rate - note, rate + note})
            CHECK(levelOf(sound, hertz, sampleRate) / level == doctest::Approx(note / hertz).epsilon(0.1));
    }
}

TEST_CASE("echoes that ring for longer than the longest tail are faded out there")
{
    const Song song = withEchoes(shortNoteInLastBlock(), Repeats::highest);
    const TemporaryFolder folder;
    auto exported =
        renderForExport(song, {.end = SongEnd::soundsFadeOut, .scratchFolder = folder.path, .sampleRate = 48000});
    REQUIRE(exported.ok());
    RenderedSong rendered = std::move(exported).value();
    const Sound sound = playAll(rendered);
    CHECK(static_cast<std::int64_t>(sound.left.size()) == songFrames(song, 48000) + 10 * 48000);
    CHECK(sound.left.back() == 0.0f);
}

// Number 5 under "How to check it" in docs/spec/later-features.md.
TEST_CASE("the echo of a short hit on the last step is in the file, and an exact stop leaves the length as it is")
{
    Song hit = makeNewSong();
    hit.instruments[0].controls = {{"attack", 1.0}, {"decay", 40.0}, {"sustain", 0.0}, {"release", 10.0}};
    hit.patterns[0].at({0, stepCount - 1}) = Note{};
    const Song song = withEchoes(hit, 0);
    const TemporaryFolder folder;
    const auto framesFrom = [&](SongEnd end) {
        auto exported = renderForExport(song, {.end = end, .scratchFolder = folder.path, .sampleRate = 48000});
        REQUIRE(exported.ok());
        RenderedSong rendered = std::move(exported).value();
        return playAll(rendered).left;
    };
    const std::vector<float> sound = framesFrom(SongEnd::soundsFadeOut);
    const auto end = sound.begin() + songFrames(song, 48000);
    const auto echo = std::find_if(end, sound.end(), [](float sample) { return sample != 0.0f; });
    CHECK(echo - end >= 18000); // 375 ms.
    CHECK(echo - end <= 18001); // A wave may begin with one sample of silence.
    CHECK(*std::max_element(echo, sound.end()) > 0.01f);

    CHECK(static_cast<std::int64_t>(framesFrom(SongEnd::stopAtLastStep).size()) == songFrames(song, 48000));
}

TEST_CASE("live playback and export match sample-for-sample with strip and Master Mix and automation glides")
{
    Song song = heldNoteSong(100.0);
    song.trackGroups[0].effects[0] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{1800},
        .mix = EffectMix{50}};
    song.trackGroups[0].effects[1] = Crusher{.bits = CrusherBits{8}, .rate = CrusherRate{12000}, .mix = EffectMix{40}};
    song.masterEffects[0] = TubeDrive{.drive = TubeDriveAmount{60}, .mix = EffectMix{50}};
    song.masterEffects[1] = Compressor{.threshold = CompressorThreshold{-24}, .mix = CompressorMix{50}};
    song.patterns[0].automation[{0, 0}] = {.changes = {{"group.1.effect.1.filter.mix", 10.0},
                                               {"master.effect.1.tube_drive.mix", 20.0}}};
    song.patterns[0].automation[{0, 2}] = {.changes = {{"group.1.effect.1.filter.mix", 90.0},
                                               {"master.effect.1.tube_drive.mix", 80.0}},
        .glide = true};
    checkEndMatchesPlayback(song, 48000);

    // 0% Mix on strip and Master matches a song with no effects at all.
    Song bypass = heldNoteSong(100.0);
    const std::vector<float> clean = renderedLeft(bypass, 48000);
    bypass.trackGroups[0].effects[0] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{1800},
        .mix = EffectMix{0}};
    bypass.masterEffects[0] = TubeDrive{.drive = TubeDriveAmount{80}, .mix = EffectMix{0}};
    CHECK(renderedLeft(bypass, 48000) == clean);
}

TEST_CASE("Tiny speaker noise ends in silence and exports every sample of playback")
{
    const Song dry = shortNoteInLastBlock();
    Song song = dry;
    const TinySpeaker pedal{.battery{25}, .noise{100}};
    SUBCASE("insert") {
        song.effects[7] = pedal;
        song.tracks[0].sends[7] = Volume{100};
    }
    SUBCASE("send") {
        song.effects[7] = pedal;
        song.effectsTurnedAround[7] = true;
        song.tracks[0].sends[7] = Volume{100};
    }
    SUBCASE("strip") { song.trackGroups[0].effects[1] = pedal; }
    SUBCASE("Master") { song.masterEffects[1] = pedal; }
    checkEndMatchesPlayback(song, 48000);
    const auto wet = renderedLeft(song, 48000);
    const auto clean = renderedLeft(dry, 48000);
    CHECK(wet != clean);
    CHECK(wet.size() < clean.size() + 12000);
}

TEST_CASE("stutter export matches playback and ends in silence with Hold still on")
{
    Song song = heldNoteSong(25);
    song.masterEffects[0] = Stutter{.length = StutterLength{0}, .every = StutterEvery{1},
        .chance = StutterChance{73}, .pitch = StutterPitch{3}, .reverse = true, .chop = true};
    const auto before = renderedLeft(song, 48000);
    song.patterns[0].automation[{0, 2}].changes = {{"master.effect.1.stutter.hold", "on"}};
    CHECK_FALSE(std::ranges::equal(renderedLeft(song, 48000), before));
    for (double rate : {44100., 48000., 96000., 192000.}) {
        const auto rendered = renderedLeft(song, rate);
        REQUIRE(rendered.size() < static_cast<std::size_t>(rate));
        LiveEngine engine;
        engine.prepare(rate, 257);
        engine.setSong(std::make_shared<const Song>(song));
        engine.setOptions({.loopPattern = false, .repeatSong = false});
        engine.play(startOfSong(song));
        const auto delay = static_cast<std::size_t>(engine.delayFrames());
        std::vector<float> live(rendered.size() + delay + 4096), right(live.size());
        for (std::size_t i = 0; i < live.size(); i += 257)
            engine.process(&live[i], &right[i], static_cast<int>(std::min<std::size_t>(257, live.size() - i)));
        CHECK(std::ranges::equal(rendered, std::span(live).subspan(delay, rendered.size())));
        CHECK(loudestSample(std::span(live).last(4096)) == 0);
    }
}

TEST_CASE("live playback and WAV export match bit-for-bit with Flanger across rack, strip, and Master")
{
    Song song = heldNoteSong(150.0);
    song.tracks[0].sends[1] = Volume{100};
    song.effects[1] = Flanger{.sync = true,
        .steps = FlangerSteps{4},
        .depth = FlangerDepth{80},
        .delay = FlangerDelay{15},
        .feedback = FlangerFeedback{75},
        .stereo = FlangerStereo{80},
        .mix = FlangerMix{50},
        .throughZero = true};
    song.trackGroups[0].effects[0] = Flanger{.sync = false,
        .speed = FlangerSpeed{110},
        .depth = FlangerDepth{70},
        .delay = FlangerDelay{30},
        .feedback = FlangerFeedback{-65},
        .stereo = FlangerStereo{60},
        .mix = FlangerMix{45},
        .throughZero = false};
    song.masterEffects[0] = Flanger{.sync = true,
        .steps = FlangerSteps{8},
        .depth = FlangerDepth{60},
        .delay = FlangerDelay{20},
        .feedback = FlangerFeedback{50},
        .stereo = FlangerStereo{100},
        .mix = FlangerMix{35},
        .throughZero = true};
    checkEndMatchesPlayback(song, 48000);

    // Classic Flanger at Mix 0% is bit-identical to dry export.
    Song bypass = heldNoteSong(150.0);
    const std::vector<float> clean = renderedLeft(bypass, 48000);
    bypass.masterEffects[0] = Flanger{.depth = FlangerDepth{100},
        .feedback = FlangerFeedback{90},
        .mix = FlangerMix{0},
        .throughZero = false};
    CHECK(renderedLeft(bypass, 48000) == clean);
}

TEST_CASE("through-zero flangers on Send preserve every dry sample in a render without a tail")
{
    Song song = heldNoteSong(100);
    const auto dry = renderedLeft(song, 48000, 0);
    song.effects.fill(Flanger{.throughZero = true});
    song.effectsTurnedAround.fill(true);
    for (int i = 0; i + 1 < effectPlaceCount; ++i)
        song.effectGoals[static_cast<std::size_t>(i)] = ToEffect{i + 1};
    CHECK((renderedLeft(song, 48000, 0) == dry));
}

TEST_CASE("seven through-zero flangers on Master need more than one export block of preroll at 192 kHz")
{
    constexpr double rate = 192000;
    Song song = songOfThreeSteps();
    song.masterEffects = {};
    std::fill_n(song.masterEffects.begin(), 7, Flanger{.throughZero = true});
    SongPlayer player(rate, {.loopPattern = false, .repeatSong = false});
    player.makeRoomFor(song);
    player.play(startOfSong(song));
    const int preroll = player.delayFrames(song);
    REQUIRE(preroll == 4416);

    const auto frames = static_cast<int>(songFrames(song, rate));
    std::vector<float> left(static_cast<std::size_t>(frames + preroll));
    std::vector<float> right(left.size());
    {
        const NoTinyNumbers inEffects;
        player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right});
    }
    REQUIRE(loudestSample(left) > 0.0f);
    int received = 0;
    const Status status = renderSong(song, {.sampleRate = rate, .longestTailSeconds = 0}, [&](StereoBlock block) -> Status {
        REQUIRE(received + block.frames() <= frames);
        const auto expected = StereoBlock{left, right}.part(preroll + received, block.frames());
        CHECK(std::ranges::equal(block.left, expected.left));
        CHECK(std::ranges::equal(block.right, expected.right));
        received += block.frames();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(received == frames);
}

TEST_CASE("group effects five to eight play and export in order with their own automation")
{
    Song song = heldNoteSong(100.0);
    auto& effects = song.trackGroups[0].effects;
    REQUIRE(effects.size() == 8);
    effects[4] = TrackFilter{.cutoff = Cutoff{300}};
    effects[5] = TubeDrive{.drive = TubeDriveAmount{70}};
    effects[6] = Crusher{.bits = CrusherBits{6}};
    effects[7] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{1200}};
    std::fill_n(effects.begin(), 4, Eq{});
    for (int row = 1; row < rowCount; ++row) {
        song.trackGroups[row].effects = effects;
        song.patterns[row].at({0, 0}) = Note{.pitch = Pitch{60 + row}};
    }
    const auto original = renderedLeft(song, 48000);
    std::swap(effects[4], effects[6]);
    CHECK(renderedLeft(song, 48000) != original);
    std::swap(effects[4], effects[6]);
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        auto& note = song.patterns[row].automation[{0, 0}];
        note.changes = {{"own_group.effect.8.filter.cutoff", 100.0}};
        const auto automated = renderedLeft(song, 48000);
        CHECK(automated != original);
        song.patterns[row].automation.erase(SlotPosition{0, 0});
        auto& filter = std::get<TrackFilter>(song.trackGroups[row].effects[7]);
        filter.cutoff = Cutoff{100};
        CHECK(renderedLeft(song, 48000) == automated);
        filter.cutoff = Cutoff{1200};
    }
    song.patterns[0].automation[{0, 0}] = {.changes = {{"group.4.effect.8.filter.cutoff", 100.0}}};
    checkEndMatchesPlayback(song, 48000);
}

TEST_CASE("distortion on Master hears both simultaneous Shoot launches in playback and offline")
{
    Song one = heldNoteSong(30);
    one.instruments.push_back({.name = "Silent", .controls = {}});
    one.instruments[1].controls["volume"] = 0.0;
    Song two = one;
    // A silent oscillator adds a note trigger without changing the samples entering the pedal.
    two.patterns[0].at({1, 0}) = Note{.instrument = InstrumentNumber{2}};
    Distortion pedal{.gain = DistortionGain{0}, .magic = DistortionMagic{85}};
    one.masterEffects[0] = two.masterEffects[0] = pedal;
    const auto roll = renderedLeft(one, 48000);
    CHECK(renderedLeft(two, 48000) == roll);
    pedal.ball = Distortion::Ball::shoot;
    one.masterEffects[0] = two.masterEffects[0] = pedal;
    const auto single = renderedLeft(one, 48000);
    const auto both = renderedLeft(two, 48000);
    const auto onset = [](const auto& samples) {
        return std::ranges::find_if(samples, [](float x) { return std::abs(x) > 1e-7f; }) - samples.begin();
    };
    CHECK(onset(both) == onset(roll));
    CHECK(onset(both) < 48);
    REQUIRE(both.size() > 6000);
    REQUIRE(single.size() > 6000);
    CHECK_FALSE(std::ranges::equal(std::span(both).subspan(1944, 480), std::span(single).subspan(1944, 480)));
    checkEndMatchesPlayback(two, 48000);
}

TEST_CASE("a note offset in the last shuffled step gives playback and export the same onset")
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{150};
    song.shuffle = Shuffle{60};
    song.patterns[0].at({0, 1}) = Note{.offset = NoteOffset{12}};
    song.patterns[0].at({0, 2}) = PatternBreak{};
    const auto rendered = renderedLeft(song, 48000);
    const auto played = playedLeft(song, 48000, 9600);
    REQUIRE(rendered.size() >= played.size());
    CHECK(std::ranges::equal(played, std::span(rendered).first(played.size())));
    constexpr int onset = 165 * 48;
    REQUIRE(played.size() > onset + 48);
    CHECK(loudestSample(std::span(played).first(onset)) == 0);
    CHECK(loudestSample(std::span(played).subspan(onset, 48)) > 0);
}

TEST_CASE("export trims the delay of the Through Zero setting heard on the first step")
{
    for (const bool enabled : {false, true}) {
        CAPTURE(enabled);
        Song song = heldNoteSong(150.0);
        song.masterEffects[0] = Flanger{.throughZero = enabled};
        const auto expected = renderedLeft(song, 48000);
        song.masterEffects[0] = Flanger{.throughZero = !enabled};
        song.patterns[0].automation[{0, 0}].changes = {
            {"master.effect.1.flanger.through_zero", enabled ? "on" : "off"}};
        CHECK(std::ranges::equal(renderedLeft(song, 48000), expected));
    }
}
