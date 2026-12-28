// A pumper in the song that plays: it goes by the place in the song, however the song comes there.

#include "synth/engine/SongPlayer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Sound = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.
constexpr int beat = 4 * step;
constexpr int pattern = stepCount * step;
constexpr Pumper deep{.depth = PumperDepth{100}};

/// Track 1 has the same steady note on every step, and goes through this effect.
Song notesThrough(const Effect& effect)
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"waveform", std::string("square")}, {"attack", 1.0}, {"sustain", 100.0},
        {"release", 10.0}};
    for (int each = 0; each < stepCount; ++each)
        slotIn(song, 0, {0, each}) = Note{};
    song.effects.fill(NoEffect{});
    song.effects[1] = effect;
    song.tracks[0].sends[1] = Volume{100};
    return song;
}

class Playing {
public:
    explicit Playing(Song songToPlay, PlayOptions options = {})
        : song(std::move(songToPlay)), player(sampleRate, options)
    {
        change(song);
    }

    void change(const Song& changed)
    {
        song = changed;
        playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(changed));
    }

    void play() { player.play(startOfSong(song)); }

    Sound record(int frames, int mostFrames = 512)
    {
        Sound left(static_cast<std::size_t>(frames));
        Sound right(left.size());
        const StereoBlock all{left, right};
        const std::size_t before = allocationsOnThisThread();
        for (int done = 0; done < frames; done += mostFrames)
            player.render(*playable, all.part(done, std::min(mostFrames, frames - done)));
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    Song song;
    SongPlayer player;

private:
    std::unique_ptr<PlayableSong> playable;
};

Sound soundOf(const Song& song, int frames, int mostFrames = 512)
{
    Playing playing(song);
    playing.play();
    return playing.record(frames, mostFrames);
}

using Course = std::function<Sound(Playing&)>;

/// What the pumper leaves of each sample when a song goes like this. For that, the song plays with it and without.
/// Where the note itself is too quiet to tell, it is that of the sample before. The delay of the limiter is left out.
std::vector<float> gainsOf(const Song& song, const Course& course, PlayOptions options = {})
{
    Song dry = song;
    dry.effects.fill(NoEffect{});
    Playing playing(song, options), playingDry(dry, options);
    const Sound sound = course(playing);
    const Sound drySound = course(playingDry);
    REQUIRE(sound.size() == drySound.size());
    std::vector<float> gains;
    float gain = 1;
    for (std::size_t frame = static_cast<std::size_t>(playing.player.delayFrames()); frame < sound.size(); ++frame) {
        if (std::abs(drySound[frame]) > 0.02f)
            gain = sound[frame] / drySound[frame];
        gains.push_back(gain);
    }
    return gains;
}

Course playsFor(int frames)
{
    return [=](Playing& playing) {
        playing.play();
        return playing.record(frames);
    };
}

float at(const std::vector<float>& gains, int frame)
{
    return gains.at(static_cast<std::size_t>(frame));
}

/// How far two stretches of gains are apart at most.
float furthestApart(const std::vector<float>& one, int from, const std::vector<float>& other, int fromOther, int count)
{
    float furthest = 0;
    for (int frame = 0; frame < count; ++frame)
        furthest = std::max(furthest, std::abs(at(one, from + frame) - at(other, fromOther + frame)));
    return furthest;
}

/// After a jump, the gain moves there within 4 ms, and the new note takes a moment to be loud enough.
constexpr int untilItIsThere = 400;

} // namespace

TEST_CASE("the notes of a track are away on every beat and whole again before the next one")
{
    const auto gains = gainsOf(notesThrough(deep), playsFor(pattern + step));
    for (int start = 0; start < pattern; start += beat) {
        CAPTURE(start);
        CHECK(at(gains, start + 200) < 0.01f);
        CHECK(at(gains, start + 7200) == doctest::Approx(0.5).epsilon(0.02));
        CHECK(at(gains, start + 15000) == 1);
        CHECK(at(gains, start + beat - 600) == 1);
    }
}

TEST_CASE("the song keeps every sample while a pumper is off, no track goes through it or its Depth is 0%")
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
    SUBCASE("off") { song.effects[1] = Pumper{.depth = PumperDepth{100}, .isOn = false}; }
    SUBCASE("no track") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    SUBCASE("no depth") { song.effects[1] = Pumper{.depth = PumperDepth{0}}; }
    CHECK(soundOf(song, pattern) == expected);
}

TEST_CASE("a song with a pumper sounds the same in blocks of any size")
{
    for (const bool sync : {true, false}) {
        CAPTURE(sync);
        Song song = notesThrough(Pumper{.sync = sync,
            .steps = PumperSteps{3},
            .speed = PumperSpeed{47},
            .attack = PumperAttack{30},
            .hold = PumperHold{10},
            .release = PumperRelease{100},
            .shape = PumperShape{20},
            .shift = PumperShift{-15}});
        song.tempo = Tempo{97};
        song.shuffle = Shuffle{37};
        const Sound sound = soundOf(song, pattern);
        CHECK(soundOf(song, pattern, 64) == sound);
        CHECK(soundOf(song, pattern, 777) == sound);
        CHECK(soundOf(song, pattern, pattern) == sound);
    }
}

TEST_CASE("a pumper that goes just before a beat sounds the same in blocks of any size")
{
    bool isOnMaster = false;
    const auto soundAfter = [&isOnMaster](const Effect& change, int mostFrames) {
        Song song = notesThrough(NoEffect{});
        Effect& place = isOnMaster ? song.masterEffects[1] : song.effects[1];
        place = deep;
        Playing playing(song);
        playing.play();
        playing.record(beat - 300, mostFrames);
        place = change;
        playing.change(song);
        return playing.record(step, mostFrames);
    };
    Effect change = NoEffect{};
    SUBCASE("taken out") {}
    SUBCASE("switched off") { change = Pumper{.depth = deep.depth, .isOn = false}; }
    SUBCASE("taken out of Master") { isOnMaster = true; }
    const Sound sound = soundAfter(change, 512);
    CHECK(soundAfter(change, 64) == sound);
    CHECK(soundAfter(change, 1) == sound);
}

TEST_CASE("each place ducks as before in the next round of a loop, after a jump and after a new Play")
{
    const Song song = notesThrough(Pumper{.steps = PumperSteps{8}, .release = PumperRelease{100}});
    const auto expected = gainsOf(song, playsFor(pattern + step));

    const auto rounds = gainsOf(song, playsFor(2 * pattern + step), {.loopPattern = true});
    CHECK(furthestApart(rounds, pattern + untilItIsThere, expected, untilItIsThere, pattern - untilItIsThere) < 0.03f);

    const auto afterJump = gainsOf(song, [](Playing& playing) {
        playing.play();
        playing.record(2 * step + 100);
        playing.player.jumpTo({0, 13});
        playing.record(step - 100); // The step ends before the jump.
        return playing.record(2 * step);
    });
    CHECK(furthestApart(afterJump, untilItIsThere, expected, 13 * step + untilItIsThere, step) < 0.03f);

    const auto afterPlay = gainsOf(song, [](Playing& playing) {
        playing.play();
        playing.record(2 * step + 100);
        playing.player.play({0, 5});
        return playing.record(2 * step);
    });
    CHECK(furthestApart(afterPlay, untilItIsThere, expected, 5 * step + untilItIsThere, step) < 0.03f);
}

TEST_CASE("a new tempo takes the ducks along with the steps")
{
    const auto gains = gainsOf(notesThrough(deep), [](Playing& playing) {
        playing.play();
        Sound sound = playing.record(beat);
        Song faster = playing.song;
        faster.tempo = Tempo{240};
        playing.change(faster);
        const Sound rest = playing.record(beat);
        sound.insert(sound.end(), rest.begin(), rest.end());
        return sound;
    });
    for (const int start : {0, beat, beat + beat / 2})
        CHECK(at(gains, start + 200) < 0.01f);
    CHECK(at(gains, beat + beat / 4) == doctest::Approx(0.926).epsilon(0.02));
}

TEST_CASE("an automation note takes a track out of the pumper and puts it back")
{
    Song song = notesThrough(deep);
    song.patterns[0].automation[{0, 4}].changes = {{"track.1.send_2", 0.0}};
    song.patterns[0].automation[{0, 8}].changes = {{"track.1.send_2", 100.0}};
    const auto gains = gainsOf(song, playsFor(pattern));
    CHECK(at(gains, 200) < 0.01f);
    CHECK(at(gains, beat + 1100) == 1);
    CHECK(at(gains, 2 * beat + 1100) < 0.1f);
    CHECK(at(gains, 3 * beat + 200) < 0.01f);
}

TEST_CASE("keys keep every sample while the song stands still, and the sound comes back after Stop")
{
    const auto playKey = [](Playing& playing) {
        playing.player.sound(0, Note{});
        return playing.record(beat);
    };
    const auto afterStop = [&](Playing& playing) {
        playing.play();
        playing.record(beat + 200);
        playing.player.stop();
        return playKey(playing);
    };
    const Song song = notesThrough(deep);
    Song dry = song;
    dry.effects.fill(NoEffect{});
    Playing playing(song), playingDry(dry);
    CHECK(playKey(playing) == playKey(playingDry));

    const auto gains = gainsOf(song, afterStop);
    CHECK(at(gains, 400) < 0.1f);
    CHECK(at(gains, 3600) == doctest::Approx(0.5).epsilon(0.05));
    CHECK(std::ranges::count(gains.begin() + 7300, gains.end(), 1.0f) == std::ssize(gains) - 7300);
}

TEST_CASE("each Play out of silence sounds the same, although a pumper is still on its way back")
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
    playing.record(2 * step + 2000); // Shortly after the second beat.
    playing.player.stop();
    playing.record(step / 2);
    REQUIRE(playing.player.isSilent());
    CHECK_FALSE(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
    playing.player.stop();
    playing.record(2 * step);
    CHECK(playing.player.isAtRest());
}
