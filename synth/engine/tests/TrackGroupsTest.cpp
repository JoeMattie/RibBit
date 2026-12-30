// The volume, MUTE and SOLO of four tracks together, in the song that plays.

#include "synth/engine/SongPlayer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.

struct Sound {
    std::vector<float> left;
    std::array<float, trackCount> tracks{}; ///< The loudest sample of each.
};

class Playing {
public:
    explicit Playing(const Song& song) : player(sampleRate) { change(song); }

    void change(const Song& song) { playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(song)); }

    Sound record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left.size());
        const std::size_t before = allocationsOnThisThread();
        const Levels levels = player.render(*playable, {left, right});
        CHECK(allocationsOnThisThread() == before);
        return {left, levels.tracks};
    }

    SongPlayer player;

private:
    std::unique_ptr<PlayableSong> playable;
};

Sound soundOf(const Song& song, int frames)
{
    Playing playing(song);
    playing.player.play(startOfSong(song));
    return playing.record(frames);
}

float loudest(const std::vector<float>& sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

/// Short notes on tracks 1 and 2, and on track 5. Quiet enough for the limiter to do nothing.
Song songOnTwoRows()
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{48}, .velocity = Velocity{40}};
    slotIn(song, 0, {1, 1}) = Note{.pitch = Pitch{55}, .velocity = Velocity{40}};
    slotIn(song, 0, {4, 0}) = Note{.pitch = Pitch{67}, .velocity = Velocity{40}};
    slotIn(song, 0, {4, 2}) = Note{.pitch = Pitch{72}, .velocity = Velocity{40}};
    return song;
}

/// Everything that a track can go through or send to, but for a compressor. There, one track changes the others.
Song withEffects(Song song)
{
    Eq louder;
    louder.bands[2] = {.frequency = EqFrequency{400}, .gain = EqGain{12}, .q = EqQ{EqQ::lowest}};
    song.effects = {Delay{.left = EchoSteps{1}, .right = EchoSteps{2}}, Reverb{},
        TrackFilter{.cutoff = Cutoff{900}, .resonance = Resonance{60}}, louder, Pumper{}, TubeDrive{},
        Gate{.threshold = GateThreshold{-40}}, NoEffect{}};
    for (const std::size_t track : {0, 1, 4})
        for (std::size_t place = 0; place < 7; ++place)
            song.tracks[track].sends[place] = Volume{70};
    return song;
}

Song withoutRow(Song song, int row)
{
    for (TrackSlots& track : song.patterns[static_cast<std::size_t>(row)].slots)
        track.fill(Empty{});
    return song;
}

} // namespace

TEST_CASE("the volume of four tracks turns them and all that they send down alike, and leaves the others as they are")
{
    const Song song = withEffects(songOnTwoRows());
    constexpr int frames = 8 * step;
    const Sound upper = soundOf(withoutRow(song, 1), frames), lower = soundOf(withoutRow(song, 0), frames);
    REQUIRE(loudest(upper.left) > 0.01f);
    REQUIRE(loudest(lower.left) > 0.01f);
    for (const int volume : {0, 30, 100}) {
        CAPTURE(volume);
        Song changed = song;
        changed.trackGroups[0].volume = Volume{volume};
        const Sound sound = soundOf(changed, frames);
        const float share = static_cast<float>(volume) / 100;
        float furthest = 0;
        for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
            furthest = std::max(furthest, std::abs(sound.left[frame] - share * upper.left[frame] - lower.left[frame]));
        // Echoes and a reverb begin only once their input is louder than 1e-5. What else plays can start them earlier.
        CHECK(furthest < 4e-5f);
        CHECK(sound.tracks[0] == doctest::Approx(share * upper.tracks[0]));
        CHECK(sound.tracks[4] == lower.tracks[4]);
    }
}

TEST_CASE("MUTE and SOLO of four tracks sound like those buttons on each of them, with and without automation")
{
    Song song = withEffects(songOnTwoRows());
    Song each = song;
    SUBCASE("MUTE")
    {
        song.trackGroups[0].mute = true;
        for (const std::size_t track : {0, 1, 2, 3})
            each.tracks[track].mute = true;
    }
    SUBCASE("SOLO")
    {
        song.trackGroups[1].solo = true;
        for (const std::size_t track : {4, 5, 6, 7})
            each.tracks[track].solo = true;
    }
    const std::vector<float> expected = soundOf(each, 6 * step).left;
    REQUIRE(loudest(expected) > 0.01f);
    CHECK(soundOf(song, 6 * step).left == expected);

    // Any automation at all makes the player ask for the faders in another place.
    song.patterns[0].automation[{0, 0}] = {.changes = {{"track.1.solo", "off"}, {"master.volume", 100.0}}};
    CHECK(soundOf(song, 6 * step).left == expected);
}

TEST_CASE("an automation note opens a track only as far as the buttons of its four tracks let it")
{
    Song song = songOnTwoRows();
    song.tracks[0].mute = true;
    song.trackGroups[0] = {.volume = Volume{50}, .mute = true};
    song.patterns[0].automation[{0, 0}] = {.changes = {{"track.1.mute", "off"}, {"track.5.solo", "on"}}};
    Song expected = songOnTwoRows();
    expected.tracks[4].solo = true;
    CHECK(soundOf(song, 4 * step).left == soundOf(expected, 4 * step).left);

    song.trackGroups[0] = {.volume = Volume{50}, .solo = true};
    expected.trackGroups[0] = {.volume = Volume{50}, .solo = true};
    const Sound sound = soundOf(song, 4 * step);
    CHECK(sound.left == soundOf(expected, 4 * step).left);
    CHECK(sound.tracks[0] > 0.0f);
}

TEST_CASE("a compressor still hears four tracks that are turned down together, but not when they are muted")
{
    Song song = songOnTwoRows();
    song.instruments[0].controls = {{"sustain", 100.0}};
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}};
    song.tracks[0].sends[0] = song.tracks[4].sends[0] = Volume{100};
    song.tracks[0].volume = Volume{100};
    const auto lastLevels = [](const Song& changed) {
        Playing playing(changed);
        playing.player.play(startOfSong(changed));
        playing.record(step + step / 2);
        return playing.record(step / 4).tracks;
    };
    const float before = lastLevels(song)[4];
    REQUIRE(before > 0.0001f);
    song.trackGroups[0].volume = Volume{0};
    CHECK(lastLevels(song)[4] == before);
    CHECK(lastLevels(song)[0] == 0.0f);
    song.trackGroups[0].mute = true;
    CHECK(lastLevels(song)[4] > 1.3f * before);
}

TEST_CASE("what rings on of a song that is left keeps the volume of its four tracks, also in effects")
{
    Song song = songOnTwoRows();
    song.masterVolume = Volume{60};
    song.trackGroups[0].volume = Volume{30};
    SUBCASE("a filter, an EQ and tubes")
    {
        song.instruments[0].controls = {{"release", 2000.0}};
        Eq louder;
        louder.bands[2] = {.frequency = EqFrequency{130}, .gain = EqGain{30}, .q = EqQ{EqQ::highest}};
        song.effects = {TrackFilter{.cutoff = Cutoff{130}, .resonance = Resonance{90}}, louder,
            TubeDrive{.drive = TubeDriveAmount{90}}, NoEffect{}, NoEffect{}, NoEffect{}, NoEffect{}, NoEffect{}};
    }
    SUBCASE("a gate, which ends them")
    {
        song.instruments[0].controls = {{"release", 1000.0}};
        slotIn(song, 0, {0, 0}) = slotIn(song, 0, {1, 1}) = Note{}; // Loud enough to open it.
        song.effects[0] = Gate{};
    }
    SUBCASE("a fuzz")
    {
        song.instruments[0].controls = {{"release", 2000.0}};
        song.effects[0] = Fuzz{.drive = FuzzDrive{90}};
    }
    SUBCASE("a crusher")
    {
        song.instruments[0].controls = {{"release", 2000.0}};
        song.effects[0] = Crusher{};
    }
    for (const std::size_t track : {0, 1, 4})
        for (std::size_t place = 0; place < 3; ++place)
            song.tracks[track].sends[place] = Volume{100};
    const auto lastNotes = [&](bool isLeft) {
        Playing playing(song);
        playing.player.play(startOfSong(song));
        playing.record(2 * step);
        playing.player.stop();
        if (isLeft)
            playing.change(songWithFourPatterns());
        return playing.record(4 * step).left;
    };
    const std::vector<float> stays = lastNotes(false), isLeft = lastNotes(true);
    REQUIRE(loudest(stays) > 0.001f);
    float difference = 0;
    for (std::size_t frame = 0; frame < stays.size(); ++frame)
        difference = std::max(difference, std::abs(stays[frame] - isLeft[frame]));
    CHECK(difference < 0.01f * loudest(stays));
}

TEST_CASE("a compressor that lets go of what rings on makes it no louder than without the four tracks at 0")
{
    Song song = songOnTwoRows();
    song.instruments[0].controls = {{"sustain", 100.0}, {"release", 2000.0}};
    song.instruments.push_back({.name = "Silent", .controls = {{"volume", 0.0}}});
    slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{36}}; // The loud one.
    song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}};
    song.tracks[0].sends[0] = song.tracks[4].sends[0] = Volume{100};
    song.masterVolume = Volume{60};
    song.trackGroups[0].volume = Volume{0};
    song.patterns[0].automation[{0, 0}] = {.changes = {{"track.9.volume", 10.0}}}; // It holds after Stop.
    Song withoutLoudOne = song;
    slotIn(withoutLoudOne, 0, {0, 0}) = Empty{};

    enum class Then { nothing, noteByHand, otherSong };
    Then then{};
    SUBCASE("a note is tapped") { then = Then::noteByHand; }
    SUBCASE("another song is opened") { then = Then::otherSong; }
    const auto lastNote = [](const Song& played, Then what) {
        Playing playing(played);
        playing.player.play(startOfSong(played));
        playing.record(2 * step);
        playing.player.stop();
        playing.record(480);
        if (what == Then::noteByHand)
            playing.player.sound(8, Note{.instrument = InstrumentNumber{2}});
        else if (what == Then::otherSong)
            playing.change(songWithFourPatterns());
        return playing.record(4 * step).left;
    };
    const std::vector<float> stays = lastNote(song, Then::nothing), afterwards = lastNote(song, then),
                             alone = lastNote(withoutLoudOne, Then::nothing);
    REQUIRE(loudest(stays) > 0.0001f);
    REQUIRE(loudest(alone) > 1.5f * loudest(stays));

    constexpr std::size_t window = 480, soon = 240;
    const auto loudestIn = [](const std::vector<float>& sound, std::size_t from) {
        return loudest({sound.begin() + static_cast<std::ptrdiff_t>(from),
            sound.begin() + static_cast<std::ptrdiff_t>(from + window)});
    };
    for (std::size_t from = 0; from < stays.size(); from += window) {
        CAPTURE(from);
        CHECK(loudestIn(afterwards, from) > 0.98f * loudestIn(stays, from));
        CHECK(loudestIn(afterwards, from) < 1.02f * loudestIn(alone, from));
    }
    float jump = 0;
    for (std::size_t frame = 0; frame < soon; ++frame)
        jump = std::max(jump, std::abs(afterwards[frame] - stays[frame]));
    CHECK(jump < 0.05f * loudest(stays));
}

TEST_CASE("Play out of silence has the volume of four tracks at once, as an export does")
{
    const Song song = withEffects(songOnTwoRows());
    Song changed = song;
    changed.trackGroups[0].volume = Volume{20};
    Playing playing(song);
    playing.player.play(startOfSong(song));
    playing.record(step);
    playing.player.stop();
    for (int second = 0; second < 30 && !playing.player.isAtRest(); ++second)
        playing.record(8 * step);
    REQUIRE(playing.player.isAtRest());
    playing.change(changed);
    playing.player.play(startOfSong(changed));
    CHECK(playing.record(4 * step).left == soundOf(changed, 4 * step).left);
}
