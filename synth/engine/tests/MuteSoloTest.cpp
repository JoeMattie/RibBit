// What MUTE and SOLO do to the sound, from the song to the finished mix.

#include "synth/engine/LiveEngine.h"
#include "synth/engine/SongPlayer.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int framesInStep = 6000; // At 120 beats per minute.
constexpr int fadeFrames = 960;    // 20 ms.
constexpr int delay = 96;          // The limiter's 2 ms.

using Tracks = std::vector<int>;

Song withSwitches(Song song, const Tracks& muted, const Tracks& solo)
{
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[track].mute = std::ranges::count(muted, track) > 0;
        song.tracks[track].solo = std::ranges::count(solo, track) > 0;
    }
    return song;
}

/// Tracks 1 to 4 hold a note each from step 1 on. Together they stay below the ceiling of the limiter.
Song fourLongNotes()
{
    Song song = makeNewSong();
    for (int track = 0; track < 4; ++track)
        song.patterns[0].at({track, 0}) = Note{.pitch = Pitch{48 + 5 * track}};
    return song;
}

/// Track 1 has notes that start, glide, stop and ring on, and track 2 holds one note.
Song busyTrack()
{
    Song song = makeNewSong();
    song.instruments[0].controls = {{"release", 900.0}};
    Pattern& pattern = song.patterns[0];
    pattern.at({0, 0}) = Note{};
    pattern.at({0, 2}) = Note{.pitch = Pitch{67}, .glide = true};
    pattern.at({0, 3}) = Stop{};
    pattern.at({0, 5}) = Note{.pitch = Pitch{55}};
    pattern.at({0, 6}) = Note{.pitch = Pitch{72}};
    pattern.at({1, 0}) = Note{.pitch = Pitch{40}};
    return song;
}

Song withoutNotesOn(Song song, const Tracks& tracks)
{
    for (Pattern& pattern : song.patterns)
        for (const int track : tracks)
            for (int step = 0; step < stepCount; ++step)
                if (std::holds_alternative<Note>(pattern.at({track, step})))
                    pattern.at({track, step}) = Empty{};
    return song;
}

/// A player that can go on with an edited song, and keeps the left side.
class Playing {
public:
    explicit Playing(const Song& song) { change(song); }

    void change(const Song& song) { playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(song)); }
    void play(const Song& song) { player.play(startOfSong(song)); }

    std::vector<float> record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        const std::size_t before = allocationsOnThisThread();
        levels = player.render(*playable, {left, right});
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    SongPlayer player{sampleRate};
    Levels levels;

private:
    std::unique_ptr<PlayableSong> playable;
};

std::vector<float> soundOf(const Song& song, int frames)
{
    Playing playing(song);
    playing.play(song);
    return playing.record(frames);
}

bool isSilence(const std::vector<float>& sound, int from = 0)
{
    return std::all_of(sound.begin() + from, sound.end(), [](float sample) { return sample == 0.0f; });
}

bool areSame(const std::vector<float>& one, const std::vector<float>& other, int from = 0)
{
    return std::equal(one.begin() + from, one.end(), other.begin() + from, other.end());
}

/// How far a sound is from another one that gets louder or quieter in a straight line over 20 ms, or that stays.
float distanceFromFade(const std::vector<float>& sound, const std::vector<float>& whole, float before, float after)
{
    float furthest = 0;
    for (int frame = 0; frame < static_cast<int>(sound.size()); ++frame) {
        const float way = std::clamp(static_cast<float>(frame - delay + 1) / fadeFrames, 0.0f, 1.0f);
        furthest = std::max(furthest, std::abs(sound[frame] - (before + way * (after - before)) * whole[frame]));
    }
    return furthest;
}

/// Three ways to silence track 1, each with the switches before it and after it.
struct Switching {
    const char* name;
    Tracks mutedBefore, soloBefore, mutedAfter, soloAfter;
};
const std::vector<Switching> waysToSilenceTrack1{
    {"mute", {}, {}, {0}, {}},
    {"another track goes on solo", {}, {}, {}, {5}},
    {"solo ends while another track has it", {}, {0, 5}, {}, {5}},
    {"mute on a track that is on solo", {}, {0}, {0}, {0}},
};

} // namespace

TEST_CASE("only the tracks that MUTE and SOLO let through are heard, sample for sample")
{
    struct Case {
        const char* name;
        Tracks muted, solo, silent;
    };
    const std::vector<Case> cases{
        {"nothing", {}, {}, {}},
        {"mute", {1}, {}, {1}},
        {"several mutes", {0, 3}, {}, {0, 3}},
        {"solo", {}, {2}, {0, 1, 3}},
        {"several solos", {}, {0, 2}, {1, 3}},
        {"mute and solo on one track", {2}, {2}, {0, 1, 2, 3}},
        {"mute and solo on one track, solo on another", {2}, {1, 2}, {0, 2, 3}},
        {"solo on a track without notes", {}, {7}, {0, 1, 2, 3}},
    };
    Song song = fourLongNotes();
    song.patterns[0].at({1, 3}) = PatternBreak{}; // It ends the pattern on a silent track, too.
    const int frames = 7 * framesInStep;
    for (const Case& each : cases) {
        CAPTURE(each.name);
        const auto heard = soundOf(withSwitches(song, each.muted, each.solo), frames);
        CHECK(areSame(heard, soundOf(withoutNotesOn(song, each.silent), frames)));
        CHECK(isSilence(heard) == (each.silent.size() == 4));
    }
}

TEST_CASE("a held note fades to exact zeros over 20 ms, goes on underneath, and fades in again")
{
    Song song = withoutNotesOn(fourLongNotes(), {1, 2, 3});
    for (const Switching& way : waysToSilenceTrack1)
        for (const bool byKey : {false, true}) {
            CAPTURE(way.name);
            CAPTURE(byKey);
            const Song audible = withSwitches(song, way.mutedBefore, way.soloBefore);
            Playing switched(audible);
            Playing untouched(audible);
            for (Playing* playing : {&switched, &untouched}) {
                if (byKey)
                    playing->player.sound(0, Note{});
                else
                    playing->play(audible);
                playing->record(4000);
            }

            switched.change(withSwitches(song, way.mutedAfter, way.soloAfter));
            const auto goingOut = switched.record(8000);
            CHECK(distanceFromFade(goingOut, untouched.record(8000), 1, 0) < 1e-5f);
            CHECK(isSilence(goingOut, delay + fadeFrames));
            CHECK_FALSE(isSilence(goingOut));

            switched.change(audible);
            const auto comingBack = switched.record(8000);
            const auto whole = untouched.record(8000);
            CHECK(distanceFromFade(comingBack, whole, 0, 1) < 1e-5f);
            CHECK(areSame(comingBack, whole, delay + fadeFrames));
            CHECK_FALSE(isSilence(whole));
        }
}

TEST_CASE("a switch in the middle of a fade turns round without a jump")
{
    const Song song = withoutNotesOn(fourLongNotes(), {1, 2, 3});
    Playing switched(song);
    Playing untouched(song);
    for (Playing* playing : {&switched, &untouched}) {
        playing->play(song);
        playing->record(4000);
    }
    float share = 1;
    for (const bool isMuted : {true, false, true, false}) {
        switched.change(withSwitches(song, isMuted ? Tracks{0} : Tracks{}, {}));
        const auto heard = switched.record(400);
        const auto whole = untouched.record(400);
        for (std::size_t frame = 0; frame < heard.size(); ++frame) {
            if (std::abs(whole[frame]) < 0.02f)
                continue; // Too close to 0 to tell the share.
            const float now = heard[frame] / whole[frame];
            REQUIRE(std::abs(now - share) < 0.05f);
            REQUIRE(now <= 1.001f);
            share = now;
        }
    }
    switched.record(2000);
    untouched.record(2000);
    CHECK(areSame(switched.record(2000), untouched.record(2000)));
}

TEST_CASE("a track comes back in time, whatever started, ended or rang on while it was silent")
{
    const Song song = busyTrack();
    for (const Switching& way : waysToSilenceTrack1)
        for (const int silentFrom : {500, 2 * framesInStep - 200, 3 * framesInStep + 50})
            for (const int silentFor : {300, framesInStep, 4 * framesInStep}) {
                CAPTURE(way.name);
                CAPTURE(silentFrom);
                CAPTURE(silentFor);
                const Song audible = withSwitches(song, way.mutedBefore, way.soloBefore);
                Playing switched(audible);
                Playing untouched(audible);
                for (Playing* playing : {&switched, &untouched}) {
                    playing->play(audible);
                    playing->record(silentFrom);
                }
                switched.change(withSwitches(song, way.mutedAfter, way.soloAfter));
                switched.record(silentFor);
                untouched.record(silentFor);
                switched.change(audible);
                const auto back = switched.record(3 * framesInStep);
                CHECK(areSame(back, untouched.record(3 * framesInStep), delay + fadeFrames));
            }
}

TEST_CASE("switching a track leaves the others as they are, sample for sample")
{
    const Song song = busyTrack();
    const Song muted = withSwitches(song, {0}, {});
    const Song others = withoutNotesOn(song, {0});
    Playing switched(song);
    Playing untouched(song);
    Playing alone(others);
    for (Playing* playing : {&switched, &untouched, &alone})
        playing->play(song);

    constexpr int block = 80; // The fade takes twelve of these.
    const auto playOn = [&](const Song& now, bool isMuted) {
        switched.change(now);
        for (int frame = 0; frame < 2 * framesInStep; frame += block) {
            CAPTURE(frame);
            const auto heard = switched.record(block);
            const auto whole = untouched.record(block);
            const auto rest = alone.record(block);
            REQUIRE(switched.levels.tracks[1] == untouched.levels.tracks[1]); // Also during the fade.
            if (frame >= delay + fadeFrames)
                REQUIRE(heard == (isMuted ? rest : whole));
        }
    };
    playOn(song, false);
    playOn(muted, true);
    CHECK(switched.levels.tracks[0] == 0.0f);
    playOn(song, false);

    // A track without notes can be switched without any trace.
    Playing noTrace(song);
    noTrace.play(song);
    std::vector<float> heard = noTrace.record(3000);
    noTrace.change(withSwitches(song, {6}, {}));
    std::ranges::copy(noTrace.record(9000), std::back_inserter(heard));
    CHECK(areSame(heard, soundOf(song, 12000)));
}

TEST_CASE("keys, tapped slots and the step buttons are silent on a silent track, until it is switched on")
{
    const Song song = fourLongNotes();
    const PatternId pattern = song.patterns[0].id;
    const std::vector<std::pair<const char*, std::function<void(LiveEngine&)>>> waysToHear{
        {"key", [](LiveEngine& engine) { engine.keyDown(0, Note{}); }},
        {"slot", [=](LiveEngine& engine) { engine.slotDown(pattern, {0, 0}); }},
        {"slot for a beat", [=](LiveEngine& engine) { engine.soundSlot(pattern, {0, 0}); }},
        {"step", [=](LiveEngine& engine) { engine.stepDown(pattern, 0); }},
    };
    for (const auto& [name, hear] : waysToHear)
        for (const bool byMute : {true, false}) {
            CAPTURE(name);
            CAPTURE(byMute);
            // The solo is on a track without notes, and so all of them are silent.
            const Song silent = byMute ? withSwitches(song, {0, 1, 2, 3}, {}) : withSwitches(song, {}, {7});
            LiveEngine engine;
            engine.prepare(sampleRate, 480);
            engine.setSong(std::make_shared<const Song>(silent));
            std::vector<float> left(4800), right(4800);
            engine.process(left.data(), right.data(), 480);
            hear(engine);
            engine.process(left.data(), right.data(), 4800);
            CHECK(isSilence(left));
            CHECK(isSilence(right));

            engine.setSong(std::make_shared<const Song>(song));
            engine.process(left.data(), right.data(), 4800);
            CHECK_FALSE(isSilence(left, delay + fadeFrames));
        }
}

TEST_CASE("a key is silent on a silent track while the song plays, and the other tracks play on")
{
    const Song song = withSwitches(withoutNotesOn(fourLongNotes(), {0}), {0}, {});
    Playing withKey(song);
    withKey.play(song);
    std::vector<float> heard = withKey.record(3000);
    withKey.player.sound(0, Note{});
    std::ranges::copy(withKey.record(9000), std::back_inserter(heard));
    CHECK(areSame(heard, soundOf(song, 12000)));
    CHECK_FALSE(isSilence(heard));
}

TEST_CASE("a note that fades out keeps MUTE and SOLO of its own song when another one is opened")
{
    const auto newSong = [](bool isSilent, bool bySolo) {
        Song song = makeNewSong();
        song.instruments[0].controls = {{"release", 10000.0}};
        return isSilent ? withSwitches(song, bySolo ? Tracks{} : Tracks{0}, bySolo ? Tracks{4} : Tracks{}) : song;
    };
    for (const bool firstIsSilent : {false, true})
        for (const bool bySolo : {false, true}) {
            CAPTURE(firstIsSilent);
            CAPTURE(bySolo);
            const Song first = newSong(firstIsSilent, bySolo);
            const Song second = newSong(!firstIsSilent, bySolo);
            Playing undisturbed(first);
            Playing changed(first);
            for (Playing* playing : {&undisturbed, &changed}) {
                playing->player.sound(0, Note{});
                playing->record(4000);
                playing->player.letGo(0);
                playing->record(500);
            }
            changed.change(second);
            const auto ringsOn = changed.record(8000);
            CHECK(areSame(ringsOn, undisturbed.record(8000)));
            CHECK(isSilence(ringsOn) == firstIsSilent);

            // A new note goes by the song that is open now, from its first sample on.
            Playing opened(first);
            opened.record(1000);
            opened.change(second);
            opened.player.sound(0, Note{});
            Playing alone(second);
            alone.record(1000);
            alone.player.sound(0, Note{});
            const auto newNote = opened.record(4000);
            CHECK(areSame(newNote, alone.record(4000)));
            CHECK(isSilence(newNote) == !firstIsSilent);
        }
}
