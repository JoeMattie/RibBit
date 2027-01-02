// Effects of FX 1 to 8 that usually stand on Insert, and are on Send here.

#include "synth/mix/Mixer.h"

#include "synth/mix/HigherRate.h"
#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr double step = 6000;
constexpr int mostFrames = 512;
constexpr float nothing = 1e-5f; // As the effects have it.
constexpr int late = HigherRate::framesLate;
constexpr Reverb hall{.length = ReverbLength{1500}, .volume = Volume{80}};
/// Nothing here is as loud as that, so it leaves everything as it is.
constexpr Compressor idle{.threshold = CompressorThreshold{0}, .gain = CompressorGain{0}};

using Sound = std::vector<float>;

struct TwoSides {
    explicit TwoSides(int frames = 0) : left(static_cast<std::size_t>(frames)), right(left.size()) {}
    StereoBlock all() { return {left, right}; }
    int frames() const { return static_cast<int>(left.size()); }

    Sound left, right;
};

/// A tone for half a second on track 1 and another one on track 5.
float toneOf(std::size_t track, int frame)
{
    if ((track != 0 && track != 4) || frame >= static_cast<int>(sampleRate / 2))
        return 0;
    return 0.1f * static_cast<float>(std::sin(2 * std::numbers::pi * (track == 0 ? 220 : 370) * frame / sampleRate));
}

/// FX 1 and FX 2 of a song. `amounts` are those of track 1 in both.
Song songWith(const Effect& first, const Effect& second = NoEffect{}, std::pair<int, int> amounts = {100, 0})
{
    Song song = makeNewSong();
    song.masterEffects = {};
    song.effects = {first, second};
    for (std::size_t place = 0; place < 2; ++place)
        song.effectsTurnedAround[place] =
            !std::holds_alternative<NoEffect>(song.effects[place]) && !isUsuallyOnSend(song.effects[place]);
    song.tracks[0].sends[0] = Volume{amounts.first};
    song.tracks[0].sends[1] = Volume{amounts.second};
    REQUIRE(findProblem(song) == std::nullopt);
    return song;
}

/// What comes back from the rack. The tracks themselves are not in it.
TwoSides comesBack(const Song& song, int frames, int mostInBlock = 100)
{
    EffectRack rack{sampleRate, mostFrames};
    TrackBuffers buffers{mostFrames}, silence{mostFrames};
    TwoSides out{frames};
    const HeardRack wanted = rackOf(song);
    for (int done = 0, count = 0; done < frames; done += count) {
        count = std::min(mostInBlock, frames - done);
        const TrackBlocks tracks = buffers.blocks(count);
        for (std::size_t track = 0; track < tracks.size(); ++track)
            for (int frame = 0; frame < count; ++frame)
                tracks[track].left[static_cast<std::size_t>(frame)] =
                    tracks[track].right[static_cast<std::size_t>(frame)] = toneOf(track, done + frame);
        const std::size_t memory = allocationsOnThisThread();
        rack.filter(tracks, silence.blocks(count), wanted, std::nullopt, step);
        rack.addTo(out.all().part(done, count), tracks, wanted, step);
        CHECK(allocationsOnThisThread() == memory);
        bool isAsBefore = true;
        for (int frame = 0; frame < count; ++frame)
            isAsBefore = isAsBefore && tracks[0].left[static_cast<std::size_t>(frame)] == toneOf(0, done + frame);
        CHECK(isAsBefore);
    }
    return out;
}

/// The whole song, with its tracks.
Sound heard(const Song& song, int frames, int mostInBlock = 100)
{
    Mixer mixer{sampleRate, mostFrames, Limiting::byCaller};
    mixer.makeRoomFor(song);
    TrackBuffers buffers{mostFrames}, silence{mostFrames};
    TwoSides out{frames};
    const MixSettings settings{.faders = fadersOf(song),
        .rack = rackOf(song),
        .stepFrames = step,
        .masterEffects = chainOf(song.masterEffects),
        .groupEffects = groupEffectsOf(song)};
    for (int done = 0, count = 0; done < frames; done += count) {
        count = std::min(mostInBlock, frames - done);
        const TrackBlocks tracks = buffers.blocks(count);
        for (std::size_t track = 0; track < tracks.size(); ++track)
            for (int frame = 0; frame < count; ++frame)
                tracks[track].left[static_cast<std::size_t>(frame)] =
                    tracks[track].right[static_cast<std::size_t>(frame)] = toneOf(track, done + frame);
        mixer.mix(settings, tracks, silence.blocks(count), out.all().part(done, count));
    }
    return out.left;
}

/// All of this sound through one effect, as a track goes through it on Insert.
TwoSides through(const Effect& effect, TwoSides sound)
{
    Song song;
    song.effects = {effect};
    EffectRack::Passage passage{sampleRate};
    for (int done = 0; done < sound.frames(); done += 100) {
        passage.follow(rackOf(song).effects[0], allOfFirstTrack(), step);
        passage.letThrough(onFirstTrack(sound.all().part(done, 100)), std::nullopt);
    }
    return sound;
}

float loudest(const Sound& sound)
{
    return loudestSample(sound);
}

float furthestApart(const Sound& one, const Sound& other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

/// So many frames later, and so much louder.
Sound later(const Sound& sound, int frames, float gain = 1)
{
    Sound moved(sound.size());
    for (std::size_t frame = static_cast<std::size_t>(frames); frame < moved.size(); ++frame)
        moved[frame] = gain * sound[frame - static_cast<std::size_t>(frames)];
    return moved;
}

} // namespace

TEST_CASE("the tracks stay as they are, and all of their copies go through an effect on Send together")
{
    constexpr int frames = 30000;
    Eq eq;
    eq.bands[2] = {.frequency = EqFrequency{400}, .gain = EqGain{18}, .q = EqQ{20}};
    const std::vector<Effect> all{TrackFilter{.cutoff = Cutoff{300}}, eq,
        Compressor{.threshold = CompressorThreshold{-36}, .ratio = CompressorRatio{40}}, TubeDrive{},
        Tremolo{.sync = false}, Gate{.threshold = GateThreshold{-30}}, Amp{}, Fuzz{}, Crusher{}};
    for (const Effect& effect : all) {
        CAPTURE(effect.index());
        Song song = songWith(effect);
        song.tracks[4].sends[0] = Volume{50};
        TwoSides copies{frames};
        for (int frame = 0; frame < frames; ++frame)
            copies.left[static_cast<std::size_t>(frame)] = copies.right[static_cast<std::size_t>(frame)] =
                toneOf(0, frame) + 0.5f * toneOf(4, frame);
        const TwoSides expected = through(effect, copies);
        CHECK(furthestApart(expected.left, copies.left) > 0.01f);
        const TwoSides found = comesBack(song, frames);
        CHECK(furthestApart(found.left, expected.left) < nothing);
        CHECK(furthestApart(found.right, expected.right) < nothing);
    }
}

TEST_CASE("all of what comes from another effect goes through one on Send, and past it while it is off")
{
    constexpr int frames = 60000;
    constexpr TrackFilter dark{.cutoff = Cutoff{250}};
    const TwoSides ofHall = comesBack(songWith(hall), frames);
    REQUIRE(loudest(ofHall.left) > 0.02f);
    Song song = songWith(hall, dark);
    song.effectGoals[0] = ToEffect{1};
    SUBCASE("on")
    {
        const TwoSides expected = through(dark, ofHall);
        CHECK(furthestApart(expected.left, ofHall.left) > 0.01f);
        const TwoSides found = comesBack(song, frames);
        CHECK(furthestApart(found.left, expected.left) < nothing);
        CHECK(furthestApart(found.right, expected.right) < nothing);
    }
    SUBCASE("off, and nothing of the tracks comes in")
    {
        std::get<TrackFilter>(song.effects[1]).isOn = false;
        song.tracks[0].sends[1] = Volume{100};
        CHECK(furthestApart(comesBack(song, frames).left, ofHall.left) < nothing);
    }
}

TEST_CASE("the tracks wait for a fuzz, a tube drive and a crusher on Send, and for nothing else")
{
    constexpr int frames = 30000;
    constexpr int crusherLate = static_cast<int>(Crushers::framesLate);
    const Sound dry = heard(Song{}, frames);
    REQUIRE(loudest(dry) > 0.01f);
    CHECK(furthestApart(heard(songWith(idle, NoEffect{}, {0, 0}), frames), dry) == 0);
    const auto comesLate = [&](const Song& song, int framesLate, float gain) {
        CHECK(EffectRack::framesLate(rackOf(song)) == framesLate);
        CHECK(furthestApart(heard(song, frames), later(dry, framesLate, gain)) < nothing);
    };
    comesLate(songWith(Fuzz{}, NoEffect{}, {0, 0}), late, 1);
    comesLate(songWith(Fuzz{.isOn = false}), late, 1);
    comesLate(songWith(Crusher{}, NoEffect{}, {0, 0}), crusherLate, 1);
    comesLate(songWith(Crusher{.isOn = false}), crusherLate, 1);
    Song song = songWith(Fuzz{}, TubeDrive{}, {0, 0});
    comesLate(song, late, 1); // Side by side.
    song.effectGoals[0] = ToEffect{1};
    comesLate(song, 2 * late, 1);
    Song crusherWithFuzz = songWith(Crusher{}, Fuzz{}, {0, 0});
    comesLate(crusherWithFuzz, crusherLate, 1); // Side by side: Crusher is later.
    crusherWithFuzz.effectGoals[0] = ToEffect{1};
    comesLate(crusherWithFuzz, crusherLate + late, 1);
    song.effectsTurnedAround = {};
    song.effectGoals = {};
    comesLate(song, 0, 1); // On Insert.

    // A copy that nothing changes comes together with the tracks, or some of the highs would be gone.
    Song withCopy = songWith(Fuzz{}, idle, {0, 100});
    withCopy.tracks[4].sends[1] = Volume{100};
    comesLate(withCopy, late, 2);
    withCopy.effectGoals[0] = ToEffect{1};
    comesLate(withCopy, late, 2);
    Song crusherWithCopy = songWith(Crusher{}, idle, {0, 100});
    crusherWithCopy.tracks[4].sends[1] = Volume{100};
    comesLate(crusherWithCopy, crusherLate, 2);
}

TEST_CASE("the volume of four tracks counts once for a copy that comes back to them")
{
    constexpr int frames = 30000;
    Song song = songWith(idle);
    song.tracks[4].mute = true;
    song.trackGroups[0].volume = Volume{40};
    const Sound toMaster = heard(song, frames);
    song.effectGoals[0] = ToGroup{0};
    const Sound toItsOwn = heard(song, frames);
    CHECK(furthestApart(toItsOwn, toMaster) < nothing);
    song.trackGroups[0].mute = true;
    CHECK(loudest(heard(song, frames)) == 0);
}

TEST_CASE("effects on Send give the same samples in blocks of any size")
{
    constexpr int frames = 30000;
    Song song = songWith(Fuzz{}, Compressor{.threshold = CompressorThreshold{-36}}, {70, 30});
    song.effects[2] = hall;
    song.effects[3] = Eq{};
    std::get<Eq>(song.effects[3]).bands[1].gain = EqGain{12};
    song.effectsTurnedAround[3] = true;
    song.tracks[4].sends[2] = song.tracks[4].sends[3] = Volume{60};
    song.effectGoals = {ToEffect{1}, ToEffect{3}, ToEffect{1}, ToGroup{2}};
    REQUIRE(findProblem(song) == std::nullopt);
    const Sound expected = heard(song, frames, 480);
    CHECK(loudest(expected) > 0.01f);
    for (const int size : {7, 64, 501})
        CHECK(furthestApart(heard(song, frames, size), expected) == 0);
}

TEST_CASE("a compressor or gate with a sidechain on Send gives the same samples when a goal change splits a block")
{
    constexpr int switchAt = 512, total = 3000;
    const auto render = [&](const Song& first, const Song& second, int mostInBlock) {
        Mixer mixer{sampleRate, mostFrames, Limiting::byCaller};
        mixer.makeRoomFor(first);
        mixer.makeRoomFor(second);
        TrackBuffers buffers{mostFrames}, silence{mostFrames};
        TwoSides out{total};
        for (int done = 0; done < total;) {
            const Song& song = done < switchAt ? first : second;
            const int limit = done < switchAt ? switchAt : total;
            const int count = std::min(mostInBlock, limit - done);
            const TrackBlocks tracks = buffers.blocks(count);
            for (std::size_t track = 0; track < tracks.size(); ++track)
                for (int frame = 0; frame < count; ++frame) {
                    const float gain = track == 4 && ((done + frame) / 100) % 2 == 0 ? 5.0f : 1.0f;
                    tracks[track].left[static_cast<std::size_t>(frame)] =
                        tracks[track].right[static_cast<std::size_t>(frame)] = gain * toneOf(track, done + frame);
                }
            const MixSettings settings{.faders = fadersOf(song),
                .rack = rackOf(song),
                .stepFrames = step,
                .masterEffects = chainOf(song.masterEffects),
                .groupEffects = groupEffectsOf(song)};
            mixer.mix(settings, tracks, silence.blocks(count), out.all().part(done, count));
            done += count;
        }
        return out.left;
    };
    const std::vector<Effect> effects{
        Compressor{.threshold = CompressorThreshold{-30},
            .ratio = CompressorRatio{20},
            .sidechain = CompressorSidechain{5}},
        Gate{.threshold = GateThreshold{-20}, .range = GateRange{40}, .sidechain = Sidechain{5}},
    };
    for (const Effect& effect : effects) {
        CAPTURE(effect.index());
        Song first = songWith(effect, hall, {100, 0});
        first.effectGoals[0] = ToEffect{1};
        Song second = first;
        second.effectGoals[0] = ToMaster{};
        const Sound expected = render(first, second, 512);
        CHECK(loudest(expected) > 0.01f);
        for (const int size : {1, 37, 441}) {
            CAPTURE(size);
            CHECK(furthestApart(render(first, second, size), expected) == 0);
        }
    }
}

TEST_CASE("the end of an effect on Send is short, and the next song has nothing of it")
{
    EffectRack rack{sampleRate, mostFrames};
    TrackBuffers buffers{mostFrames};
    TwoSides out{mostFrames}, last{shortFadeFrames(sampleRate)};
    int played = 0;
    const auto play = [&](const Song& song, bool isSounding) {
        const TrackBlocks tracks = buffers.blocks(mostFrames);
        for (const StereoBlock& track : tracks)
            track.clear();
        for (int frame = 0; isSounding && frame < mostFrames; ++frame)
            tracks[0].left[static_cast<std::size_t>(frame)] = toneOf(0, played++);
        out.all().clear();
        rack.addTo(out.all(), tracks, rackOf(song), step);
    };
    for (int block = 0; block < 5; ++block)
        play(songWith(TubeDrive{}), true);
    CHECK(rack.leaveSong(last.all(), 1));
    CHECK(loudest(last.left) > 0.01f);
    CHECK(std::abs(last.left.front() - out.left.back()) < 0.02f);
    CHECK(last.left.back() == 0);
    CHECK(rack.isSilent());
    play(songWith(TubeDrive{}), false);
    CHECK(loudest(out.left) == 0);
}

TEST_CASE("dry tracks wait for all eight through-zero flangers chained on Send")
{
    constexpr int frames = 6000;
    Song song;
    song.effects.fill(Flanger{.throughZero = true});
    song.effectsTurnedAround.fill(true);
    for (int i = 0; i + 1 < effectPlaceCount; ++i)
        song.effectGoals[static_cast<std::size_t>(i)] = ToEffect{i + 1};
    const int latency = effectPlaceCount * FlangerEffect::throughZeroDelayFrames(sampleRate);
    CHECK(EffectRack::framesLate(rackOf(song), sampleRate) == latency);
    CHECK(heard(song, frames) == later(heard(Song{}, frames), latency));
}

TEST_CASE("Wizard Shoot waits for the direct input on a shared Send")
{
    for (bool delayed : {false, true}) {
        CAPTURE(delayed);
        Song song = songWith(Flanger{.throughZero = delayed},
            Distortion{.magic = DistortionMagic{80}, .ball = Distortion::Ball::shoot}, {0, 100});
        song.tracks[1].sends[0] = Volume{100};
        song.effectGoals[0] = ToEffect{1};
        EffectRack rack(sampleRate, mostFrames);
        rack.makeRoomFor(song);
        WatchedBumperHits hits;
        hits.watch(true);
        Sidechains notes;
        notes.notes.velocity[0] = 100;
        const int frames = FlangerEffect::throughZeroDelayFrames(sampleRate);
        TrackBuffers tracks(frames), earlier(frames);
        TwoSides out(frames);
        const auto wanted = rackOf(song);
        const auto play = [&](int count) {
            rack.filter(tracks.blocks(count), earlier.blocks(count), wanted, {}, step);
            rack.addTo(out.all().part(0, count), tracks.blocks(count), wanted, step, {.bumperHits = &hits}, {}, {}, notes);
            notes = {};
            return hits.look()[1].balls[0].leg;
        };
        CHECK(play(frames) == (delayed ? BallPosition::Leg::absent : BallPosition::Leg::rail));
        CHECK(play(1) == BallPosition::Leg::rail);
    }
}
