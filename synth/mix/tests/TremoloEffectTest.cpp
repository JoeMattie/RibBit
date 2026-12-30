#include "synth/mix/TremoloEffect.h"

#include "core/playback/Sequencer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Amounts = TremoloEffect::Amounts;
using Sound = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.
constexpr int wave = 2 * step;
constexpr int shortestTurn = 288; // 6 ms, up or down.
constexpr int longestJump = 192;  // 4 ms, for as much as from whole to silent.
constexpr int untilRest = 9600;   // 0.2 s of silence.

constexpr Tremolo soft{.depth = TremoloDepth{100}, .stereo = TremoloStereo{0}};
constexpr Tremolo hard{.depth = TremoloDepth{100}, .shape = TremoloShape{100}, .stereo = TremoloStereo{0}};

Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

/// The pattern in the first row ends before this step.
Song songOfSteps(int count)
{
    Song song = songWithFourPatterns();
    if (count < stepCount)
        slotIn(song, 0, {0, count}) = PatternBreak{};
    return song;
}

struct Stereo {
    Sound left;
    Sound right;

    friend bool operator==(const Stereo&, const Stereo&) = default;
};

/// Lets a steady level of 1 go through a tremolo while a song without notes plays or stands still. So what comes out is
/// the gain of each side.
struct Playing {
    explicit Playing(const Tremolo& tremolo, Song songToPlay = songWithFourPatterns(), bool plays = true,
        PlayDirection direction = PlayDirection::forwards)
        : song(std::move(songToPlay)), settings(asHeard(tremolo))
    {
        sequencer.setDirection(direction);
        if (plays)
            sequencer.play({0, direction == PlayDirection::forwards ? 0 : stepCount - 1});
    }

    Stereo play(int frames, int mostFrames = 512)
    {
        Stereo sound;
        while (static_cast<int>(sound.left.size()) < frames)
            playSlice(sound, std::min(mostFrames, frames - static_cast<int>(sound.left.size())));
        return sound;
    }

    /// As the player does it: a step begins only with a slice.
    void playSlice(Stereo& sound, int mostFrames)
    {
        events.clear();
        const std::uint32_t stepsBefore = sequencer.stepsStarted();
        sequencer.carryOutRequests(song, events);
        const bool isPlaying = sequencer.state() == PlayState::playing;
        const std::int64_t due = isPlaying ? sequencer.framesLeftInStep(song) : 0;
        const int frames = due == 0 ? mostFrames : static_cast<int>(std::min<std::int64_t>(mostFrames, due));
        sequencer.render(song, frames, events);
        if (sequencer.stepsStarted() != stepsBefore)
            stepStarts.push_back(framesPlayed);
        framesPlayed += frames;

        const TrackBlocks tracks = buffers.blocks(frames);
        for (const StereoBlock& track : tracks)
            for (const auto side : {track.left, track.right})
                std::ranges::fill(side, level);
        const auto place = sequencer.state() == PlayState::playing
            ? std::optional(sequencer.placeSince(song, frames))
            : std::nullopt;
        const std::size_t allocations = allocationsOnThisThread();
        effect.follow(settings, amounts, sequencer.stepLength(song));
        effect.letThrough(tracks, place);
        CHECK(allocationsOnThisThread() == allocations);
        sound.left.insert(sound.left.end(), tracks[0].left.begin(), tracks[0].left.end());
        sound.right.insert(sound.right.end(), tracks[0].right.begin(), tracks[0].right.end());
    }

    Song song;
    HeardTremolo settings;
    Amounts amounts = allTracks(1);
    float level = 1;
    Sequencer sequencer{sampleRate};
    TremoloEffect effect{sampleRate};
    TrackBuffers buffers{512};
    std::vector<NoteEvent> events;
    std::vector<int> stepStarts;
    int framesPlayed = 0;
};

/// The frames at which the sound is at its loudest again.
std::vector<int> topsIn(const Sound& sound)
{
    std::vector<int> tops;
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        if (sound[frame] > 0.9999f && (frame == 0 || sound[frame - 1] <= 0.9999f))
            tops.push_back(static_cast<int>(frame));
    return tops;
}

float steepest(const Sound& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

float steepest(const Stereo& sound)
{
    return std::max(steepest(sound.left), steepest(sound.right));
}

Sound part(const Sound& sound, int from, int count)
{
    return {sound.begin() + from, sound.begin() + from + count};
}

void add(Stereo& sound, const Stereo& more)
{
    sound.left.insert(sound.left.end(), more.left.begin(), more.left.end());
    sound.right.insert(sound.right.end(), more.right.begin(), more.right.end());
}

float furthestApart(const Sound& one, const Sound& other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

double average(const Sound& sound)
{
    return std::accumulate(sound.begin(), sound.end(), 0.0) / static_cast<double>(sound.size());
}

} // namespace

TEST_CASE("a new tremolo is loud when each second step begins, and swings evenly between")
{
    const Stereo sound = Playing(Tremolo{}).play(4 * wave);
    for (const int start : {0, wave, 2 * wave}) {
        CHECK(sound.left[start] == 1);
        CHECK(sound.left[start + wave / 2] == doctest::Approx(0.4));
        CHECK(sound.left[start + wave / 4] == doctest::Approx(0.7).epsilon(0.001));
        CHECK(std::ranges::is_sorted(part(sound.left, start, wave / 2), std::greater{}));
    }
    Sound backwards = part(sound.left, wave, wave + 1);
    std::ranges::reverse(backwards);
    CHECK(furthestApart(backwards, part(sound.left, wave, wave + 1)) < 0.0001f);
    CHECK(sound.right[0] > 0.85f); // The other side is on its way up then, so no beginning of a sound is lost.
    CHECK(std::ranges::is_sorted(part(sound.right, wave, wave * 15 / 100)));
}

TEST_CASE("the tremolo hears each setting of the song")
{
    const HeardTremolo heard = asHeard(Tremolo{.sync = false,
        .steps = TremoloSteps{3},
        .speed = TremoloSpeed{47},
        .depth = TremoloDepth{12},
        .shape = TremoloShape{34},
        .stereo = TremoloStereo{56},
        .isOn = false});
    CHECK((heard
        == HeardTremolo{.sync = false,
            .steps = TremoloSteps{3},
            .speed{4.7f},
            .depth{12},
            .shape{34},
            .stereo{56},
            .isOn = false}));
}

TEST_CASE("Depth goes from the exact samples to silence between the waves")
{
    Tremolo tremolo{.shape = TremoloShape{50}};
    tremolo.depth = TremoloDepth{0};
    CHECK((Playing(tremolo).play(2 * wave) == Stereo{Sound(2 * wave, 1.0f), Sound(2 * wave, 1.0f)}));
    tremolo.depth = TremoloDepth{50};
    CHECK(Playing(tremolo).play(wave).left[wave / 2] == doctest::Approx(0.5));
    tremolo.depth = TremoloDepth{100};
    CHECK(Playing(tremolo).play(wave).left[wave / 2] == 0);
}

TEST_CASE("Shape goes from round to a hard on and off, and is as long loud as quiet")
{
    for (const int percent : {0, 30, 80, 100}) {
        CAPTURE(percent);
        Tremolo tremolo = soft;
        tremolo.shape = TremoloShape{percent};
        const Sound sound = part(Playing(tremolo).play(3 * wave).left, wave, wave);
        CHECK(average(sound) == doctest::Approx(0.5).epsilon(0.001));
        const int turn = std::max(shortestTurn, wave / 2 * (100 - percent) / 100);
        const int flat = wave / 2 - turn;
        CHECK(std::ranges::count(part(sound, 0, flat + 1), 1.0f) == flat + 1);
        CHECK(sound[flat + turn / 2] == doctest::Approx(0.5).epsilon(0.001));
        CHECK(std::ranges::count(part(sound, wave / 2, flat + 1), 0.0f) == flat + 1);
        CHECK(sound[wave - turn / 2] == doctest::Approx(0.5).epsilon(0.001));
        CHECK(sound[wave - turn / 20] < 1); // All the way up only when the next wave begins.
    }
}

TEST_CASE("with Stereo, the right side comes later than the left one, until one is loud when the other is quiet")
{
    for (const int shape : {0, 40, 100}) {
        CAPTURE(shape);
        Tremolo tremolo = soft;
        tremolo.shape = TremoloShape{shape};
        const auto playedAt = [&](int percent) {
            tremolo.stereo = TremoloStereo{percent};
            return Playing(tremolo).play(4 * wave);
        };
        const Stereo together = playedAt(0);
        CHECK(together.left == together.right);
        for (const int percent : {30, 50, 80, 100}) {
            CAPTURE(percent);
            const Stereo apart = playedAt(percent);
            const int later = wave / 2 * percent / 100;
            CHECK(furthestApart(part(apart.right, wave + later, wave), part(apart.left, wave, wave)) < 0.0001f);
        }
        const Stereo opposite = playedAt(100);
        CHECK(opposite.left == together.left);
        for (int frame = 0; frame < wave; frame += 100)
            CHECK(opposite.left[wave + frame] + opposite.right[wave + frame] == doctest::Approx(1));
    }
}

TEST_CASE("a sound on the beat has its beginning on both sides at every Shape, with Stereo up to 50%")
{
    constexpr int beginning = 960; // 20 ms.
    for (const int stereo : {30, 50}) {
        CAPTURE(stereo);
        float roundOnBeat = 0;
        for (int shape = 0; shape <= 100; shape += 10) {
            CAPTURE(shape);
            Tremolo tremolo = soft;
            tremolo.shape = TremoloShape{shape};
            tremolo.stereo = TremoloStereo{stereo};
            const Stereo sound = Playing(tremolo).play(2 * wave);
            if (shape == 0)
                roundOnBeat = sound.right[0];
            for (const int start : {0, wave}) {
                CHECK(sound.left[start] == 1);
                CHECK(average(part(sound.left, start, beginning)) > 0.9);
                CHECK(sound.right[start] >= roundOnBeat - 0.0001f); // A round one is still on its way up there.
                CHECK(std::ranges::min(part(sound.right, start, beginning)) == sound.right[start]);
                if (shape >= stereo)
                    CHECK(std::ranges::count(part(sound.right, start, beginning), 1.0f) == beginning);
            }
        }
        CHECK(roundOnBeat == doctest::Approx(stereo == 50 ? 0.5 : 0.784));
    }
}

TEST_CASE("backwards, each wave has the same form as forwards, from the beginning of its first step on")
{
    for (const int shape : {0, 40, 100})
        for (const int stereo : {0, 30, 100}) {
            CAPTURE(shape);
            CAPTURE(stereo);
            Tremolo tremolo = soft;
            tremolo.shape = TremoloShape{shape};
            tremolo.stereo = TremoloStereo{stereo};
            const Stereo forwards = Playing(tremolo).play(4 * wave);
            const Stereo backwards =
                Playing(tremolo, songWithFourPatterns(), true, PlayDirection::backwards).play(4 * wave);
            const int start = wave + step; // Step 32 comes first, and a wave has begun two steps after step 31.
            CHECK(furthestApart(part(backwards.left, start, 2 * wave), part(forwards.left, wave, 2 * wave)) < 0.001f);
            CHECK(furthestApart(part(backwards.right, start, 2 * wave), part(forwards.right, wave, 2 * wave)) < 0.001f);
        }
}

TEST_CASE("Speed counts the steps, and each pattern begins a wave")
{
    const auto tops = [](int steps) {
        Tremolo tremolo = soft;
        tremolo.steps = TremoloSteps{steps};
        const Sound sound = Playing(tremolo, songOfSteps(6)).play(12 * step).left;
        std::vector<int> loud;
        for (int number = 0; number < 12; ++number)
            if (sound[number * step] == 1)
                loud.push_back(number);
        return loud;
    };
    CHECK(tops(3) == std::vector{0, 3, 6, 9});
    CHECK(tops(4) == std::vector{0, 4, 6, 10});
    CHECK(tops(16) == std::vector{0, 6});
}

TEST_CASE("a wave begins after each length in the list, on its exact sample at any tempo, with and without the song")
{
    for (const int tempo : {60, 120, 137})
        for (int place = 0; place < TremoloSteps::count; ++place)
            for (const bool plays : {true, false}) {
                Tremolo tremolo = hard;
                tremolo.steps = TremoloSteps::at(place);
                CAPTURE(tempo);
                CAPTURE(tremolo.steps.inSteps());
                CAPTURE(plays);
                Song song = songWithFourPatterns();
                song.tempo = Tempo{tempo};
                const double stepFrames = framesPerStep(song.tempo, sampleRate);
                constexpr int steps = 4;
                const auto tops = topsIn(Playing(tremolo, song, plays).play(static_cast<int>(steps * stepFrames)).left);
                const double length = tremolo.steps.of(stepFrames);
                const auto waves = static_cast<std::size_t>(
                    (steps * TremoloSteps::twelfthsInStep + tremolo.steps.twelfths() - 1) / tremolo.steps.twelfths());
                // The next one is already loud a moment before it begins.
                REQUIRE((tops.size() == waves || tops.size() == waves + 1));
                for (std::size_t number = 0; number < waves; ++number)
                    CHECK(std::abs(tops[number] - static_cast<double>(number) * length) <= 5);
            }
}

TEST_CASE("without Sync, Speed counts the time, whatever the tempo is")
{
    Tremolo tremolo = hard;
    tremolo.sync = false;
    tremolo.speed = TremoloSpeed{25};
    for (const bool plays : {true, false})
        for (const int tempo : {60, 120, 240}) {
            CAPTURE(plays);
            CAPTURE(tempo);
            Song song = songOfSteps(stepCount);
            song.tempo = Tempo{tempo};
            const auto tops = topsIn(Playing(tremolo, song, plays).play(60000).left);
            REQUIRE(tops.size() == 4);
            for (std::size_t number = 0; number < tops.size(); ++number)
                CHECK(std::abs(tops[number] - 19200 * static_cast<int>(number)) <= 5);
        }
}

TEST_CASE("without Sync, the wave goes on while Speed slides")
{
    Tremolo tremolo = soft;
    tremolo.sync = false;
    tremolo.speed = TremoloSpeed{20};
    Playing playing(tremolo);
    playing.play(24 * step);
    Stereo sliding; // From 2 to 20 Hz in the time of four steps, late in the pattern.
    for (int speed = 21; speed <= 200; ++speed) {
        playing.settings.speed = {static_cast<float>(speed) / 10, true};
        add(sliding, playing.play(4 * step / 180));
    }
    CHECK(topsIn(sliding.left).size() == 6); // One at the start, and 11 Hz on average for half a second.
    CHECK(steepest(sliding) < 1.6f / 1200);  // As in a wave of 20 Hz.
}

TEST_CASE("it is loud at the moment in which a step is heard, with shuffle, at half speed and after a new tempo")
{
    Tremolo tremolo = soft;
    for (const TremoloSteps length : {TremoloSteps{1}, TremoloSteps{1, 3}})
        for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards}) {
            CAPTURE(length.inSteps());
            tremolo.steps = length;
            Playing playing(tremolo, songWithFourPatterns(), true, direction);
            playing.song.shuffle = Shuffle{100};
            Stereo sound = playing.play(2 * step);
            playing.sequencer.setHalfSpeed(true);
            add(sound, playing.play(5 * step));
            playing.song.tempo = Tempo{97};
            playing.song.shuffle = Shuffle{30};
            add(sound, playing.play(5 * step));
            REQUIRE(playing.stepStarts.size() > 5);
            const bool isForwards = direction == PlayDirection::forwards;
            CHECK(playing.stepStarts[1] == (isForwards ? step + step / 2 : step / 2)); // Late by the shuffle.
            for (const int start : playing.stepStarts)
                CHECK(sound.left[start] == doctest::Approx(1).epsilon(0.001));
        }
}

TEST_CASE("a place in the song sounds the same in the next round, after a jump and after a new Play")
{
    Tremolo tremolo = hard;
    tremolo.steps = TremoloSteps{8};
    tremolo.stereo = TremoloStereo{40};
    Playing playing(tremolo, songOfSteps(16));
    const Stereo first = playing.play(16 * step);
    CHECK(playing.play(16 * step) == first);

    const auto isAsFirst = [&](const Stereo& sound, int from) {
        const int begin = from * step + longestJump;
        return part(sound.left, longestJump, step) == part(first.left, begin, step)
            && part(sound.right, longestJump, step) == part(first.right, begin, step);
    };
    playing.play(2 * step + 100);
    playing.sequencer.jumpTo({0, 13});
    playing.play(step - 100); // The step ends before the jump.
    CHECK(isAsFirst(playing.play(2 * step), 13));

    playing.sequencer.stop();
    playing.play(100);
    playing.sequencer.play({0, 5});
    CHECK(isAsFirst(playing.play(2 * step), 5));
}

TEST_CASE("blocks of any size give exactly the same samples, also after Stop and with keys")
{
    std::mt19937 dice(1);
    for (Tremolo tremolo : {hard, Tremolo{.steps = TremoloSteps{4, 3}, .speed = TremoloSpeed{47}}})
        for (const bool sync : {true, false}) {
            tremolo.sync = sync;
            Song song = songOfSteps(7);
            song.tempo = Tempo{97};
            song.shuffle = Shuffle{37};
            const auto playAll = [&](auto&& nextSize) {
                Playing playing(tremolo, song);
                Stereo sound;
                const auto playFor = [&](int frames) {
                    const int end = static_cast<int>(sound.left.size()) + frames;
                    while (static_cast<int>(sound.left.size()) < end)
                        playing.playSlice(sound, std::min(nextSize(), end - static_cast<int>(sound.left.size())));
                };
                playFor(70001);
                playing.sequencer.stop();
                playFor(20003);
                playing.level = 0;
                playFor(untilRest + 77);
                playing.level = 1;
                playFor(20011);
                return sound;
            };
            const Stereo sound = playAll([] { return 512; });
            CHECK(playAll([] { return 1; }) == sound);
            CHECK(playAll([] { return 64; }) == sound);
            CHECK(playAll([&] { return 1 + static_cast<int>(dice() % 500); }) == sound);
        }
}

TEST_CASE("after Stop, the wave goes on from where it is")
{
    for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards})
        for (const int percent : {0, 100}) {
            CAPTURE(percent);
            Tremolo tremolo = soft;
            tremolo.shape = TremoloShape{percent};
            const Stereo whole = Playing(tremolo, songWithFourPatterns(), true, direction).play(5 * wave);
            Playing playing(tremolo, songWithFourPatterns(), true, direction);
            Stereo sound = playing.play(wave + 1000);
            playing.sequencer.stop();
            add(sound, playing.play(4 * wave - 1000));
            CHECK(furthestApart(sound.left, whole.left) < 0.001f);
        }
}

TEST_CASE("the wave goes on when the song ends, also in the export")
{
    Tremolo tremolo = soft;
    tremolo.steps = TremoloSteps{5}; // The song ends in the middle of a wave.
    Playing playing(tremolo, songOfSteps(8));
    playing.sequencer.setOptions({.loopPattern = false, .repeatSong = false});
    const Stereo sound = playing.play(15 * step);
    REQUIRE(playing.sequencer.state() != PlayState::playing);
    CHECK(sound.left[10 * step] == doctest::Approx(1).epsilon(0.001));
    CHECK(sound.left[25 * step / 2] == doctest::Approx(0).epsilon(0.001));
    CHECK(steepest(sound) < 1.6f / (5 * step / 2));
}

TEST_CASE("while the song stands still, the wave goes on at its tempo, and a key after a silence begins a new one")
{
    for (const bool isSlow : {false, true}) {
        CAPTURE(isSlow);
        const int length = isSlow ? 2 * wave : wave;
        Playing playing(soft, songWithFourPatterns(), false);
        playing.sequencer.setHalfSpeed(isSlow);
        playing.level = 0;
        playing.play(12345);
        CHECK(playing.effect.isAtRest());
        playing.level = 1;
        const Sound first = playing.play(3 * length + length / 2).left;
        CHECK(!playing.effect.isAtRest());
        for (int number = 0; number < 3; ++number) {
            CHECK(first[number * length] == doctest::Approx(1));
            CHECK(first[number * length + length / 2] == doctest::Approx(0).epsilon(0.001));
        }
        playing.level = 0;
        playing.play(untilRest);
        CHECK(playing.effect.isAtRest());
        playing.level = 1;
        CHECK(playing.play(length).left == part(first, 0, length));
    }
}

TEST_CASE("a pause between quick keys does not begin a new wave")
{
    Playing playing(soft, songWithFourPatterns(), false);
    const Sound whole = Playing(soft, songWithFourPatterns(), false).play(3 * wave).left;
    playing.play(1000);
    playing.level = 0;
    playing.play(untilRest - 1);
    playing.level = 1;
    CHECK(furthestApart(playing.play(wave).left, part(whole, 1000 + untilRest - 1, wave)) < 0.001f);
}

TEST_CASE("a step without a length does not take the wave away")
{
    for (const double broken : {0.0, -1.0, std::numeric_limits<double>::quiet_NaN()}) {
        CAPTURE(broken);
        Playing playing(Tremolo{}, songWithFourPatterns(), false);
        for (const double stepFrames : {broken, static_cast<double>(step)}) {
            const TrackBlocks tracks = playing.buffers.blocks(512);
            for (const auto side : {tracks[0].left, tracks[0].right})
                std::ranges::fill(side, 1.0f);
            playing.effect.follow(playing.settings, playing.amounts, stepFrames);
            playing.effect.letThrough(tracks, std::nullopt);
            for (const auto side : {tracks[0].left, tracks[0].right})
                CHECK(std::ranges::all_of(side, [](float gain) { return gain > 0.39f && gain < 1.01f; }));
        }
    }
}

TEST_CASE("only the tracks that go through count as sound")
{
    Playing playing(soft, songWithFourPatterns(), false);
    playing.amounts = {};
    playing.amounts[3] = {1.0f};
    const auto playFrames = [&](float levelOfFourth) {
        const TrackBlocks tracks = playing.buffers.blocks(512);
        for (const StereoBlock& track : tracks)
            for (const auto side : {track.left, track.right})
                std::ranges::fill(side, 1.0f);
        for (const auto side : {tracks[3].left, tracks[3].right})
            std::ranges::fill(side, levelOfFourth);
        playing.effect.follow(playing.settings, playing.amounts, step);
        playing.effect.letThrough(tracks, std::nullopt);
        return tracks[3].left[0];
    };
    for (int block = 0; block < 21; ++block)
        playFrames(0);
    CHECK(playing.effect.isAtRest());
    CHECK(playFrames(1) == 1);
    CHECK(!playing.effect.isAtRest());
}

TEST_CASE("nothing that happens makes the sound jump")
{
    std::mt19937 dice(1);
    const auto upTo = [&](int highest) { return static_cast<int>(dice() % static_cast<unsigned>(highest + 1)); };
    Playing playing(hard, songOfSteps(13));
    Stereo sound;
    for (int change = 0; change < 400; ++change) {
        switch (upTo(5)) {
        case 0: playing.sequencer.jumpTo({0, upTo(12)}); break;
        case 1: playing.sequencer.stop(); break;
        case 2: playing.song.tempo = Tempo{Tempo::lowest + upTo(200)}; break;
        case 3: playing.song.shuffle = Shuffle{upTo(100)}; break;
        case 4:
            playing.settings = asHeard(Tremolo{.sync = upTo(1) == 1,
                .steps = TremoloSteps::at(upTo(TremoloSteps::count - 1)),
                .speed = TremoloSpeed{TremoloSpeed::lowest + upTo(195)},
                .depth = TremoloDepth{upTo(100)},
                .shape = TremoloShape{upTo(100)},
                .stereo = TremoloStereo{upTo(100)}});
            break;
        default: playing.sequencer.play({0, upTo(12)}); break;
        }
        add(sound, playing.play(1 + upTo(2 * step)));
    }
    CHECK(steepest(sound) < 1.01f / longestJump);
}

TEST_CASE("the amount of a track says how much of it goes through, and the others keep their exact samples")
{
    Playing playing(Tremolo{.depth = TremoloDepth{100}, .stereo = TremoloStereo{100}});
    playing.amounts = {};
    playing.amounts[0] = {0.5f};
    const TrackBlocks tracks = playing.buffers.blocks(64);
    playing.sequencer.render(playing.song, 64, playing.events);
    for (std::size_t track = 0; track < tracks.size(); ++track)
        for (const auto side : {tracks[track].left, tracks[track].right})
            std::ranges::fill(side, 0.1f * static_cast<float>(track + 1));
    tracks[1].left[5] = std::numeric_limits<float>::infinity(); // Also what is broken already.
    playing.effect.follow(playing.settings, playing.amounts, step);
    playing.effect.letThrough(tracks, playing.sequencer.placeSince(playing.song, 64));
    CHECK(tracks[0].left[0] == doctest::Approx(0.1));
    CHECK(tracks[0].right[0] == doctest::Approx(0.05));
    CHECK(tracks[1].left[5] == std::numeric_limits<float>::infinity());
    tracks[1].left[5] = 0.2f;
    for (std::size_t track = 1; track < tracks.size(); ++track)
        for (const auto side : {tracks[track].left, tracks[track].right})
            CHECK(std::ranges::count(side, 0.1f * static_cast<float>(track + 1)) == 64);
}

TEST_CASE("the tracks leave it in 20 ms, and come back to where it is then")
{
    Tremolo slow = soft;
    slow.steps = TremoloSteps{16};
    Playing playing(slow);
    playing.play(5 * step);
    playing.amounts = allTracks(0);
    const Stereo leaving = playing.play(step);
    CHECK(leaving.left[960] == 1);
    CHECK(steepest(leaving) < 1.0f / 900);
    CHECK(!playing.effect.hasTracks());
    playing.amounts = allTracks(1);
    const Stereo coming = playing.play(step);
    CHECK(steepest(coming) < 1.0f / 900);
    CHECK(coming.left.back() == Playing(slow).play(7 * step).left.back());
}

TEST_CASE("a broken sample becomes silence and stays alone")
{
    constexpr float noNumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    for (const bool plays : {true, false})
        for (const int depth : {0, 100})
            for (const float broken : {noNumber, infinite, -infinite}) {
                Playing playing(Tremolo{.depth = TremoloDepth{depth}}, songWithFourPatterns(), plays);
                const TrackBlocks tracks = playing.buffers.blocks(64);
                playing.sequencer.render(playing.song, 64, playing.events);
                for (const StereoBlock& track : tracks)
                    for (const auto side : {track.left, track.right})
                        std::ranges::fill(side, 0.5f);
                tracks[2].left[10] = broken;
                playing.effect.follow(playing.settings, playing.amounts, step);
                const auto place = plays ? std::optional(playing.sequencer.placeSince(playing.song, 64)) : std::nullopt;
                playing.effect.letThrough(tracks, place);
                CHECK(tracks[2].left[10] == 0);
                CHECK(tracks[2].right[10] == tracks[1].right[10]);
                CHECK(tracks[2].left[11] == tracks[1].left[11]);
                CHECK(tracks[1].left[10] > 0.49f);
            }
}

TEST_CASE("a setting that is no number or out of range counts as the nearest one")
{
    const float noNumber = std::numeric_limits<float>::quiet_NaN();
    for (const bool sync : {true, false}) {
        Playing broken(Tremolo{});
        broken.settings = {.sync = sync,
            .steps = TremoloSteps{1},
            .speed{-3},
            .depth{1000},
            .shape{noNumber},
            .stereo{101}};
        Playing right(Tremolo{.sync = sync,
            .steps = TremoloSteps{1},
            .speed = TremoloSpeed{TremoloSpeed::lowest},
            .depth = TremoloDepth{100},
            .shape = TremoloShape{0},
            .stereo = TremoloStereo{100}});
        CHECK((broken.play(2 * wave) == right.play(2 * wave)));
    }
}

TEST_CASE("Steps Off is bit-identical to wave tremolo even when step levels and pattern length are customized")
{
    const Tremolo baseline{.steps = TremoloSteps{2},
        .depth = TremoloDepth{85},
        .shape = TremoloShape{35},
        .stereo = TremoloStereo{60}};
    Tremolo customized = baseline;
    customized.useSteps = false;
    customized.patternLength = TremoloPatternLength::of12;
    customized.stepLevels.fill(TremoloStepLevel{0});
    customized.stepLevels[0] = TremoloStepLevel{100};

    CHECK((Playing(customized).play(4 * wave) == Playing(baseline).play(4 * wave)));
    CHECK((Playing(customized, songWithFourPatterns(), false).play(3 * wave)
        == Playing(baseline, songWithFourPatterns(), false).play(3 * wave)));
}

TEST_CASE("with Steps on, each step plays its level scaled by Depth and Speed sets one step")
{
    Tremolo tremolo{};
    tremolo.useSteps = true;
    tremolo.steps = TremoloSteps{1};
    tremolo.depth = TremoloDepth{100};
    tremolo.shape = TremoloShape{100};
    tremolo.stereo = TremoloStereo{0};

    const Stereo full = Playing(tremolo).play(16 * step);
    CHECK(full.left == full.right);
    for (int index = 0; index < 16; ++index) {
        CAPTURE(index);
        const float expected = static_cast<float>(defaultTremoloStepLevels[static_cast<std::size_t>(index)].value()) / 100.0f;
        CHECK(full.left[index * step + step / 2] == doctest::Approx(expected).epsilon(0.001));
    }

    // Depth = 0% passes exact samples; Depth = 50% dips quiet steps halfway.
    tremolo.depth = TremoloDepth{0};
    CHECK((Playing(tremolo).play(4 * step) == Stereo{Sound(4 * step, 1.0f), Sound(4 * step, 1.0f)}));
    tremolo.depth = TremoloDepth{50};
    const Sound halfDepth = Playing(tremolo).play(4 * step).left;
    CHECK(halfDepth[0 * step + step / 2] == doctest::Approx(1.0));
    CHECK(halfDepth[1 * step + step / 2] == doctest::Approx(0.5));
    CHECK(halfDepth[3 * step + step / 2] == doctest::Approx(0.75));

    // Half-step runs double-time; 2-step runs half-time.
    tremolo.depth = TremoloDepth{100};
    tremolo.steps = TremoloSteps{1, 2};
    const Sound doubleTime = Playing(tremolo).play(4 * step).left;
    CHECK(doubleTime[0 * (step / 2) + step / 4] == doctest::Approx(1.0));
    CHECK(doubleTime[1 * (step / 2) + step / 4] == doctest::Approx(0.0));
    CHECK(doubleTime[3 * (step / 2) + step / 4] == doctest::Approx(0.5));

    tremolo.steps = TremoloSteps{2};
    const Sound halfTime = Playing(tremolo).play(8 * step).left;
    CHECK(halfTime[0 * (2 * step) + step] == doctest::Approx(1.0));
    CHECK(halfTime[1 * (2 * step) + step] == doctest::Approx(0.0));
    CHECK(halfTime[3 * (2 * step) + step] == doctest::Approx(0.5));

    // Unsynced Hz sets step rate directly regardless of tempo.
    tremolo.sync = false;
    tremolo.speed = TremoloSpeed{40}; // 4 Hz -> 12000 frames per step at 48 kHz.
    constexpr int hzStep = 12000;
    const Sound unsynced = Playing(tremolo).play(4 * hzStep).left;
    CHECK(unsynced[0 * hzStep + hzStep / 2] == doctest::Approx(1.0));
    CHECK(unsynced[1 * hzStep + hzStep / 2] == doctest::Approx(0.0));
    CHECK(unsynced[2 * hzStep + hzStep / 2] == doctest::Approx(1.0));
    CHECK(unsynced[3 * hzStep + hzStep / 2] == doctest::Approx(0.5));
}

TEST_CASE("with Steps on, pattern lengths 4, 8, 12, and 16 loop at the chosen length")
{
    for (const TremoloPatternLength length :
        {TremoloPatternLength::of4, TremoloPatternLength::of8, TremoloPatternLength::of12, TremoloPatternLength::of16}) {
        const int count = stepCountOf(length);
        CAPTURE(count);
        Tremolo tremolo{};
        tremolo.useSteps = true;
        tremolo.steps = TremoloSteps{1};
        tremolo.depth = TremoloDepth{100};
        tremolo.shape = TremoloShape{100};
        tremolo.stereo = TremoloStereo{0};
        tremolo.patternLength = length;
        for (std::size_t index = 0; index < tremoloStepCount; ++index)
            tremolo.stepLevels[index] = TremoloStepLevel{static_cast<int>(index * 6)};

        const Sound sound = Playing(tremolo).play(2 * count * step).left;
        for (int s = 0; s < 2 * count; ++s) {
            const float expected = static_cast<float>((s % count) * 6) / 100.0f;
            CHECK(sound[s * step + step / 2] == doctest::Approx(expected).epsilon(0.001));
        }
    }
}

TEST_CASE("with Steps on, Shape interpolates smoothly from rounded swells to tight click-free gate edges")
{
    Tremolo tremolo{};
    tremolo.useSteps = true;
    tremolo.steps = TremoloSteps{1};
    tremolo.depth = TremoloDepth{100};
    tremolo.stereo = TremoloStereo{0};
    tremolo.patternLength = TremoloPatternLength::of4;
    tremolo.stepLevels[0] = TremoloStepLevel{100};
    tremolo.stepLevels[1] = TremoloStepLevel{0};
    tremolo.stepLevels[2] = TremoloStepLevel{100};
    tremolo.stepLevels[3] = TremoloStepLevel{100}; // Adjacent equal step stays flat.

    tremolo.shape = TremoloShape{0};
    const Sound round = Playing(tremolo).play(4 * step).left;
    CHECK(round[0] == doctest::Approx(1.0));
    CHECK(round[step / 2] == doctest::Approx(0.5).epsilon(0.01)); // Smooth swell across the whole step.
    CHECK(round[step] == doctest::Approx(0.0).epsilon(0.001));
    CHECK(round[step + step / 2] == doctest::Approx(0.5).epsilon(0.01));
    CHECK(round[2 * step + step / 2] == doctest::Approx(1.0)); // Adjacent 100 -> 100 stays flat.

    tremolo.shape = TremoloShape{100};
    const Sound gate = Playing(tremolo).play(4 * step).left;
    CHECK(gate[0] == doctest::Approx(1.0));
    CHECK(gate[step - shortestTurn - 10] == doctest::Approx(1.0)); // Flat hold until the anti-click ramp.
    CHECK(gate[step - shortestTurn / 2] == doctest::Approx(0.5).epsilon(0.02));
    CHECK(gate[step] == doctest::Approx(0.0).epsilon(0.001));
    CHECK(gate[2 * step + step / 2] == doctest::Approx(1.0));
    CHECK(steepest(gate) < 1.6f / shortestTurn); // Click-free S-curve slope.
}

TEST_CASE("with Steps on, Stereo shifts the right ear step phase by up to half the pattern length")
{
    for (const TremoloPatternLength length :
        {TremoloPatternLength::of4, TremoloPatternLength::of8, TremoloPatternLength::of12, TremoloPatternLength::of16}) {
        const int count = stepCountOf(length);
        CAPTURE(count);
        Tremolo tremolo{};
        tremolo.useSteps = true;
        tremolo.steps = TremoloSteps{1};
        tremolo.depth = TremoloDepth{100};
        tremolo.shape = TremoloShape{100};
        tremolo.patternLength = length;
        tremolo.stepLevels.fill(TremoloStepLevel{0});
        tremolo.stepLevels[0] = TremoloStepLevel{100};

        tremolo.stereo = TremoloStereo{0};
        const Stereo together = Playing(tremolo).play(count * step);
        CHECK(together.left == together.right);

        tremolo.stereo = TremoloStereo{100};
        const Stereo halfOff = Playing(tremolo).play(count * step);
        CHECK(halfOff.left[step / 2] == doctest::Approx(1.0));
        CHECK(halfOff.right[step / 2] == doctest::Approx(0.0));
        CHECK(halfOff.left[(count / 2) * step + step / 2] == doctest::Approx(0.0));
        CHECK(halfOff.right[(count / 2) * step + step / 2] == doctest::Approx(1.0));

        tremolo.stereo = TremoloStereo{50};
        const Stereo quarterOff = Playing(tremolo).play(count * step);
        const int quarterStep = count / 4;
        CHECK(quarterOff.right[quarterStep * step + step / 2] == doctest::Approx(1.0));
    }
}

TEST_CASE("with Steps on, blocks of any size give identical samples across sync, shuffle, jump, and Stop")
{
    std::mt19937 dice(7);
    for (const bool sync : {true, false}) {
        CAPTURE(sync);
        Tremolo tremolo{};
        tremolo.useSteps = true;
        tremolo.sync = sync;
        tremolo.steps = TremoloSteps{1};
        tremolo.speed = TremoloSpeed{63};
        tremolo.depth = TremoloDepth{90};
        tremolo.shape = TremoloShape{75};
        tremolo.stereo = TremoloStereo{80};
        tremolo.patternLength = TremoloPatternLength::of12;

        Song song = songOfSteps(16);
        song.tempo = Tempo{109};
        song.shuffle = Shuffle{45};
        const auto playAll = [&](auto&& nextSize) {
            Playing playing(tremolo, song);
            Stereo sound;
            const auto playFor = [&](int frames) {
                const int end = static_cast<int>(sound.left.size()) + frames;
                while (static_cast<int>(sound.left.size()) < end)
                    playing.playSlice(sound, std::min(nextSize(), end - static_cast<int>(sound.left.size())));
            };
            playFor(45001);
            playing.sequencer.jumpTo({0, 9});
            playFor(30007);
            playing.sequencer.stop();
            playFor(15003);
            return sound;
        };
        const Stereo reference = playAll([] { return 512; });
        Tremolo asWave = tremolo;
        asWave.useSteps = false;
        CHECK(reference != Playing(asWave, song).play(static_cast<int>(reference.left.size())));
        CHECK(playAll([] { return 1; }) == reference);
        CHECK(playAll([] { return 64; }) == reference);
        CHECK(playAll([&] { return 1 + static_cast<int>(dice() % 500); }) == reference);
    }
}

TEST_CASE("toggling Steps or changing step pattern length and levels never jumps")
{
    std::mt19937 dice(2);
    const auto upTo = [&](int highest) { return static_cast<int>(dice() % static_cast<unsigned>(highest + 1)); };
    Tremolo initial{};
    initial.useSteps = true;
    initial.steps = TremoloSteps{1};
    initial.depth = TremoloDepth{100};
    initial.shape = TremoloShape{100};
    Playing playing(initial, songOfSteps(16));
    Stereo sound;
    constexpr std::array lengths{
        TremoloPatternLength::of4, TremoloPatternLength::of8, TremoloPatternLength::of12, TremoloPatternLength::of16};
    for (int change = 0; change < 120; ++change) {
        Tremolo next = initial;
        next.useSteps = upTo(1) == 1;
        next.sync = upTo(1) == 1;
        next.patternLength = lengths[static_cast<std::size_t>(upTo(3))];
        next.shape = TremoloShape{upTo(100)};
        next.stereo = TremoloStereo{upTo(100)};
        for (std::size_t i = 0; i < tremoloStepCount; ++i)
            next.stepLevels[i] = TremoloStepLevel{upTo(100)};
        playing.settings = asHeard(next);
        add(sound, playing.play(1 + upTo(step)));
    }
    CHECK(steepest(sound) < 1.01f / longestJump);
}
