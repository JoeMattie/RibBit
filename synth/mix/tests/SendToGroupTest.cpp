// A delay and a reverb of FX 1 to 8 that go to four tracks.

#include "synth/mix/Mixer.h"

#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr double step = 6000;
constexpr int mostFrames = 512;
constexpr float nothing = 1e-5f; // As the effects have it: a delay sleeps until something louder comes.
constexpr Reverb hall{.length = ReverbLength{2000}, .volume = Volume{80}};
constexpr Delay echo{.left = EchoSteps{1}, .right = EchoSteps{2}, .repeats = Repeats{40}, .volume = Volume{70}};

using Sound = std::vector<float>;

/// Two tones for a second: on track 1, and on track 5 in the next four. FX 1 is a reverb that gets both.
struct Rig {
    Rig()
    {
        song.effects = {hall, echo};
        for (const std::size_t track : {0, 4})
            song.tracks[track].sends[0] = Volume{100};
    }

    Rig& goes(EffectGoal goal)
    {
        song.effectGoals[0] = goal;
        return *this;
    }
    TrackGroupSettings& group(int number) { return song.trackGroups[static_cast<std::size_t>(number - 1)]; }

    Rig& play(int frames)
    {
        mixer.makeRoomFor(song);
        const MixSettings settings{.faders = fadersOf(song),
            .rack = rackOf(song),
            .stepFrames = step,
            .groupEffects = groupEffectsOf(song)};
        for (int done = 0, count = 0; done < frames; done += count) {
            count = std::min(mostInBlock, frames - done);
            const TrackBlocks tracks = buffers.blocks(count);
            for (std::size_t track = 0; track < tracks.size(); ++track)
                for (int frame = 0; frame < count; ++frame)
                    tracks[track].left[frame] = tracks[track].right[frame] = toneOf(track, played + frame);
            played += count;
            const std::size_t before = left.size();
            left.resize(before + static_cast<std::size_t>(count));
            right.resize(left.size());
            const StereoBlock out{std::span(left).subspan(before), std::span(right).subspan(before)};
            const std::size_t memory = allocationsOnThisThread();
            levels = mixer.mix(settings, tracks, silence.blocks(count), out);
            CHECK(allocationsOnThisThread() == memory);
        }
        return *this;
    }

    float toneOf(std::size_t track, int frame) const
    {
        const bool sounds = (track == 0 || track == 4) && frame < static_cast<int>(sampleRate);
        const double pitch = track == 0 ? 220 : 370;
        return sounds ? 0.2f * static_cast<float>(std::sin(2 * std::numbers::pi * pitch * frame / sampleRate)) : 0.0f;
    }

    Song song;
    Mixer mixer{sampleRate, mostFrames, Limiting::byCaller};
    TrackBuffers buffers{mostFrames};
    TrackBuffers silence{mostFrames};
    int mostInBlock = 100;
    int played = 0;
    Levels levels; ///< Of the last block.
    Sound left, right;
};

float loudest(const Sound& sound)
{
    return loudestSample(sound);
}

Sound difference(const Sound& one, const Sound& other)
{
    REQUIRE(one.size() == other.size());
    Sound apart(one.size());
    std::ranges::transform(one, other, apart.begin(), [](float a, float b) { return a - b; });
    return apart;
}

/// What only the effects of FX 1 to 8 add, on the left side.
Sound echoesOf(Rig& rig, int frames)
{
    Rig dry;
    dry.song = rig.song;
    dry.song.effects = {};
    dry.song.effectGoals = {};
    return difference(rig.play(frames).left, dry.play(frames).left);
}

Sound times(Sound sound, float gain)
{
    for (float& sample : sound)
        sample *= gain;
    return sound;
}

} // namespace

TEST_CASE("a reverb that goes to four tracks gets their volume and their effects, and the tracks stay as they are")
{
    constexpr int frames = 72000;
    Rig toMaster, toGroup;
    const Sound expected = echoesOf(toMaster, frames);
    REQUIRE(loudest(expected) > 0.05f);
    toGroup.goes(ToGroup{2});

    SUBCASE("as in a new song") { CHECK(loudest(difference(echoesOf(toGroup, frames), expected)) < nothing); }
    SUBCASE("at half the volume")
    {
        toGroup.group(3).volume = Volume{50};
        CHECK(loudest(difference(echoesOf(toGroup, frames), times(expected, 0.5f))) < nothing);
    }
    SUBCASE("with a delay")
    {
        toGroup.group(3).effects = {echo};
        Sound left = expected, right = expected; // The tones are the same on both sides, but the reverb is not.
        Rig other;
        other.play(frames);
        Rig dry;
        dry.song.effects = {};
        right = difference(other.right, dry.play(frames).right);
        EffectChain chain{sampleRate, mostFrames, Limiter::ceiling, Rack::group3};
        chain.makeRoomFor(toGroup.group(3).effects);
        for (int done = 0; done < frames; done += 100)
            chain.letThrough(StereoBlock{left, right}.part(done, 100), chainOf(toGroup.group(3).effects), step);
        CHECK(loudest(difference(left, expected)) > 0.01f);
        CHECK(loudest(difference(echoesOf(toGroup, frames), left)) < nothing);
    }
    SUBCASE("on the way through a delay that goes there")
    {
        toMaster.goes(ToEffect{1});
        toGroup.goes(ToEffect{1});
        toGroup.song.effectGoals[1] = ToGroup{2};
        toGroup.group(3).volume = Volume{50};
        Rig again;
        again.song = toMaster.song;
        CHECK(loudest(difference(echoesOf(toGroup, frames), times(echoesOf(again, frames), 0.5f))) < nothing);
    }
}

TEST_CASE("the volume of four tracks counts once for what they send to themselves, and twice for nobody")
{
    constexpr int frames = 60000;
    const auto check = [&](EffectGoal ofReverb, EffectGoal ofDelay, EffectGoal ofDelayToMaster) {
        Rig toMaster, toGroup;
        for (Rig* rig : {&toMaster, &toGroup}) {
            rig->group(1).volume = Volume{30};
            rig->group(2).volume = Volume{60};
        }
        toGroup.goes(ofReverb);
        toGroup.song.effectGoals[1] = ofDelay;
        toMaster.song.effectGoals[1] = ofDelayToMaster;
        if (placeOf(ofReverb))
            toMaster.goes(ofReverb);
        const auto only = [](Rig& rig, std::size_t track) {
            rig.song.tracks[track == 0 ? 4 : 0].sends[0] = Volume{0};
        };
        SUBCASE("track 1, which is one of them")
        {
            only(toMaster, 0);
            only(toGroup, 0);
            CHECK(loudest(difference(echoesOf(toGroup, frames), echoesOf(toMaster, frames))) < nothing);
        }
        SUBCASE("track 5, which has the volume of its own four, too")
        {
            only(toMaster, 4);
            only(toGroup, 4);
            const Sound expected = times(echoesOf(toMaster, frames), 0.3f);
            CHECK(loudest(expected) > 0.005f);
            CHECK(loudest(difference(echoesOf(toGroup, frames), expected)) < nothing);
        }
    };
    SUBCASE("at once") { check(ToGroup{0}, ToMaster{}, ToMaster{}); }
    SUBCASE("through another effect") { check(ToEffect{1}, ToGroup{0}, ToMaster{}); }
}

TEST_CASE("MUTE of four tracks closes what goes to them, and SOLO of others does not")
{
    Rig rig, dry;
    rig.goes(ToGroup{2});
    dry.song.effects = {};
    rig.play(24000);
    dry.play(24000);
    CHECK(loudest(difference(rig.left, dry.left)) > 0.05f);
    const auto echoesNow = [&] {
        rig.left.clear();
        dry.left.clear();
        rig.play(4800);
        dry.play(4800);
        const Sound echoes = difference(rig.left, dry.left);
        return Sound(echoes.end() - 2400, echoes.end());
    };
    rig.group(3).mute = true;
    CHECK(loudest(echoesNow()) < nothing);
    rig.group(3).mute = false;
    CHECK(loudest(echoesNow()) > 0.02f);
    rig.group(1).solo = dry.group(1).solo = true; // Track 5 is silent now, but not what rings and what track 1 sends.
    CHECK(loudest(echoesNow()) > 0.02f);
}

TEST_CASE("a goal changes at once while nothing sounds, and the next sound is that of a new song")
{
    Rig rig, fresh;
    rig.played = 60000; // Later than both tones.
    rig.goes(ToGroup{0}).play(1000);
    rig.goes(ToMaster{}).play(1000);
    rig.goes(ToGroup{1}).play(1000);
    rig.left.clear();
    rig.played = 0;
    fresh.goes(ToGroup{1});
    CHECK(loudest(difference(rig.play(9600).left, fresh.play(9600).left)) < nothing);
}

TEST_CASE("the meter of four tracks shows what goes to them")
{
    Rig rig;
    rig.play(24000);
    CHECK(rig.levels.groups[2] == 0);
    rig.goes(ToGroup{2}).play(4800);
    CHECK(rig.levels.groups[2] > 0.02f);
    rig.group(3).volume = Volume{0};
    rig.play(4800);
    CHECK(rig.levels.groups[2] == 0);
}

TEST_CASE("the size of the blocks makes no difference while effects go to four tracks and away again")
{
    const auto play = [](int mostInBlock) {
        Rig rig;
        rig.mostInBlock = mostInBlock;
        rig.group(1).volume = Volume{70};
        rig.goes(ToGroup{0}).play(9000);
        rig.goes(ToEffect{1}).song.effectGoals[1] = ToGroup{3};
        rig.play(300);
        rig.goes(ToGroup{1}).play(5000);
        rig.group(2).mute = true;
        rig.play(500);
        rig.goes(ToMaster{}).play(5000);
        return std::pair(rig.left, rig.right);
    };
    const auto whole = play(mostFrames);
    for (const int size : {1, 37, 441}) {
        CAPTURE(size);
        CHECK(play(size) == whole);
    }
}

TEST_CASE("an end of what goes to four tracks comes out as that of what goes to Master, with the volume of those")
{
    const auto play = [](EffectGoal goal, int volumeOfMaster, int volumeOfGroup, bool isOtherSong) {
        Rig rig;
        rig.song.effects[1] = NoEffect{};
        rig.song.masterVolume = Volume{volumeOfMaster};
        rig.group(3).volume = Volume{volumeOfGroup};
        rig.goes(goal).play(60000);
        rig.left.clear();
        if (isOtherSong) {
            rig.mixer.leaveSong();
            rig.goes(ToMaster{});
        } else {
            rig.mixer.endEffects();
        }
        rig.song.tracks = {};
        return rig.play(2 * shortFadeFrames(sampleRate)).left;
    };
    for (const bool isOtherSong : {false, true}) {
        CAPTURE(isOtherSong);
        const Sound expected = play(ToMaster{}, 50, 100, isOtherSong);
        CHECK(loudest(expected) > 0.002f);
        CHECK(expected.back() == 0);
        CHECK(loudest(difference(play(ToGroup{2}, 100, 50, isOtherSong), expected)) < nothing);
    }
}
