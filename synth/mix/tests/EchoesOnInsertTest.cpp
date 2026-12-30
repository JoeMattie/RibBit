// A delay and a reverb of FX 1 to 8 usually stand on Send. Here they are on Insert.

#include "synth/mix/EchoesOnInsert.h"

#include "synth/mix/Mixer.h"
#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr double step = 6000;
constexpr int mostFrames = 512;
constexpr float nothing = 1e-5f; // As the effects have it.
constexpr Reverb hall{.length = ReverbLength{1500}, .volume = Volume{80}};
constexpr Delay echo{.left = EchoSteps{1}, .right = EchoSteps{2}, .repeats = Repeats{50}, .volume = Volume{80}};
constexpr TrackFilter dark{.cutoff = Cutoff{250}};

using Sound = std::vector<float>;

/// A tone for a quarter of a second on track 1 and another one on track 5.
float toneOf(std::size_t track, int frame)
{
    if ((track != 0 && track != 4) || frame >= static_cast<int>(sampleRate / 4))
        return 0;
    return 0.1f * static_cast<float>(std::sin(2 * std::numbers::pi * (track == 0 ? 220 : 370) * frame / sampleRate));
}

/// `first` stands in FX 1 on Insert.
Song songWith(const Effect& first, int amountOfTrack1 = 100)
{
    Song song = makeNewSong();
    song.masterEffects = {};
    song.effects = {first};
    song.effectsTurnedAround[0] = isUsuallyOnSend(first);
    song.tracks[0].sends[0] = Volume{amountOfTrack1};
    REQUIRE(findProblem(song) == std::nullopt);
    return song;
}

Song onSend(Song song)
{
    song.effectsTurnedAround = {};
    return song;
}

/// The left side of each track after the rack.
std::array<Sound, trackCount> tracksAfter(const Song& song, int frames, int mostInBlock = 100)
{
    EffectRack rack{sampleRate, mostFrames};
    rack.makeRoomFor(song);
    TrackBuffers buffers{mostFrames}, silence{mostFrames};
    Sound left(mostFrames), right(mostFrames);
    std::array<Sound, trackCount> result;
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
        const StereoBlock back = StereoBlock{left, right}.part(0, count);
        back.clear();
        rack.addTo(back, tracks, wanted, step);
        CHECK(allocationsOnThisThread() == memory);
        CHECK(back.loudest() == 0);
        for (std::size_t track = 0; track < tracks.size(); ++track)
            result[track].insert(result[track].end(), tracks[track].left.begin(), tracks[track].left.end());
    }
    return result;
}

/// The left side of the whole song.
Sound heard(const Song& song, int frames, int mostInBlock = 100)
{
    Mixer mixer{sampleRate, mostFrames, Limiting::byCaller};
    mixer.makeRoomFor(song);
    TrackBuffers buffers{mostFrames}, silence{mostFrames};
    Sound left(static_cast<std::size_t>(frames)), right(left.size());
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
        mixer.mix(settings, tracks, silence.blocks(count), StereoBlock{left, right}.part(done, count));
    }
    return left;
}

float furthestApart(const Sound& one, const Sound& other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

} // namespace

TEST_CASE("with nothing after it, a delay or a reverb sounds the same on Insert as on Send")
{
    constexpr int frames = 40000;
    const Sound dry = heard(Song{}, frames);
    for (const Effect& effect : {Effect{echo}, Effect{hall}})
        for (const int amount : {100, 35}) {
            CAPTURE(effect.index());
            CAPTURE(amount);
            Song song = songWith(effect, amount);
            song.tracks[4].sends[0] = Volume{60};
            song.trackGroups[1].volume = Volume{50};
            const Sound expected = heard(onSend(song), frames);
            CHECK(furthestApart(expected, dry) > 0.001f);
            CHECK(furthestApart(heard(song, frames), expected) < nothing);
        }
    Delay duckedEcho = echo;
    duckedEcho.duck = DuckAmount{100};
    Reverb duckedHall = hall;
    duckedHall.duck = DuckAmount{100};
    for (const Effect& effect : {Effect{duckedEcho}, Effect{duckedHall}}) {
        CAPTURE(effect.index());
        const Song song = songWith(effect, 100);
        CHECK(furthestApart(heard(song, frames), heard(onSend(song), frames)) < nothing);
    }
}

TEST_CASE("the echoes stay on their own track, and what comes next there changes them too")
{
    constexpr int frames = 40000;
    for (const Effect& effect : {Effect{echo}, Effect{hall}}) {
        CAPTURE(effect.index());
        Song song = songWith(effect);
        const auto justEchoes = tracksAfter(song, frames);
        song.effects[1] = dark;
        song.tracks[0].sends[1] = song.tracks[4].sends[1] = Volume{100};
        const auto both = tracksAfter(song, frames);

        Song justDark = songWith(NoEffect{}, 0);
        justDark.effects[1] = dark;
        justDark.tracks[0].sends[1] = justDark.tracks[4].sends[1] = Volume{100};
        CHECK(furthestApart(both[4], tracksAfter(justDark, frames)[4]) == 0);
        CHECK(loudestSample(both[1]) == 0);

        TrackBuffers buffers{mostFrames};
        EffectRack::Passage passage{sampleRate};
        Sound expected = justEchoes[0], right(expected.size());
        for (int done = 0; done < frames; done += 100) {
            passage.follow(rackOf(song).effects[1], allOfFirstTrack(), step);
            passage.letThrough(onFirstTrack(StereoBlock{expected, right}.part(done, 100)), std::nullopt);
        }
        CHECK(furthestApart(expected, justEchoes[0]) > 0.001f);
        CHECK(furthestApart(both[0], expected) < nothing);
    }
}

TEST_CASE("only the tracks with an amount get memory, once, and the others go past")
{
    const auto needed = [](const Song& song) {
        EffectRack rack{sampleRate, mostFrames};
        const auto takes = [&] {
            const std::size_t before = allocationsOnThisThread();
            rack.makeRoomFor(song);
            return allocationsOnThisThread() - before;
        };
        const std::size_t atFirst = takes();
        return atFirst - takes(); // The second time, it only looks through the song.
    };
    Song song = songWith(hall);
    const std::size_t ofOne = needed(song);
    CHECK(ofOne > 0);
    CHECK(needed(onSend(song)) == 0);
    song.tracks[7].sends[0] = Volume{1};
    CHECK(needed(song) == 2 * ofOne);

    // A track without its memory stays as it is.
    EffectRack rack{sampleRate, mostFrames};
    TrackBuffers buffers{mostFrames}, silence{mostFrames};
    const TrackBlocks tracks = buffers.blocks(mostFrames);
    std::ranges::fill(tracks[0].left, 0.1f);
    rack.filter(tracks, silence.blocks(mostFrames), rackOf(song), std::nullopt, step);
    CHECK(std::ranges::all_of(tracks[0].left, [](float sample) { return sample == 0.1f; }));
    CHECK(rack.isSilent());
}

TEST_CASE("a delay and a reverb on Insert give the same samples in blocks of any size")
{
    constexpr int frames = 30000;
    Song song = songWith(echo, 70);
    song.effects[1] = hall;
    song.effects[2] = Eq{};
    std::get<Eq>(song.effects[2]).bands[1].gain = EqGain{12};
    song.effects[3] = hall;
    song.effectsTurnedAround[1] = true;
    song.effectGoals[3] = ToGroup{1};
    song.tracks[0].sends[1] = song.tracks[0].sends[3] = song.tracks[4].sends[2] = Volume{40};
    song.tracks[0].sends[2] = song.tracks[4].sends[1] = Volume{90};
    REQUIRE(findProblem(song) == std::nullopt);
    const Sound expected = heard(song, frames, 480);
    CHECK(loudestSample(expected) > 0.01f);
    for (const int size : {7, 64, 501})
        CHECK(furthestApart(heard(song, frames, size), expected) == 0);
}

TEST_CASE("a ducked delay or reverb on Insert gives the same samples after a fresh start in blocks of any size")
{
    constexpr int frames = 16000;
    Delay duckedEcho = echo;
    duckedEcho.duck = DuckAmount{50};
    Reverb duckedHall = hall;
    duckedHall.duck = DuckAmount{50};
    const auto render = [&](const Song& song, int mostInBlock) {
        Mixer mixer{sampleRate, mostFrames, Limiting::byCaller};
        mixer.makeRoomFor(song);
        mixer.startAfresh();
        TrackBuffers buffers{mostFrames}, silence{mostFrames};
        Sound left(static_cast<std::size_t>(frames)), right(left.size());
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
            mixer.mix(settings, tracks, silence.blocks(count), StereoBlock{left, right}.part(done, count));
        }
        return left;
    };
    for (const Effect& effect : {Effect{duckedEcho}, Effect{duckedHall}}) {
        CAPTURE(effect.index());
        const Song song = songWith(effect, 100);
        const Sound expected = render(song, 512);
        CHECK(loudestSample(expected) > 0.01f);
        for (const int size : {1, 37, 441}) {
            CAPTURE(size);
            CHECK(furthestApart(render(song, size), expected) == 0);
        }
    }
}

TEST_CASE("the echoes of the song before end on their own tracks, and the next song has nothing of them")
{
    EffectRack rack{sampleRate, mostFrames};
    const Song song = songWith(hall);
    rack.makeRoomFor(song);
    TrackBuffers buffers{mostFrames}, others{mostFrames};
    const TrackBlocks tracks = buffers.blocks(mostFrames), earlier = others.blocks(mostFrames);
    Sound left(mostFrames), right(mostFrames);
    const auto play = [&](bool isSounding, int start) {
        for (const TrackBlocks& blocks : {tracks, earlier})
            for (const StereoBlock& track : blocks)
                track.clear();
        for (int frame = 0; isSounding && frame < mostFrames; ++frame)
            tracks[0].left[static_cast<std::size_t>(frame)] = toneOf(0, start + frame);
        rack.filter(tracks, earlier, rackOf(song), std::nullopt, step);
        rack.addTo({left, right}, tracks, rackOf(song), step);
    };
    for (int block = 0; block < 10; ++block)
        play(true, block * mostFrames);
    play(false, 0);
    const float rings = tracks[0].left.back(), loudest = tracks[0].loudest();
    CHECK(loudest > 0.001f);
    CHECK(rack.isRingingInTracks());

    Sound last(static_cast<std::size_t>(shortFadeFrames(sampleRate))), lastRight(last.size());
    SUBCASE("another song")
    {
        rack.leaveSong({last, lastRight}, 0.5f, {0.5f, 1, 1, 1});
        CHECK_FALSE(rack.isRinging());
        CHECK_FALSE(rack.isSilent());
        play(false, 0);
        CHECK(tracks[0].loudest() == 0);
        CHECK(std::abs(earlier[0].left.front() - rings / 4) < loudest / 20);
        CHECK(earlier[0].loudest() > 0);
        CHECK(earlier[0].left.back() == 0);
        CHECK(earlier[1].loudest() == 0);
    }
    SUBCASE("a new start")
    {
        rack.end({last, lastRight});
        CHECK(rack.isRingingInTracks());
        play(false, 0);
        CHECK(tracks[0].loudest() > 0);
        CHECK(tracks[0].left.back() == 0);
    }
    CHECK(loudestSample(last) == 0);
    CHECK(rack.isSilent());
}

TEST_CASE("one that is switched off rings out, and nothing new goes in")
{
    EffectRack rack{sampleRate, mostFrames};
    Song song = songWith(echo);
    rack.makeRoomFor(song);
    TrackBuffers buffers{mostFrames}, silence{mostFrames};
    Sound left(mostFrames), right(mostFrames);
    const auto loudestAfter = [&](float level) {
        const TrackBlocks tracks = buffers.blocks(mostFrames);
        for (const StereoBlock& track : tracks)
            track.clear();
        std::ranges::fill(tracks[0].left, level);
        rack.filter(tracks, silence.blocks(mostFrames), rackOf(song), std::nullopt, step);
        rack.addTo({left, right}, tracks, rackOf(song), step);
        float most = 0;
        for (const float sample : tracks[0].left)
            most = std::max(most, std::abs(sample - level));
        return most;
    };
    loudestAfter(0.1f);
    std::get<Delay>(song.effects[0]).isOn = false;
    loudestAfter(0); // The way to it closes.
    float echoes = 0;
    for (int block = 0; block < 12; ++block) // One step later.
        echoes = std::max(echoes, loudestAfter(0));
    CHECK(echoes > 0.01f);
    for (int block = 0; block < 2000 && !rack.isSilent(); ++block)
        loudestAfter(0);
    REQUIRE(rack.isSilent());
    for (int block = 0; block < 24; ++block)
        CHECK(loudestAfter(0.1f) == 0);
}
