// The rack of effects in the song that plays: what goes into it, and what ends the echoes.

#include "synth/engine/SongPlayer.h"
#include "synth/instruments/Presets.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.

/// Track 1 has a short note on step 1. Its echo comes each 4 steps on both sides.
Song shortNoteWithEchoes()
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    slotIn(song, 0, {0, 0}) = Note{};
    song.effects[0] = Delay{.left = EchoSteps{4}, .right = EchoSteps{4}, .repeats = Repeats{50}, .volume = Volume{100}};
    song.tracks[0].sends[0] = Volume{100};
    return song;
}

class Playing {
public:
    explicit Playing(const Song& song, PlayOptions options = {}) : player(sampleRate, options) { change(song); }

    void change(const Song& song) { playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(song)); }

    std::vector<float> record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        const std::size_t before = allocationsOnThisThread();
        player.render(*playable, {left, right});
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    float loudestIn(int frames)
    {
        float most = 0;
        for (const float sample : record(frames))
            most = std::max(most, std::abs(sample));
        return most;
    }

    /// The first five steps have the note, a gap, and the first echo.
    void playUpToFirstEcho(const Song& song)
    {
        player.play(startOfSong(song));
        record(4 * step + 1000);
    }

    SongPlayer player;

private:
    std::unique_ptr<PlayableSong> playable;
};

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

Song withoutAutomation(Song song)
{
    for (Pattern& pattern : song.patterns)
        pattern.automation.clear();
    return song;
}

std::vector<float> soundOf(const Song& song, int frames)
{
    Playing playing(song);
    playing.player.play(startOfSong(song));
    return playing.record(frames);
}

/// Plays the song, stops it until all is silent, and plays it again right after a change.
std::vector<float> soundAfterChange(const Song& song, const Song& changed, int frames)
{
    Playing playing(song);
    playing.player.play(startOfSong(song));
    playing.record(2 * step);
    playing.player.stop();
    playing.record(step);
    REQUIRE(playing.player.isSilent());
    playing.change(changed);
    playing.player.play(startOfSong(changed));
    return playing.record(frames);
}

} // namespace

TEST_CASE("a send adds echoes in time with the song, and leaves the sound of the track itself alone")
{
    const Song song = shortNoteWithEchoes();
    Song dry = song;
    dry.tracks[0].sends = noSends;
    const auto heard = soundOf(song, 16 * step);
    const auto withoutEchoes = soundOf(dry, 16 * step);
    const int echo = 4 * step + 96; // The limiter is 2 ms late.
    CHECK(std::equal(heard.begin(), heard.begin() + echo, withoutEchoes.begin()));
    const auto loudestFrom = [&](int from) {
        float most = 0;
        for (int frame = from; frame < from + step; ++frame)
            most = std::max(most, std::abs(heard[static_cast<std::size_t>(frame)]));
        return most;
    };
    CHECK(loudestFrom(0) > 0.05f);
    CHECK(loudestFrom(4 * step) > 0.8f * loudestFrom(0));
    CHECK(loudestFrom(8 * step) == doctest::Approx(0.5 * loudestFrom(4 * step)).epsilon(0.1));
    CHECK(loudestFrom(6 * step) == 0.0f);

    Song faster = song;
    faster.tempo = Tempo{240};
    const auto fast = soundOf(faster, 8 * step);
    const auto first = std::ranges::find_if(fast.begin() + step, fast.end(), [](float sample) { return sample != 0; });
    CHECK(first - fast.begin() >= 2 * step + 96);
    CHECK(first - fast.begin() < 2 * step + 100);
}

TEST_CASE("an effect that no track sends to changes no sample")
{
    Song song = shortNoteWithEchoes();
    song.tracks[0].sends = noSends;
    Song without = song;
    without.effects.fill(NoEffect{});
    CHECK(soundOf(song, 10 * step) == soundOf(without, 10 * step));
}

TEST_CASE("volume, MUTE and SOLO of a track count for what it sends, too")
{
    const Song song = shortNoteWithEchoes();
    const auto loudestEcho = [](const Song& played) {
        const auto sound = soundOf(played, 6 * step);
        return *std::max_element(sound.begin() + 4 * step, sound.end());
    };
    const float usual = loudestEcho(song);
    REQUIRE(usual > 0.05f);
    Song quieter = song;
    quieter.tracks[0].volume = Volume{song.tracks[0].volume.value() / 2};
    CHECK(loudestEcho(quieter) == doctest::Approx(usual / 2).epsilon(0.001));

    Song silent = song;
    SUBCASE("mute") { silent.tracks[0].mute = true; }
    SUBCASE("another track is on solo") { silent.tracks[3].solo = true; }
    SUBCASE("volume 0") { silent.tracks[0].volume = Volume{0}; }
    CHECK(loudestEcho(silent) == 0.0f);
}

TEST_CASE("the master volume counts for the echoes")
{
    Song song = shortNoteWithEchoes();
    song.masterVolume = Volume{0};
    const auto sound = soundOf(song, 6 * step);
    CHECK(std::ranges::all_of(sound, [](float sample) { return sample == 0.0f; }));
}

TEST_CASE("a stop lets the echoes ring out")
{
    const Song song = shortNoteWithEchoes();
    Playing playing(song);
    playing.playUpToFirstEcho(song);
    playing.player.stop();
    playing.record(3 * step);
    CHECK_FALSE(playing.player.isSilent());
    CHECK(playing.loudestIn(2 * step) > 0.02f); // The second echo.
    for (int seconds = 0; seconds < 20 && !playing.player.isSilent(); ++seconds)
        playing.record(48000);
    CHECK(playing.player.isSilent());
}

TEST_CASE("a jump, MUTE and Off leave the echoes alone that still ring")
{
    Song song = shortNoteWithEchoes();
    song.patterns.push_back({.id = PatternId{5}});
    song.order.push_back(Column::with(PatternId{5}));
    Playing playing(song);
    playing.playUpToFirstEcho(song);
    SUBCASE("a jump") { playing.player.jumpToPlace(1); }
    SUBCASE("MUTE")
    {
        song.tracks[0].mute = true;
        playing.change(song);
    }
    SUBCASE("Off")
    {
        std::get<Delay>(song.effects[0]).isOn = false;
        playing.change(song);
    }
    playing.record(3 * step);
    CHECK(playing.loudestIn(2 * step) > 0.02f);
}

TEST_CASE("the next round of a loop or of the whole song leaves the echoes alone")
{
    Song song = shortNoteWithEchoes();
    slotIn(song, 0, {0, 0}) = Empty{};
    slotIn(song, 0, {0, 4}) = Note{};
    slotIn(song, 0, {0, 6}) = PatternBreak{}; // So a round has six steps.
    PlayOptions options;
    SUBCASE("a loop") { options.loopPattern = true; }
    SUBCASE("the whole song") {}
    SUBCASE("the whole song, with automation")
    {
        song.patterns[0].automation[{0, 2}].changes = {{"master.volume", 60.0}};
    }
    Playing playing(song);
    playing.player.setOptions(options);
    playing.player.play(startOfSong(song));
    playing.record(7 * step);
    CHECK(playing.loudestIn(3 * step) > 0.02f); // The echo of the first note, before the second one begins.
}

TEST_CASE("automation of the volumes counts for the echoes, and leaves the sends as they are")
{
    const Song song = shortNoteWithEchoes();
    Song automated = song;
    AutomationNote& change = automated.patterns[0].automation[{0, 0}];
    SUBCASE("of another track")
    {
        change.changes = {{"track.2.volume", 10.0}};
        CHECK(soundOf(automated, 10 * step) == soundOf(song, 10 * step));
    }
    SUBCASE("of this track")
    {
        change.changes = {{"track.1.volume", 0.0}};
        const auto sound = soundOf(automated, 10 * step);
        CHECK(std::ranges::all_of(sound, [](float sample) { return sample == 0.0f; }));
    }
}

TEST_CASE("blocks of any size give the same effects while automation changes and slides them and what goes into them")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = Reverb{.length = ReverbLength{700}, .gapSync = true, .volume = Volume{100}};
    slotIn(song, 0, {0, 5}) = Note{};
    auto& automation = song.patterns[0].automation;
    automation[{0, 1}].changes = {{"track.1.volume", 100.0}};
    automation[{0, 6}] = {.changes = {{"track.1.volume", 10.0}, {"master.volume", 90.0}}, .glide = true};
    automation[{1, 5}].changes = {{"track.1.send_1", 30.0}};
    automation[{1, 9}] = {.changes = {{"track.1.send_1", 95.0}}, .glide = true};
    song.effects[1] = Delay{.left = EchoSteps{1}};
    song.effects[2] = TrackFilter{};
    song.effects[3] = Compressor{.threshold = CompressorThreshold{-30}};
    song.effects[4] = Pumper{.sync = false};
    song.effects[5] = Pumper{};
    song.effects[6] = TubeDrive{.drive = TubeDriveAmount{10}};
    song.effects[7] = Gate{};
    song.masterEffects[0] = Fuzz{.drive = FuzzDrive{10}};
    song.masterEffects[1] = Tremolo{.sync = false};
    song.masterEffects[2] = Tremolo{};
    std::fill_n(song.tracks[0].sends.begin() + 1, 7, Volume{50});
    automation[{2, 2}].changes = {{"effect.1.reverb.length_ms", 3000.0}, {"effect.2.delay.left", 2.0}};
    automation[{2, 8}] = {.changes = {{"effect.1.reverb.length_ms", 200.0}, {"effect.1.reverb.low_cut", 900.0},
                                      {"effect.1.reverb.gap_steps", 0.2}, {"effect.1.reverb.volume", 60.0},
                                      {"effect.2.delay.repeats", 90.0}, {"effect.2.delay.high_cut", 700.0},
                                      {"effect.3.filter.cutoff", 9000.0}, {"effect.3.filter.resonance", 70.0},
                                      {"effect.4.compressor.threshold", -12.0}, {"effect.4.compressor.ratio", 12.5},
                                      {"effect.4.compressor.attack_ms", 40.0}, {"effect.4.compressor.gain", 9.5},
                                      {"effect.4.compressor.release_ms", 900.0}, {"effect.5.pumper.speed_hz", 9.5},
                                      {"effect.5.pumper.depth", 100.0}, {"effect.5.pumper.attack", 40.0},
                                      {"effect.5.pumper.shape", 90.0}, {"effect.6.pumper.speed_steps", 1.0 / 3},
                                      {"effect.6.pumper.hold", 30.0}, {"effect.6.pumper.release", 20.0},
                                      {"effect.6.pumper.shift", -40.0}, {"effect.7.tube_drive.drive", 90.0},
                                      {"effect.7.tube_drive.tone", 20.0}, {"effect.7.tube_drive.volume", -4.5},
                                      {"effect.8.gate.threshold", -40.0}, {"effect.8.gate.attack_ms", 40.0},
                                      {"effect.8.gate.hold_ms", 300.0}, {"effect.8.gate.release_ms", 900.0},
                                      {"master.effect.1.fuzz.drive", 95.0}, {"master.effect.1.fuzz.fuzz", 80.0},
                                      {"master.effect.1.fuzz.tone", 20.0}, {"master.effect.1.fuzz.volume", 3.5},
                                      {"master.effect.2.tremolo.speed_hz", 13.5},
                                      {"master.effect.2.tremolo.depth", 100.0},
                                      {"master.effect.2.tremolo.shape", 90.0},
                                      {"master.effect.3.tremolo.speed_steps", 0.75},
                                      {"master.effect.3.tremolo.stereo", 100.0}},
                          .glide = true};
    SUBCASE("with a tube drive") {}
    SUBCASE("with an amp in its place")
    {
        song.effects[6] = Amp{.gain = AmpGain{10}};
        ControlChanges& slid = automation[{2, 8}].changes;
        for (const auto* setting : {"drive", "tone", "volume"})
            slid.erase(std::string("effect.7.tube_drive.") + setting);
        slid.insert({{"effect.7.amp.model", "metal"}, {"effect.7.amp.gain", 90.0}, {"effect.7.amp.bass", 10.0},
            {"effect.7.amp.mid", 90.0}, {"effect.7.amp.sweet_spot", 3000.0}, {"effect.7.amp.treble", 70.0},
            {"effect.7.amp.volume", -3.5}});
    }
    const std::vector<float> whole = soundOf(song, 12 * step);
    CHECK(whole != soundOf(shortNoteWithEchoes(), 12 * step));
    for (const int block : {77, 512, 5000}) {
        Playing playing(song);
        playing.player.play(startOfSong(song));
        std::vector<float> all;
        while (all.size() < whole.size()) {
            const auto left = static_cast<int>(whole.size() - all.size());
            const std::vector<float> next = playing.record(std::min(block, left));
            all.insert(all.end(), next.begin(), next.end());
        }
        CHECK(all == whole);
    }
}

TEST_CASE("Sync chooses which Gap of a reverb counts, and that one is as the last note left it")
{
    const auto soundWith = [](const std::map<int, ControlChanges>& notes) {
        Song song = shortNoteWithEchoes();
        song.effects[0] = Reverb{};
        for (const int again : {5, 9})
            slotIn(song, 0, {0, again}) = Note{};
        for (const auto& [at, changes] : notes)
            song.patterns[0].automation[{0, at}].changes = changes;
        return soundOf(song, 14 * step);
    };
    const std::pair<const std::string, ControlValue> inSteps{"effect.1.reverb.gap_steps", 1.5},
        inTime{"effect.1.reverb.gap_ms", 200.0}, on{"effect.1.reverb.gap_sync", std::string("on")},
        off{"effect.1.reverb.gap_sync", std::string("off")};
    CHECK(soundWith({{0, {inSteps}}}) == soundWith({}));
    CHECK(soundWith({{0, {on, inTime}}}) == soundWith({{0, {on}}}));

    CHECK(soundWith({{0, {inSteps}}, {4, {on}}}) == soundWith({{4, {on, inSteps}}}));
    CHECK(soundWith({{0, {inSteps}}, {4, {on}}}) != soundWith({{4, {on}}}));
    CHECK(soundWith({{0, {on, inTime}}, {8, {off}}}) == soundWith({{0, {on}}, {8, {off, inTime}}}));
    CHECK(soundWith({{0, {on, inTime}}, {8, {off}}}) != soundWith({{0, {on}}, {8, {off}}}));
}

TEST_CASE("when a slide moves a track or its send, the echo gets quieter or louder just as evenly, and on time")
{
    constexpr int echo = 4; // How many steps it comes after the note.
    int slideEnd = 20; // The slide begins with the song.
    Song still = makeNewSong();
    slotIn(still, 0, {0, 0}) = Note{.velocity = Velocity{40}};
    still.effects[0] =
        Delay{.left = EchoSteps{echo}, .right = EchoSteps{echo}, .repeats = Repeats{0}, .volume = Volume{100}};
    still.tracks[0].volume = Volume{8};
    still.tracks[0].sends[0] = Volume{8};
    std::string control;
    double last = 2;
    SUBCASE("the track, down") { control = "track.1.volume"; }
    SUBCASE("its send, down") { control = "track.1.send_1"; }
    SUBCASE("its send, up in a short time")
    {
        control = "track.1.send_1";
        slideEnd = 2;
        last = 98;
    }
    const int end = slideEnd + echo + 2;
    Song sliding = still;
    sliding.patterns[0].automation[{0, slideEnd}] = {.changes = {{control, last}}, .glide = true};

    const auto echoOf = [end](Song song) {
        std::vector<float> sound = soundOf(song, end * step);
        song.effects[0] = NoEffect{};
        std::ranges::transform(sound, soundOf(song, end * step), sound.begin(), std::minus{});
        return sound;
    };
    // Both play the same note. So the loudness of the echo tells where the fader stood when the echo went in.
    constexpr int part = step / 4;
    const auto loudness = [](const std::vector<float>& of, int from) {
        return std::accumulate(of.begin() + from, of.begin() + from + part, 0.0,
            [](double sum, float sample) { return sum + std::abs(double{sample}); });
    };
    const std::vector<float> constant = echoOf(still);
    const std::vector<float> sound = echoOf(sliding);
    for (int from = echo * step + part; from < end * step; from += part) {
        CAPTURE(from);
        REQUIRE(loudness(constant, from) > 0);
        const double share = std::min(1.0, (from + part / 2.0 - echo * step) / (slideEnd * step));
        const double heard = 8 * loudness(sound, from) / loudness(constant, from);
        CHECK(std::abs(heard - std::lerp(8.0, last, share)) < 0.017 * std::abs(last - 8));
    }
}

TEST_CASE("a setting of an effect slides evenly for the ear, and is on time all the way")
{
    constexpr int slideEnd = 8;
    Song song = makeNewSong();
    slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{48}};
    song.tracks[0].sends[0] = Volume{100};
    std::string control;
    std::function<Song(double)> stillAt; // With the value that the slide has after this share of its way.
    const auto still = [&song](Effect effect) {
        Song changed = song;
        changed.effects[0] = effect;
        return changed;
    };
    double last = 100;
    int stepsLater = 0; // That it is heard.
    const auto percent = [](double share) { return static_cast<int>(std::lround(100 * share)); };
    SUBCASE("Cutoff goes in octaves")
    {
        control = "effect.1.filter.cutoff";
        last = 12800;
        stillAt = [&](double share) {
            const auto cutoff = Cutoff::clamped(static_cast<int>(std::lround(200 * std::pow(64, share))));
            return still(TrackFilter{.cutoff = cutoff, .resonance = Resonance{40}});
        };
    }
    SUBCASE("the frequency of a band of an EQ, in octaves too")
    {
        control = "effect.1.eq.band.2.frequency";
        last = 12800;
        stillAt = [&](double share) {
            Eq eq;
            eq.bands[1] = {.frequency = EqFrequency{static_cast<int>(std::lround(200 * std::pow(64, share)))},
                .gain = EqGain{EqGain::highest}};
            return still(eq);
        };
    }
    SUBCASE("Resonance")
    {
        control = "effect.1.filter.resonance";
        stillAt = [&](double share) { return still(TrackFilter{.resonance = Resonance{percent(share)}}); };
    }
    SUBCASE("the volume of a delay")
    {
        control = "effect.1.delay.volume";
        stillAt = [&](double share) {
            return still(Delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .volume = Volume{percent(share)}});
        };
    }
    SUBCASE("High cut of a delay, in octaves too")
    {
        control = "effect.1.delay.high_cut";
        last = 12800;
        stepsLater = 1; // It makes darker what goes in.
        stillAt = [&](double share) {
            const auto highCut = HighCut::clamped(static_cast<int>(std::lround(200 * std::pow(64, share))));
            return still(Delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}, .highCut = highCut});
        };
    }
    SUBCASE("Depth of a pumper, in one long duck")
    {
        control = "effect.1.pumper.depth";
        stillAt = [&](double share) {
            return still(Pumper{.steps = PumperSteps{16}, .depth = PumperDepth{percent(share)}});
        };
    }
    SUBCASE("the volume of a reverb")
    {
        control = "effect.1.reverb.volume";
        stillAt = [&](double share) { return still(Reverb{.volume = Volume{percent(share)}}); };
    }
    Song sliding = stillAt(0);
    sliding.patterns[0].automation[{0, slideEnd}] = {.changes = {{control, last}}, .glide = true};
    const std::vector<float> sound = soundOf(sliding, slideEnd * step);

    // One hundredth of the way is 10 ms, so the still sound that is nearest tells the time.
    constexpr int window = 734; // Two waves of the note.
    const int late = SongPlayer(sampleRate).delayFrames(); // All sound is.
    for (const double share : {0.3, 0.7}) {
        CAPTURE(share);
        const int from = static_cast<int>((share * slideEnd + stepsLater) * step) + late - window / 2;
        const auto distance = [&](int hundredths) {
            const std::vector<float> other = soundOf(stillAt(share + hundredths / 100.0), from + window);
            return std::transform_reduce(other.begin() + from, other.end(), sound.begin() + from, 0.0, std::plus{},
                [](double one, double two) { return (one - two) * (one - two); });
        };
        CHECK(std::ranges::min({-2, -1, 0, 1, 2}, {}, distance) == 0);
    }
}

/// A long note on track 1 that goes through a filter, as far as automation says.
Song longNoteThroughFilter()
{
    Song song = makeNewSong();
    slotIn(song, 0, {0, 0}) = Note{};
    song.effects[0] = TrackFilter{.cutoff = Cutoff{300}};
    song.tracks[0].sends[0] = Volume{0};
    return song;
}

/// `glide` says whether the control slides there.
void sendOnStep(Song& song, int at, double amount, bool glide = false)
{
    song.patterns[0].automation[{0, at}] = {.changes = {{"track.1.send_1", amount}}, .glide = glide};
}

TEST_CASE("only on the way of a slide is a send quick, and what jumps there takes as long as without the slide")
{
    Song still = longNoteThroughFilter();
    // Adds a slide from 100 to 100, wherever the send comes from.
    std::function<void(Song&)> changeNothing = [](Song& song) { sendOnStep(song, 12, 100, true); };
    std::function<void(SongPlayer&)> meanwhile = [](SongPlayer&) {};
    PlayOptions options;
    SUBCASE("after a note without Glide on the step where it begins") { sendOnStep(still, 4, 100); }
    SUBCASE("after another slide")
    {
        sendOnStep(still, 4, 0);
        sendOnStep(still, 5, 100, true);
    }
    SUBCASE("in a pattern that comes round")
    {
        sendOnStep(still, 0, 100);
        sendOnStep(still, 20, 0);
        options.loopPattern = true;
    }
    SUBCASE("in a pattern that comes round on the way to a later one")
    {
        still.patterns.push_back({.id = PatternId{2}});
        still.order.push_back(Column::with(PatternId{2}));
        still.patterns.back().automation[{0, 16}] = {.changes = {{"track.1.send_1", 100.0}}, .glide = true};
        still.patterns[0].automation[{1, 0}].changes = {{"track.1.send_1", 100.0}};
        sendOnStep(still, 0, 0); // It does nothing, because the one on the next track counts.
        sendOnStep(still, 20, 0);
        options.loopPattern = true;
        changeNothing = [](Song& song) { song.patterns[0].automation.erase(SlotPosition{0, 0}); };
    }
    SUBCASE("in a song that starts over")
    {
        still.tracks[0].sends[0] = Volume{100};
        sendOnStep(still, 20, 0);
    }
    SUBCASE("after another Play while it sounds")
    {
        sendOnStep(still, 0, 100);
        sendOnStep(still, 20, 0);
        meanwhile = [](SongPlayer& player) { player.play({0, 0}); };
    }
    Song sliding = still;
    changeNothing(sliding);
    const auto heard = [&](const Song& song) {
        Playing playing(song, options);
        playing.player.play(startOfSong(song));
        std::vector<float> sound = playing.record(22 * step + 700);
        meanwhile(playing.player);
        const std::vector<float> rest = playing.record(20 * step);
        sound.insert(sound.end(), rest.begin(), rest.end());
        return sound;
    };
    const std::vector<float> expected = heard(still);
    CHECK(loudest(std::span(expected).last(step)) > 0);
    CHECK((heard(sliding) == expected));
}

/// How much of the filter a sound has in the 64 samples from there on, from 0 to 1. The other two are the same sound
/// without the filter and with all of it.
double shareOfFilter(
    std::span<const float> sound, std::span<const float> dry, std::span<const float> filtered, int from)
{
    double product = 0, square = 0;
    for (auto frame = static_cast<std::size_t>(from); frame < static_cast<std::size_t>(from) + 64; ++frame) {
        const double all = filtered[frame] - dry[frame];
        product += (sound[frame] - dry[frame]) * all;
        square += all * all;
    }
    return product / square;
}

TEST_CASE("a send that has left its slide takes 20 ms to the note where that ends, or it would click")
{
    Song song = longNoteThroughFilter();
    sendOnStep(song, 4, 100);
    sendOnStep(song, 12, 0, true);
    Song later = song;
    double before = 0.5;
    SUBCASE("a hand has moved it far away")
    {
        later.tracks[0].sends[0] = Volume{100};
        before = 1;
    }
    SUBCASE("Glide was switched off at the note") { sendOnStep(later, 12, 0); }
    SUBCASE("another song has come, with a note without Glide in the same slot")
    {
        later.identity = Identity();
        slotIn(later, 0, {0, 10}) = Note{}; // What still sounds from before keeps the filter of its own song.
        later.tracks[0].sends[0] = Volume{100};
        sendOnStep(later, 12, 0);
        before = 1;
    }
    const auto heard = [](const Song& first, const Song& second) {
        Playing playing(first);
        playing.player.play(startOfSong(first));
        std::vector<float> sound = playing.record(8 * step);
        playing.change(second);
        const std::vector<float> rest = playing.record(6 * step);
        sound.insert(sound.end(), rest.begin(), rest.end());
        return sound;
    };
    const auto withSend = [&](int amount) {
        std::array<Song, 2> songs{withoutAutomation(song), withoutAutomation(later)};
        for (Song& each : songs)
            each.tracks[0].sends[0] = Volume{amount};
        return heard(songs[0], songs[1]);
    };
    const std::vector<float> dry = withSend(0), filtered = withSend(100), sound = heard(song, later);
    const auto shareAt = [&](int frame) { return shareOfFilter(sound, dry, filtered, frame); };
    constexpr int setsOut = 12 * step - 1056; // 22 ms before the note, to be there on its step.
    double last = shareAt(setsOut - 64);
    CHECK(last == doctest::Approx(before).epsilon(0.02));
    for (int frame = setsOut; frame < setsOut + 1200; frame += 64) {
        CAPTURE(frame);
        const double share = shareAt(frame);
        CHECK(std::abs(share - last) < 0.15 * before); // An even way of 20 ms goes about 0.07 of it in this time.
        last = share;
    }
    CHECK(std::abs(last) < 0.001);
}

TEST_CASE("a slide that Undo brings back takes 20 ms to where it is by then, or it would click")
{
    Song song = longNoteThroughFilter();
    sendOnStep(song, 4, 100);
    sendOnStep(song, 12, 0, true);
    Song without = song;
    SUBCASE("Glide was switched off for a while") { sendOnStep(without, 12, 0); }
    SUBCASE("the note was taken out for a while") { without.patterns[0].automation.erase(SlotPosition{0, 12}); }
    const auto heard = [](const Song& first, const Song& second) {
        Playing playing(first);
        playing.player.play(startOfSong(first));
        std::vector<float> sound = playing.record(6 * step);
        for (const Song* next : {&second, &first}) {
            playing.change(*next);
            const std::vector<float> rest = playing.record(2 * step);
            sound.insert(sound.end(), rest.begin(), rest.end());
        }
        return sound;
    };
    const auto withSend = [&](int amount) {
        std::array<Song, 2> songs{withoutAutomation(song), withoutAutomation(without)};
        for (Song& each : songs)
            each.tracks[0].sends[0] = Volume{amount};
        return heard(songs[0], songs[1]);
    };
    const std::vector<float> dry = withSend(0), filtered = withSend(100), sound = heard(song, without);
    const auto shareAt = [&](int frame) { return shareOfFilter(sound, dry, filtered, frame); };
    double last = shareAt(8 * step - 64);
    CHECK(last == doctest::Approx(0.75).epsilon(0.02)); // Where it was when the slide went away.
    for (int frame = 8 * step; frame < 8 * step + 1200; frame += 64) {
        CAPTURE(frame);
        const double share = shareAt(frame);
        CHECK(std::abs(share - last) < 0.04); // An even way of 20 ms goes about 0.02 in this time.
        last = share;
    }
    CHECK(last == doctest::Approx(0.475).epsilon(0.02));
}

TEST_CASE("a send slides on to its note as if nothing were when an edit elsewhere comes on the way")
{
    Song song = longNoteThroughFilter();
    sendOnStep(song, 4, 100);
    sendOnStep(song, 12, 0, true);
    const std::vector<float> expected = soundOf(song, 14 * step);
    Playing playing(song);
    playing.player.play(startOfSong(song));
    std::vector<float> sound = playing.record(12 * step - 100);
    song.tracks[5].volume = Volume{10};
    playing.change(song);
    const std::vector<float> rest = playing.record(2 * step + 100);
    sound.insert(sound.end(), rest.begin(), rest.end());
    CHECK((sound == expected));
}

TEST_CASE("a send slides on through an automation note on its way, so two short ways sound like one long one")
{
    Song one = longNoteThroughFilter();
    sendOnStep(one, 4, 0);
    sendOnStep(one, 6, 100, true);
    Song two = one;
    sendOnStep(two, 5, 50, true);
    const std::vector<float> expected = soundOf(one, 8 * step);
    std::vector<float> apart = soundOf(two, 8 * step);
    std::ranges::transform(apart, expected, apart.begin(), std::minus{});
    CHECK(loudest(apart) < 0.0001f * loudest(expected));
}

TEST_CASE("the first note has its effects as its automation note says from its first sample on, also at a later start")
{
    Song byHand = shortNoteWithEchoes();
    Song automated;
    const auto sendsByNote = [&] {
        automated = byHand;
        automated.tracks[0].sends[0] = Volume{0};
        automated.patterns[0].automation[{0, 0}].changes = {{"track.1.send_1", 100.0}};
    };
    SUBCASE("a send to a delay") { sendsByNote(); }
    SUBCASE("a send through a filter")
    {
        byHand.effects[0] = TrackFilter{.cutoff = Cutoff{300}};
        sendsByNote();
    }
    SUBCASE("a send through an EQ")
    {
        Eq eq;
        eq.bands[0].gain = EqGain{24};
        byHand.effects[0] = eq;
        sendsByNote();
    }
    SUBCASE("a send through a compressor")
    {
        byHand.effects[0] = Compressor{.threshold = CompressorThreshold{-36}};
        sendsByNote();
    }
    SUBCASE("a send through a pumper")
    {
        byHand.effects[0] = Pumper{};
        sendsByNote();
    }
    SUBCASE("the settings of a filter")
    {
        byHand.effects[0] = TrackFilter{.cutoff = Cutoff{300}, .resonance = Resonance{70}};
        automated = byHand;
        automated.effects[0] = TrackFilter{.cutoff = Cutoff{9000}, .resonance = Resonance{0}};
        automated.patterns[0].automation[{0, 0}].changes = {
            {"effect.1.filter.cutoff", 300.0}, {"effect.1.filter.resonance", 70.0}};
    }
    SUBCASE("a send through a tube drive")
    {
        byHand.effects[0] = TubeDrive{.drive = TubeDriveAmount{80}};
        sendsByNote();
    }
    SUBCASE("a send through an amp")
    {
        byHand.effects[0] = Amp{.gain = AmpGain{80}};
        sendsByNote();
    }
    SUBCASE("a send through a fuzz")
    {
        byHand.effects[0] = Fuzz{.drive = FuzzDrive{80}};
        sendsByNote();
    }
    SUBCASE("the settings of a pumper")
    {
        byHand.effects[0] = Pumper{.sync = false, .speed = PumperSpeed{65}, .depth = PumperDepth{100}};
        automated = byHand;
        automated.effects[0] = Pumper{.sync = false};
        automated.patterns[0].automation[{0, 0}].changes = {
            {"effect.1.pumper.speed_hz", 6.5}, {"effect.1.pumper.depth", 100.0}};
    }
    SUBCASE("a send through a tremolo")
    {
        byHand.effects[0] = Tremolo{};
        sendsByNote();
    }
    SUBCASE("the settings of a tremolo")
    {
        byHand.effects[0] = Tremolo{.sync = false, .speed = TremoloSpeed{65}, .shape = TremoloShape{100}};
        automated = byHand;
        automated.effects[0] = Tremolo{.sync = false};
        automated.patterns[0].automation[{0, 0}].changes = {
            {"effect.1.tremolo.speed_hz", 6.5}, {"effect.1.tremolo.shape", 100.0}};
    }
    SUBCASE("a send through a crusher")
    {
        byHand.effects[0] = Crusher{};
        sendsByNote();
    }
    SUBCASE("the settings of a crusher")
    {
        byHand.effects[0] = Crusher{.bits = CrusherBits{2}, .rate = CrusherRate{2000}, .volume = CrusherVolume{-9}};
        automated = byHand;
        automated.effects[0] = Crusher{};
        automated.patterns[0].automation[{0, 0}].changes = {
            {"effect.1.crusher.bits", 2.0}, {"effect.1.crusher.rate_hz", 2000.0}, {"effect.1.crusher.volume", -4.5}};
    }
    SUBCASE("a send through a gate")
    {
        byHand.effects[0] = Gate{.attack = GateAttack{20}};
        sendsByNote();
    }
    const std::vector<float> expected = soundOf(byHand, 10 * step);
    REQUIRE(expected != soundOf(withoutAutomation(automated), 10 * step));

    CHECK(soundOf(automated, 10 * step) == expected);

    Playing playing(automated); // With a key first, the send stands where the song has it.
    playing.player.sound(1, Note{}, 1);
    playing.record(10 * step);
    REQUIRE(playing.player.isSilent());
    playing.player.play(startOfSong(automated));
    CHECK(playing.record(10 * step) == expected);
}

TEST_CASE("in a song with automation, a jump leaves the echoes alone, and the first key after Stop ends them")
{
    Song song = shortNoteWithEchoes();
    song.patterns[0].automation[{0, 2}].changes = {{"master.volume", 60.0}};
    song.patterns.push_back({.id = PatternId{5}});
    song.order.push_back(Column::with(PatternId{5}));
    Playing playing(song);
    playing.playUpToFirstEcho(song);
    SUBCASE("a jump")
    {
        playing.player.jumpToPlace(1);
        playing.record(3 * step);
        CHECK(playing.loudestIn(2 * step) > 0.02f);
    }
    SUBCASE("a key after Stop")
    {
        playing.player.stop();
        playing.record(100);
        playing.player.sound(1, Note{}, 1);
        const auto heard = playing.record(6 * step);
        Playing fresh(song);
        fresh.player.sound(1, Note{}, 1);
        const auto wanted = fresh.record(6 * step);
        CHECK(std::equal(heard.begin() + 1000, heard.end(), wanted.begin() + 1000));
    }
}

TEST_CASE("a filter makes the tracks that go through it darker, and changes no sample of the others")
{
    Song song = shortNoteWithEchoes();
    song.effects.fill(NoEffect{});
    const std::vector<float> dry = soundOf(song, 2 * step);
    song.effects[4] = TrackFilter{.cutoff = Cutoff{50}, .resonance = Resonance{0}};
    song.tracks[1].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) == dry);
    song.tracks[0].sends[4] = Volume{100};
    CHECK(loudest(soundOf(song, 2 * step)) < 0.3f * loudest(dry));
    song.effects[4] = TrackFilter{.cutoff = Cutoff{50}, .isOn = false};
    CHECK(soundOf(song, 2 * step) == dry);
}

TEST_CASE("the echoes of a track have its filtered sound, wherever the filter stands")
{
    Song song = shortNoteWithEchoes();
    const auto firstEcho = [&] {
        const std::vector<float> sound = soundOf(song, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    const float unfiltered = firstEcho();
    song.effects[1] = TrackFilter{.cutoff = Cutoff{50}, .resonance = Resonance{0}};
    song.tracks[0].sends[1] = Volume{100};
    CHECK(firstEcho() > 0.001f);
    CHECK(firstEcho() < 0.3f * unfiltered);

    const std::vector<float> filterLast = soundOf(song, 6 * step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, 6 * step) == filterLast);
}

TEST_CASE("an EQ changes only the tracks that go through it, and with all bands at 0 dB no sample at all")
{
    Song song = shortNoteWithEchoes();
    song.effects.fill(NoEffect{});
    const std::vector<float> dry = soundOf(song, 2 * step);
    Eq quieter;
    for (EqBand& band : quieter.bands)
        band = {.frequency = EqFrequency{400}, .gain = EqGain{EqGain::lowest}, .q = EqQ{EqQ::lowest}};
    song.effects[4] = quieter;
    song.tracks[1].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) == dry);
    song.tracks[0].sends[4] = Volume{100};
    CHECK(loudest(soundOf(song, 2 * step)) < 0.5f * loudest(dry));
    quieter.isOn = false;
    song.effects[4] = quieter;
    CHECK(soundOf(song, 2 * step) == dry);
    song.effects[4] = Eq{};
    CHECK(soundOf(song, 2 * step) == dry);
}

TEST_CASE("the echoes of a track have the sound of its EQ, wherever that stands")
{
    Song song = shortNoteWithEchoes();
    const auto firstEcho = [&] {
        const std::vector<float> sound = soundOf(song, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    const float before = firstEcho();
    Eq louder;
    louder.bands[2] = {.frequency = EqFrequency{400}, .gain = EqGain{EqGain::highest}, .q = EqQ{EqQ::lowest}};
    song.effects[1] = louder;
    song.tracks[0].sends[1] = Volume{100};
    CHECK(firstEcho() > 2 * before);

    const std::vector<float> eqLast = soundOf(song, 6 * step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, 6 * step) == eqLast);
}

TEST_CASE("a compressor squashes the tracks that go through it, and changes no sample of the others")
{
    Song song = shortNoteWithEchoes();
    song.effects.fill(NoEffect{});
    const std::vector<float> dry = soundOf(song, 2 * step);
    const auto held = [](const std::vector<float>& sound) { return loudest(std::span(sound).subspan(600)); };
    Compressor strong{
        .threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}, .attack = CompressorAttack{1}};
    song.effects[4] = strong;
    song.tracks[1].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) == dry);
    song.tracks[0].sends[4] = Volume{100};
    CHECK(held(soundOf(song, 2 * step)) < 0.2f * held(dry));
    strong.isOn = false;
    song.effects[4] = strong;
    CHECK(soundOf(song, 2 * step) == dry);
    song.effects[4] = Compressor{.threshold = strong.threshold, .ratio = CompressorRatio{CompressorRatio::lowest}};
    CHECK(soundOf(song, 2 * step) == dry);
}

TEST_CASE("a track goes through a filter and a compressor in the order of their places, and before all echoes")
{
    Song song = shortNoteWithEchoes();
    const auto firstEcho = [&] {
        const std::vector<float> sound = soundOf(song, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    const float before = firstEcho();
    song.effects[1] = Compressor{.threshold = CompressorThreshold{-36}, .attack = CompressorAttack{1}};
    song.tracks[0].sends[1] = Volume{100};
    CHECK(firstEcho() < 0.5f * before);
    const std::vector<float> echoFirst = soundOf(song, 6 * step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, 6 * step) == echoFirst);

    song.effects[1] = TrackFilter{.cutoff = Cutoff{200}};
    const std::vector<float> filterLast = soundOf(song, step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, step) != filterLast);
}

TEST_CASE("a tube drive makes the tracks that go through it dirty, and changes no sample of the others")
{
    Song song = shortNoteWithEchoes();
    song.effects.fill(NoEffect{});
    const std::vector<float> dry = soundOf(song, 2 * step);
    TubeDrive dirty{.drive = TubeDriveAmount{100}};
    song.effects[4] = dirty;
    song.tracks[1].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) == dry);
    song.tracks[0].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) != dry);
    dirty.isOn = false;
    song.effects[4] = dirty;
    CHECK(soundOf(song, 2 * step) == dry);
}

TEST_CASE("no bass or lead of the app loses more than 6 dB in a tube drive or a fuzz, down to a fader at 30%")
{
    constexpr int noteFrames = 3 * step;
    constexpr int late = 96; // The limiter is 2 ms late.
    constexpr std::array pitches{48, 60, 72};
    const auto levelsOf = [&](const Song& song) { // Of each note, in decibels.
        const std::vector<float> sound = soundOf(song, late + static_cast<int>(pitches.size()) * noteFrames);
        std::array<double, pitches.size()> levels{};
        for (std::size_t note = 0; note < levels.size(); ++note) {
            const auto part = std::span(sound).subspan(late + note * noteFrames, noteFrames);
            levels[note] = 10 * std::log10(std::inner_product(part.begin(), part.end(), part.begin(), 1e-20));
        }
        return levels;
    };
    const auto isMeant = [](const std::string& name) {
        return name.find("Bass") != std::string::npos || name.find("Lead") != std::string::npos;
    };
    int count = 0;
    for (const Preset& preset : builtInPresets()) {
        if (!isMeant(preset.sound.name))
            continue;
        ++count;
        CAPTURE(preset.sound.name);
        Song song = makeNewSong();
        song.instruments = {preset.sound};
        song.effects.fill(NoEffect{});
        for (std::size_t note = 0; note < pitches.size(); ++note)
            slotIn(song, 0, {0, 3 * static_cast<int>(note)}) = Note{.pitch = Pitch{pitches[note]}};
        for (const int fader : {100, 60, 30}) {
            CAPTURE(fader);
            song.tracks[0].volume = Volume{fader};
            const auto before = levelsOf(song);
            const std::array<Effect, 4> dirty{TubeDrive{.drive = TubeDriveAmount{40}},
                TubeDrive{.drive = TubeDriveAmount{100}}, Fuzz{.drive = FuzzDrive{40}}, Fuzz{.drive = FuzzDrive{100}}};
            for (std::size_t kind = 0; kind < dirty.size(); ++kind) {
                CAPTURE(kind);
                Song driven = song;
                driven.effects[0] = dirty[kind];
                driven.tracks[0].sends[0] = Volume{100};
                const auto after = levelsOf(driven);
                for (std::size_t note = 0; note < pitches.size(); ++note) {
                    CAPTURE(pitches[note]);
                    CHECK(after[note] > before[note] - 6);
                }
            }
        }
    }
    CHECK(count >= 6);
}

TEST_CASE("a track goes through a tube drive in the order of the places, and before all echoes")
{
    Song song = shortNoteWithEchoes();
    const auto firstEcho = [&] {
        const std::vector<float> sound = soundOf(song, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    const float before = firstEcho();
    song.effects[1] = TubeDrive{.drive = TubeDriveAmount{100}, .volume = TubeDriveVolume{TubeDriveVolume::lowest}};
    song.tracks[0].sends[1] = Volume{100};
    CHECK(firstEcho() < 0.7f * before);
    const std::vector<float> echoFirst = soundOf(song, 6 * step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, 6 * step) == echoFirst);

    song.effects[1] = TrackFilter{.cutoff = Cutoff{200}};
    const std::vector<float> filterLast = soundOf(song, step);
    std::swap(song.effects[0], song.effects[1]);
    CHECK(soundOf(song, step) != filterLast);
}

TEST_CASE("an amp changes the tracks that go through it, before all echoes, and no sample of the others")
{
    Song song = shortNoteWithEchoes();
    const auto echoes = song.effects[0];
    song.effects.fill(NoEffect{});
    const std::vector<float> dry = soundOf(song, 2 * step);
    Amp amp{.gain = AmpGain{100}, .volume = AmpVolume{AmpVolume::lowest}};
    song.effects[4] = amp;
    song.tracks[1].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) == dry);
    song.tracks[0].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) != dry);
    amp.isOn = false;
    song.effects[4] = amp;
    CHECK(soundOf(song, 2 * step) == dry);

    song.effects[0] = echoes;
    const auto firstEcho = [&] {
        const std::vector<float> sound = soundOf(song, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    const float before = firstEcho();
    amp.isOn = true;
    song.effects[4] = amp;
    CHECK(firstEcho() < 0.7f * before);
}

TEST_CASE("each Play out of silence sounds the same through an amp")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = Amp{.gain = AmpGain{100}};
    Playing playing(song);
    playing.player.play(startOfSong(song));
    const std::vector<float> first = playing.record(2 * step);
    playing.player.stop();
    playing.record(4 * step);
    REQUIRE(playing.player.isSilent());
    playing.player.play(startOfSong(song));
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("each Play out of silence sounds the same through a tube drive")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = TubeDrive{.drive = TubeDriveAmount{100}};
    Playing playing(song);
    playing.player.play(startOfSong(song));
    const std::vector<float> first = playing.record(2 * step);
    playing.player.stop();
    playing.record(4 * step);
    REQUIRE(playing.player.isSilent());
    playing.player.play(startOfSong(song));
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("a fuzz changes the tracks that go through it, before all echoes, and no sample of the others")
{
    Song song = shortNoteWithEchoes();
    const Effect echoes = song.effects[0];
    song.effects.fill(NoEffect{});
    const std::vector<float> dry = soundOf(song, 2 * step);
    Fuzz fuzz{.drive = FuzzDrive{100}, .volume = FuzzVolume{FuzzVolume::highest}};
    song.effects[4] = fuzz;
    song.tracks[1].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) == dry);
    song.tracks[0].sends[4] = Volume{100};
    CHECK(soundOf(song, 2 * step) != dry);
    fuzz.isOn = false;
    song.effects[4] = fuzz;
    CHECK(soundOf(song, 2 * step) == dry);

    song.effects[0] = echoes;
    const auto firstEcho = [&] {
        const std::vector<float> sound = soundOf(song, 5 * step);
        return loudest(std::span(sound).last(step));
    };
    const float before = firstEcho();
    fuzz.isOn = true;
    song.effects[4] = fuzz;
    CHECK(firstEcho() > 2 * before);
}

TEST_CASE("each Play out of silence sounds the same through a fuzz")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = Fuzz{.drive = FuzzDrive{100}, .fuzz = FuzzAmount{100}};
    Playing playing(song);
    playing.player.play(startOfSong(song));
    const std::vector<float> first = playing.record(2 * step);
    playing.player.stop();
    playing.record(4 * step);
    REQUIRE(playing.player.isSilent());
    playing.player.play(startOfSong(song));
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("each Play out of silence sounds the same, although a compressor takes long to let go")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}};
    Playing playing(song);
    playing.player.play(startOfSong(song));
    const std::vector<float> first = playing.record(2 * step);
    playing.player.stop();
    playing.record(step);
    REQUIRE(playing.player.isSilent());
    REQUIRE_FALSE(playing.player.isAtRest());
    playing.player.play(startOfSong(song));
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("each Play out of silence sounds the same, although Duck has not let go yet")
{
    Song song = shortNoteWithEchoes();
    const Delay ducked{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}, .duck = DuckAmount{100}};
    song.effects[0] = ducked;
    SUBCASE("in the rack") {}
    SUBCASE("on Master")
    {
        song.effects[0] = NoEffect{};
        song.masterEffects[0] = ducked;
    }
    Playing playing(song);
    playing.player.makeRoomFor(song); // Or there would be no delay on Master.
    playing.player.play(startOfSong(song));
    const std::vector<float> first = playing.record(2 * step);
    playing.player.stop();
    playing.record(4 * step);
    REQUIRE(playing.player.isSilent());
    REQUIRE_FALSE(playing.player.isAtRest());
    playing.player.play(startOfSong(song));
    CHECK(playing.record(2 * step) == first);
    playing.player.stop();
    playing.record(20 * step);
    CHECK(playing.player.isAtRest());
}

TEST_CASE("Play out of silence has the faders and the settings of a compressor at once, as an export does")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}, .gain = CompressorGain{48}};
    song.tracks[0].sends[0] = Volume{40};
    Song changed = song;
    SUBCASE("the settings") { changed.effects[0] = Compressor{.threshold = CompressorThreshold{-20}}; }
    SUBCASE("the amount") { changed.tracks[0].sends[0] = Volume{80}; }
    SUBCASE("the fader") { changed.tracks[0].volume = Volume{20}; }
    SUBCASE("Master") { changed.masterVolume = Volume{20}; }
    CHECK(soundAfterChange(song, changed, 2 * step) == soundOf(changed, 2 * step));
}

TEST_CASE("Play out of silence has the faders at once, also in a song without any effect")
{
    Song song = shortNoteWithEchoes();
    song.effects.fill(NoEffect{});
    Song changed = song;
    SUBCASE("of a track") { changed.tracks[0].volume = Volume{20}; }
    SUBCASE("of Master") { changed.masterVolume = Volume{20}; }
    const std::vector<float> expected = soundOf(changed, 2 * step);
    REQUIRE(expected != soundOf(song, 2 * step));
    CHECK(soundAfterChange(song, changed, 2 * step) == expected);
}

TEST_CASE("the last note of a song that is left goes on through its effects as it would have")
{
    Song song = shortNoteWithEchoes();
    song.masterVolume = Volume{20};
    SUBCASE("a compressor")
    {
        song.instruments[0].controls = {{"release", 2000.0}};
        song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}};
    }
    SUBCASE("a gate")
    {
        song.instruments[0].controls = {{"release", 1000.0}};
        song.effects[0] = Gate{};
    }
    SUBCASE("a tremolo")
    {
        song.instruments[0].controls = {{"release", 2000.0}};
        song.effects[0] = Tremolo{.depth = TremoloDepth{100}};
    }
    SUBCASE("a fuzz")
    {
        song.instruments[0].controls = {{"release", 1000.0}};
        song.effects[0] = Fuzz{};
    }
    SUBCASE("a crusher")
    {
        song.instruments[0].controls = {{"release", 2000.0}};
        song.effects[0] = Crusher{};
    }
    const auto lastNote = [&](bool isLeft) {
        Playing playing(song);
        playing.player.play(startOfSong(song));
        playing.record(step);
        playing.player.stop();
        if (isLeft)
            playing.change(songWithFourPatterns());
        return playing.record(4 * step);
    };
    const std::vector<float> stays = lastNote(false);
    const std::vector<float> isLeft = lastNote(true);
    REQUIRE(loudest(stays) > 0.001f);
    float difference = 0;
    for (std::size_t frame = 0; frame < stays.size(); ++frame)
        difference = std::max(difference, std::abs(stays[frame] - isLeft[frame]));
    CHECK(difference < 0.01f * loudest(stays));
}

TEST_CASE("Play from a step and another song end the echoes that still ring")
{
    const Song song = shortNoteWithEchoes();
    Playing playing(song);
    playing.playUpToFirstEcho(song);
    SUBCASE("Play from a step without a note") { playing.player.play({.place = 0, .step = 8}); }
    SUBCASE("another song")
    {
        playing.player.stop();
        Song other = shortNoteWithEchoes();
        other.masterVolume = Volume{20};
        playing.change(other);
    }
    playing.record(1000);
    CHECK(playing.loudestIn(10 * step) == 0.0f);
}

TEST_CASE("a song of today with a compressor sounds sample-for-sample identical with Bass cut and Auto Gain off")
{
    Song song = shortNoteWithEchoes();
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-24}, .ratio = CompressorRatio{8}};
    song.effects[1] = Compressor{
        .threshold = CompressorThreshold{-24}, .ratio = CompressorRatio{8}, .sidechain = CompressorSidechain{1}};
    song.tracks[0].sends[0] = Volume{100};
    song.tracks[0].sends[1] = Volume{50};
    song.masterEffects[0] = Compressor{.threshold = CompressorThreshold{-18}, .ratio = CompressorRatio{6}};

    Song explicitOff = song;
    for (Effect* each : {&explicitOff.effects[0], &explicitOff.effects[1], &explicitOff.masterEffects[0]}) {
        auto& comp = std::get<Compressor>(*each);
        comp.bassCut = std::nullopt;
        comp.autoGain = false;
    }
    const std::vector<float> a = soundOf(song, 8 * step);
    const std::vector<float> b = soundOf(explicitOff, 8 * step);
    CHECK(a == b);
    CHECK(loudest(a) > 0.01f);
}

TEST_CASE("Bass cut and Auto Gain work in FX 1-8, on four tracks, and on Master, identically from a mid-song start")
{
    const auto makeSong = [](std::optional<CompressorBassCut> bassCut, bool autoGain, int rackKind) {
        Song song = shortNoteWithEchoes();
        song.instruments[0].controls = {
            {"waveform", "sine"}, {"attack", 1.0}, {"decay", 100.0}, {"sustain", 100.0}, {"release", 10.0}};
        slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{36}}; // Low bass note (~65 Hz).
        slotIn(song, 0, {0, 4}) = Stop{};
        slotIn(song, 0, {0, 8}) = Note{.pitch = Pitch{36}};
        const Compressor comp{.threshold = CompressorThreshold{-30},
            .ratio = CompressorRatio{16},
            .attack = CompressorAttack{2},
            .release = CompressorRelease{30},
            .bassCut = bassCut,
            .autoGain = autoGain};
        song.effects[0] = NoEffect{};
        song.tracks[0].sends[0] = Volume{0};
        if (rackKind == 0) {
            song.effects[0] = comp;
            song.tracks[0].sends[0] = Volume{100};
        } else if (rackKind == 1) {
            song.trackGroups[0].effects[0] = comp;
        } else {
            song.masterEffects[0] = comp;
        }
        return song;
    };

    for (const int rackKind : {0, 1, 2}) {
        CAPTURE(rackKind);
        const Song plain = makeSong(std::nullopt, false, rackKind);
        const Song withCut = makeSong(CompressorBassCut{200}, false, rackKind);
        const Song withAuto = makeSong(std::nullopt, true, rackKind);

        const std::vector<float> sPlain = soundOf(plain, 12 * step);
        const std::vector<float> sCut = soundOf(withCut, 12 * step);
        const std::vector<float> sAuto = soundOf(withAuto, 12 * step);
        const std::size_t window = static_cast<std::size_t>(2 * step);
        // Bass cut ignores the 65 Hz note on the detector -> louder output than squashed plain.
        CHECK(loudest(std::span(sCut).subspan(window, window))
            > 1.5f * loudest(std::span(sPlain).subspan(window, window)));
        // Auto Gain adds deterministic makeup gain -> louder output than plain.
        CHECK(loudest(std::span(sAuto).subspan(window, window))
            > 2.0f * loudest(std::span(sPlain).subspan(window, window)));

        // Starting in the middle (step 8, after the silence from step 4) is sample-identical to full playback.
        for (const Song* tested : {&withCut, &withAuto}) {
            Playing fromStart(*tested);
            fromStart.player.play({0, 0});
            const std::vector<float> full = fromStart.record(12 * step);

            Playing fromMid(*tested);
            fromMid.player.play({0, 8});
            const std::vector<float> mid = fromMid.record(4 * step);

            const auto fullSlice = std::span(full).subspan(static_cast<std::size_t>(8 * step), mid.size());
            CHECK(std::ranges::equal(mid, fullSlice));
        }
    }
}
