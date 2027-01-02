// A pumper that goes by the notes of a track, in the song that plays and with keys.

#include "synth/engine/tests/GainsInSongRig.h"

#include <span>
#include <variant>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int pad = 0, kick = 5; // Tracks.

constexpr Pumper listening{.steps = PumperSteps{2}, .depth = PumperDepth{100}, .sidechain = Sidechain{kick + 1}};

/// The steady notes of track 1 go through it, and the kick stands on steps 1, 4 and 7.
Song withKick(const Pumper& pumper)
{
    Song song = notesThrough(pumper);
    for (const int at : {0, 3, 6})
        slotIn(song, 0, {kick, at}) = Note{};
    return song;
}

void takeOutPumpers(std::span<Effect> effects)
{
    for (Effect& effect : effects)
        if (std::holds_alternative<Pumper>(effect))
            effect = NoEffect{};
}

/// Where the sound begins to be another one than without the pumper, after it was the same for a while.
std::vector<int> beginningsIn(const Song& song, const Course& course, PlayOptions options = {})
{
    Song dry = song;
    takeOutPumpers(dry.effects);
    takeOutPumpers(dry.masterEffects);
    for (TrackGroupSettings& group : dry.trackGroups)
        takeOutPumpers(group.effects);
    Playing playing(song, options), playingDry(dry, options);
    const Sound sound = course(playing), drySound = course(playingDry);
    REQUIRE(sound.size() == drySound.size());
    std::vector<int> beginnings;
    int same = 1000;
    for (std::size_t frame = 0; frame < sound.size(); ++frame) {
        const bool isSame = sound[frame] == drySound[frame];
        if (!isSame && same >= 1000)
            beginnings.push_back(static_cast<int>(frame) - playing.player.delayFrames(song) - 1); // The first is whole.
        same = isSame ? same + 1 : 0;
    }
    return beginnings;
}

} // namespace

TEST_CASE("a duck begins on the sample of each note of the chosen track, also when nobody can hear that track")
{
    Song song = withKick(listening);
    song.shuffle = Shuffle{50};
    const std::vector expected{0, 3 * step + step / 4, 6 * step};
    CHECK(beginningsIn(song, playsFor(pattern)) == expected);
    SUBCASE("muted") { song.tracks[kick].mute = true; }
    SUBCASE("its fader is at 0%") { song.tracks[kick].volume = Volume{0}; }
    SUBCASE("another track is on SOLO") { song.tracks[pad].solo = true; }
    SUBCASE("its group is muted") { song.trackGroups[rowOf(kick)].mute = true; }
    SUBCASE("its sound is silent")
    {
        song.instruments.push_back(song.instruments[0]);
        song.instruments[1].controls["volume"] = 0.0;
        for (const int at : {0, 3, 6})
            slotIn(song, 0, {kick, at}) = Note{.instrument = InstrumentNumber{2}};
    }
    SUBCASE("on the strip of the pad, with a silent kick")
    {
        song.tracks[kick].mute = true;
        song.effects[1] = NoEffect{};
        song.trackGroups[0].effects[1] = listening;
    }
    SUBCASE("on Master, with a silent kick")
    {
        song.tracks[kick].mute = true;
        song.effects[1] = NoEffect{};
        song.masterEffects[1] = listening;
    }
    CHECK(beginningsIn(song, playsFor(pattern)) == expected);
}

TEST_CASE("a duck waits for a sound that comes late out of the effects before it")
{
    Song song = withKick(listening);
    song.effects[1] = NoEffect{};
    auto& strip = song.trackGroups[0].effects;
    SUBCASE("on the same strip")
    {
        strip[0] = Maximizer{};
        strip[1] = listening;
    }
    SUBCASE("on Master, after a strip and another effect of Master")
    {
        strip[0] = Maximizer{};
        song.masterEffects[0] = Maximizer{};
        song.masterEffects[1] = listening;
    }
    CHECK(beginningsIn(song, playsFor(pattern)) == std::vector{0, 3 * step, 6 * step});
}

TEST_CASE("a song in which a pumper listens to a track sounds the same in blocks of any size")
{
    for (const int percent : {-30, 0, 30}) {
        CAPTURE(percent);
        Pumper pumper = listening;
        pumper.shift = PumperShift{percent};
        Song song = withKick(pumper);
        song.tempo = Tempo{97};
        song.shuffle = Shuffle{37};
        const Sound sound = soundOf(song, pattern);
        CHECK(soundOf(song, pattern, 64) == sound);
        CHECK(soundOf(song, pattern, 777) == sound);
    }
}

TEST_CASE("with a Shift below 0%, the ducks come earlier than the notes, also after a new Play and round a loop")
{
    Pumper pumper = listening;
    pumper.shift = PumperShift{-50}; // One step.
    const Song song = withKick(pumper);
    CHECK(beginningsIn(song, playsFor(pattern + 4 * step), {.loopPattern = true})
        == std::vector{0, 2 * step, 5 * step, pattern - step, pattern + 2 * step});

    // The one of step 4 has begun when Play comes again, and it belongs to a note that never came.
    const auto playAgain = [](Playing& playing) {
        playing.play();
        playing.record(2 * step + 100);
        playing.player.stop();
        playing.record(step);
        playing.player.play({0, 3});
        return playing.record(5 * step);
    };
    CHECK(beginningsIn(song, playAgain) == std::vector{0, 2 * step});
}

TEST_CASE("keys on the chosen track start ducks while the song stands still")
{
    const auto playsKeys = [](Playing& playing) {
        playing.player.sound(pad, Note{});
        Sound sound = playing.record(step);
        playing.player.sound(kick, Note{});
        const Sound more = playing.record(2 * step);
        sound.insert(sound.end(), more.begin(), more.end());
        return sound;
    };
    CHECK(beginningsIn(withKick(listening), playsKeys) == std::vector{step});

    Playing playing(withKick(listening));
    playing.player.sound(kick, Note{});
    playing.player.letGo(kick);
    playing.record(step);
    REQUIRE(playing.player.isSilent());
    CHECK_FALSE(playing.player.isAtRest());
    playing.record(step);
    CHECK(playing.player.isAtRest());
}

TEST_CASE("each Play out of silence sounds the same, although a duck of a note goes on")
{
    Pumper late = listening;
    late.shift = PumperShift{50};
    Playing playing(withKick(late));
    playing.play();
    const Sound first = playing.record(2 * step);
    playing.record(step + 2000); // The duck of step 4 is still to come.
    playing.player.stop();
    playing.record(step / 2);
    REQUIRE(playing.player.isSilent());
    CHECK_FALSE(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("backwards, each note starts its duck when it is heard")
{
    Song song = withKick(listening);
    slotIn(song, 0, {kick, 29}) = Note{}; // It begins at the right edge of its step.
    const auto backwards = [](Playing& playing) {
        playing.player.add(SetDirection{PlayDirection::backwards});
        playing.player.play({0, stepCount - 1});
        return playing.record(6 * step);
    };
    CHECK(beginningsIn(song, backwards) == std::vector{2 * step});
}

TEST_CASE("a delayed sidechain note ducks once at its shifted sample on a shuffled step")
{
    for (const int shift : {0, -10, -50, 10}) {
        CAPTURE(shift);
        Pumper pumper = listening;
        pumper.shift = PumperShift{shift};
        Song song = notesThrough(pumper);
        song.shuffle = Shuffle{50};
        slotIn(song, 0, {kick, 3}) = Note{.offset = NoteOffset{12}};
        song.tracks[kick].mute = true;
        const int onset = 3 * step + step / 4 + 3 * step / 8;
        const int duck = onset + 2 * step * shift / 100;
        CHECK(beginningsIn(song, playsFor(7 * step)) == std::vector{duck});
        CHECK(std::ranges::equal(soundOf(song, 7 * step, 64), soundOf(song, 7 * step, 777)));
    }
}
