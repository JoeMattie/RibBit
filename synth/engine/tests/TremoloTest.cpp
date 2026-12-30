// A tremolo in the song that plays: its wave goes by the place in the song, and goes on while the song stands still.

#include "synth/engine/tests/GainsInSongRig.h"

#include <algorithm>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int wave = 2 * step;
constexpr int untilRest = 9600; // 0.2 s of silence.
constexpr Tremolo deep{.depth = TremoloDepth{100}, .stereo = TremoloStereo{0}};

Sound playKey(Playing& playing, int frames)
{
    playing.player.sound(0, Note{});
    return playing.record(frames);
}

} // namespace

TEST_CASE("the notes of a track are loud on every second step, and away between")
{
    const auto gains = gainsOf(notesThrough(deep), playsFor(pattern + step));
    for (int start = 0; start < pattern; start += wave) {
        CAPTURE(start);
        CHECK(at(gains, start + 200) > 0.99f);
        CHECK(at(gains, start + wave / 4) == doctest::Approx(0.5).epsilon(0.02));
        CHECK(at(gains, start + wave / 2 + 200) < 0.01f);
        CHECK(at(gains, start + 3 * wave / 4) == doctest::Approx(0.5).epsilon(0.02));
    }
}

TEST_CASE("the song keeps every sample while a tremolo is off, no track goes through it or its Depth is 0%")
{
    Song song = notesThrough(deep);
    song.tempo = Tempo{133};
    song.shuffle = Shuffle{40};
    song.instruments[0].controls["lfo_target"] = std::string("cutoff");
    song.instruments[0].controls["lfo_amount"] = 60.0;
    Song dry = song;
    dry.effects.fill(NoEffect{});
    const Sound expected = soundOf(dry, pattern);
    REQUIRE(soundOf(song, pattern) != expected);
    SUBCASE("off") { song.effects[1] = Tremolo{.depth = TremoloDepth{100}, .isOn = false}; }
    SUBCASE("no track") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    SUBCASE("no depth") { song.effects[1] = Tremolo{.depth = TremoloDepth{0}}; }
    CHECK(soundOf(song, pattern) == expected);
}

TEST_CASE("a song with a tremolo sounds the same in blocks of any size, also after Stop")
{
    for (const bool sync : {true, false}) {
        CAPTURE(sync);
        Song song = notesThrough(Tremolo{.sync = sync,
            .steps = TremoloSteps{3},
            .speed = TremoloSpeed{47},
            .depth = TremoloDepth{90},
            .shape = TremoloShape{70}});
        song.tempo = Tempo{97};
        song.shuffle = Shuffle{37};
        const auto play = [&](int mostFrames) {
            Playing playing(song);
            playing.play();
            Sound sound = playing.record(20 * step + 1234, mostFrames);
            playing.player.stop();
            playing.player.sound(0, Note{});
            const Sound key = playing.record(4 * step, mostFrames);
            sound.insert(sound.end(), key.begin(), key.end());
            return sound;
        };
        const Sound sound = play(512);
        for (const int mostFrames : {64, 777, pattern})
            CHECK(play(mostFrames) == sound);
    }
}

TEST_CASE("a tremolo that goes just before the end of a pattern sounds the same in blocks of any size")
{
    bool isOnMaster = false;
    const auto soundAfter = [&isOnMaster](const Effect& change, int mostFrames) {
        Song song = notesThrough(NoEffect{});
        song.shuffle = Shuffle{60};
        slotIn(song, 0, {0, 4}) = PatternBreak{}; // The second wave ends early.
        Effect& place = isOnMaster ? song.masterEffects[1] : song.effects[1];
        place = Tremolo{.steps = TremoloSteps{3}, .depth = TremoloDepth{100}, .shape = TremoloShape{100}};
        Playing playing(song);
        playing.play();
        playing.record(4 * step - 300, mostFrames);
        place = change;
        playing.change(song);
        return playing.record(step, mostFrames);
    };
    Effect change = NoEffect{};
    SUBCASE("taken out") {}
    SUBCASE("switched off") { change = Tremolo{.depth = deep.depth, .isOn = false}; }
    SUBCASE("taken out of Master") { isOnMaster = true; }
    const Sound sound = soundAfter(change, 512);
    CHECK(soundAfter(change, 64) == sound);
    CHECK(soundAfter(change, 1) == sound);
}

TEST_CASE("a key sways while the song stands still, and one after a silence is loud at once")
{
    const auto key = [](Playing& playing) { return playKey(playing, 2 * wave); };
    const auto isWave = [](const std::vector<float>& gains) {
        for (const int start : {0, wave}) {
            CHECK(at(gains, start + 200) > 0.99f);
            CHECK(at(gains, start + wave / 2 + 200) < 0.01f);
        }
    };
    const Song song = notesThrough(deep);
    isWave(gainsOf(song, key));
    isWave(gainsOf(song, [&](Playing& playing) {
        playing.play();
        playing.record(step); // The wave is at its quietest then.
        playing.player.stop();
        playing.record(untilRest + step);
        return key(playing);
    }));
}

TEST_CASE("each Play out of silence sounds the same with a tremolo, wherever its wave has stopped")
{
    Song song = notesThrough(deep);
    SUBCASE("a track goes through it") {}
    SUBCASE("it is on Master")
    {
        song.effects.fill(NoEffect{});
        song.masterEffects[1] = deep;
    }
    Playing playing(song);
    playing.play();
    const Sound first = playing.record(2 * step);
    playing.record(step + 2000);
    playing.player.stop();
    playing.record(step / 2);
    REQUIRE(playing.player.isSilent());
    CHECK_FALSE(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
    playing.player.stop();
    playing.record(3 * step);
    CHECK(playing.player.isAtRest());
}

TEST_CASE("with Steps on, a 12-step rhythm continues across patterns and automation switches Steps on the step")
{
    Tremolo stepped{};
    stepped.useSteps = true;
    stepped.steps = TremoloSteps{1};
    stepped.depth = TremoloDepth{100};
    stepped.shape = TremoloShape{100};
    stepped.stereo = TremoloStereo{0};
    stepped.patternLength = TremoloPatternLength::of12;
    stepped.stepLevels.fill(TremoloStepLevel{0});
    stepped.stepLevels[0] = TremoloStepLevel{100};
    stepped.stepLevels[8] = TremoloStepLevel{100}; // Step 32 % 12 == 8: loud on Pattern 2 step 0.

    Song song = notesThrough(stepped);
    song.order.push_back(Column::with(song.patterns[0].id, 0)); // Two 32-step patterns with distinct column identities.
    const auto gains = gainsOf(song, playsFor(2 * pattern));
    CHECK(at(gains, 0 * step + step / 2) > 0.99f);
    CHECK(at(gains, 1 * step + step / 2) < 0.01f);
    CHECK(at(gains, 12 * step + step / 2) > 0.99f);
    CHECK(at(gains, 32 * step + step / 2) > 0.99f); // Polyrhythm continues seamlessly at pattern 2.
    CHECK(at(gains, 33 * step + step / 2) < 0.01f);

    // Automation switches Steps on at step 8 and back off at step 16.
    Tremolo waveMode = stepped;
    waveMode.useSteps = false;
    Song automated = notesThrough(waveMode);
    automated.patterns[0].automation[{1, 8}].changes = {{"effect.2.tremolo.steps", std::string("on")}};
    automated.patterns[0].automation[{1, 16}].changes = {{"effect.2.tremolo.steps", std::string("off")}};
    const Sound autoSound = soundOf(automated, 24 * step);
    const Sound alwaysWave = soundOf(notesThrough(waveMode), 24 * step);
    const Sound alwaysStepped = soundOf(notesThrough(stepped), 24 * step);
    CHECK(std::vector<float>(autoSound.begin(), autoSound.begin() + 6 * step)
        == std::vector<float>(alwaysWave.begin(), alwaysWave.begin() + 6 * step));
    CHECK(std::vector<float>(autoSound.begin() + 9 * step, autoSound.begin() + 14 * step)
        == std::vector<float>(alwaysStepped.begin() + 9 * step, alwaysStepped.begin() + 14 * step));
    CHECK(std::vector<float>(autoSound.begin() + 17 * step, autoSound.begin() + 22 * step)
        == std::vector<float>(alwaysWave.begin() + 17 * step, alwaysWave.begin() + 22 * step));
}
