#include "synth/mix/FilterWobble.h"

#include "core/playback/PlayOrder.h"
#include "core/playback/Sequencer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Shape = TrackFilter::Shape;
using Octaves = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.
constexpr int wave = 4 * step;
constexpr int pattern = 8 * step; // In songOf().
constexpr int turn = 288;         // 6 ms.
constexpr int shortestJump = 192; // 4 ms, from one end to the other.
constexpr int untilRest = 9600;   // 0.2 s of silence.
constexpr std::array shapes{Shape::sine, Shape::ramp, Shape::square, Shape::random};

/// The same pattern of eight steps in so many places.
Song songOf(int places)
{
    Song song = songWithFourPatterns();
    slotIn(song, 0, {0, 8}) = PatternBreak{};
    song.order = inFirstRow(std::vector(static_cast<std::size_t>(places), patternWithNumber(0)));
    return song;
}

/// How far the wave moves the cutoff while a song plays or stands still.
struct Playing {
    explicit Playing(const TrackFilter& filter, Song songToPlay = songOf(4),
        PlayDirection direction = PlayDirection::forwards)
        : song(std::move(songToPlay)), starts(startsOfPatterns(song)), settings(asHeard(filter))
    {
        sequencer.setDirection(direction);
        wobble.follow(settings, sequencer.stepLength(song));
        wobble.arrive();
    }

    Octaves play(int frames, int mostFrames = 512)
    {
        Octaves octaves;
        while (static_cast<int>(octaves.size()) < frames)
            playSlice(octaves, std::min(mostFrames, frames - static_cast<int>(octaves.size())));
        return octaves;
    }

    /// As the player does it: a step begins only with a slice.
    void playSlice(Octaves& octaves, int mostFrames)
    {
        events.clear();
        sequencer.carryOutRequests(song, events);
        const bool wasPlaying = sequencer.state() == PlayState::playing;
        const std::int64_t due = wasPlaying ? sequencer.framesLeftInStep(song) : 0;
        const int frames = due == 0 ? mostFrames : static_cast<int>(std::min<std::int64_t>(mostFrames, due));
        sequencer.render(song, frames, events);
        std::optional<PlaceInPattern> place;
        if (sequencer.state() == PlayState::playing)
            place = sequencer.placeSince(song, frames, starts);
        octaves.reserve(octaves.size() + static_cast<std::size_t>(frames));
        const std::size_t allocations = allocationsOnThisThread();
        wobble.follow(settings, sequencer.stepLength(song));
        wobble.beginBlock(place);
        for (int frame = 0; frame < frames; ++frame)
            octaves.push_back(wobble.next(place, frame, isHeard));
        CHECK(allocationsOnThisThread() == allocations);
    }

    Song song;
    std::vector<PatternStart> starts;
    HeardFilter settings;
    bool isHeard = true;
    Sequencer sequencer{sampleRate};
    FilterWobble wobble{sampleRate};
    std::vector<NoteEvent> events;
};

Octaves playedFrom(const TrackFilter& filter, const PlayPosition& from, int frames, int mostFrames = 512)
{
    Playing playing(filter);
    playing.sequencer.play(from);
    return playing.play(frames, mostFrames);
}

float at(const Octaves& octaves, int frame)
{
    return octaves.at(static_cast<std::size_t>(frame));
}

std::span<const float> part(const Octaves& octaves, int start, int frames)
{
    return std::span(octaves).subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(frames));
}

float difference(std::span<const float> one, std::span<const float> other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

/// The most by which it moves from one frame to the next.
float steepest(std::span<const float> octaves)
{
    return difference(octaves.first(octaves.size() - 1), octaves.last(octaves.size() - 1));
}

constexpr float mostInFrame = 8.0f / shortestJump + 4.0f / 960 + 1e-4f; // Also while Wobble goes to 0% in 20 ms.

/// Falls evenly from 4 to -4 octaves.
float ramp(double share)
{
    return static_cast<float>(4 - 8 * (share - std::floor(share)));
}

} // namespace

TEST_CASE("each shape swings 4 octaves to both sides at 100%, and below 0% it is upside down")
{
    const auto swing = [](Shape shape, int percent) {
        return playedFrom(TrackFilter{.wobble = Wobble{percent}, .shape = shape}, {0, 0}, 2 * wave);
    };
    const Octaves sine = swing(Shape::sine, 100);
    CHECK(at(sine, 0) == doctest::Approx(0));
    CHECK(at(sine, wave / 4) == doctest::Approx(4));
    CHECK(at(sine, 3 * wave / 4) == doctest::Approx(-4));

    const Octaves falling = swing(Shape::ramp, 100);
    for (const int frame : {0, 100, wave / 2, wave - turn - 1, wave, wave + 5000})
        CHECK(at(falling, frame) == doctest::Approx(ramp(static_cast<double>(frame) / wave)));

    const Octaves square = swing(Shape::square, 100);
    for (const auto [frame, octaves] : {std::pair{0, 4}, {wave / 2 - turn - 1, 4}, {wave / 2, -4},
             {wave - turn - 1, -4}, {wave, 4}})
        CHECK(at(square, frame) == doctest::Approx(octaves));

    const Octaves random = swing(Shape::random, 100);
    CHECK(at(random, 0) == at(random, wave - turn - 1));
    CHECK(at(random, wave) == at(random, 2 * wave - turn - 1));
    CHECK(std::abs(at(random, 0) - at(random, wave)) > 0.01f);
    CHECK(std::ranges::all_of(random, [](float octaves) { return std::abs(octaves) <= 4; }));

    for (const Shape shape : shapes) {
        Octaves half = swing(shape, -50);
        for (float& octaves : half)
            octaves *= -2;
        CHECK(half == swing(shape, 100));
    }
}

TEST_CASE("with Sync, a wave of up to 16 steps begins with each pattern, and a longer one goes on through the song")
{
    for (int place = 0; place < WobbleSteps::count; ++place) {
        const WobbleSteps steps = WobbleSteps::at(place);
        CAPTURE(steps.inSteps());
        const Octaves octaves =
            playedFrom(TrackFilter{.wobble = Wobble{100}, .shape = Shape::ramp, .steps = steps}, {0, 0}, 4 * pattern);
        const bool goesOn = steps.inSteps() > 16;
        for (int start = 0; start < 4 * pattern; start += pattern)
            for (const int frame : {0, 1000, 5 * step + 700}) {
                CAPTURE(start);
                CAPTURE(frame);
                const double inWave = ((goesOn ? start : 0) + frame) / steps.of(step);
                const bool isInTurn = (1 - inWave + std::floor(inWave)) * steps.of(step) <= turn;
                if (!isInTurn)
                    CHECK(at(octaves, start + frame) == doctest::Approx(ramp(inWave)).epsilon(0.001));
            }
    }
}

TEST_CASE("without Sync, Speed counts the time from the start of the song, whatever the tempo and the shuffle are")
{
    Song song = songOf(5);
    song.tempo = Tempo{97};
    song.shuffle = Shuffle{37};
    Playing playing(
        TrackFilter{.wobble = Wobble{100}, .shape = Shape::ramp, .sync = false, .speed = WobbleSpeed{40}}, song);
    playing.sequencer.play({0, 0});
    const Octaves octaves = playing.play(280000);
    for (int frame = 0; frame < 280000; frame += 7000) {
        CAPTURE(frame);
        CHECK(at(octaves, frame) == doctest::Approx(ramp(frame * 0.4 / sampleRate)).epsilon(0.001));
    }
}

TEST_CASE("a place in the song has the same swing in each run, after a jump and in a loop, with each shape")
{
    for (const Shape shape : shapes)
        for (const TrackFilter& filter : {TrackFilter{.shape = shape, .steps = WobbleSteps{3}},
                 TrackFilter{.shape = shape, .steps = WobbleSteps{64}},
                 TrackFilter{.shape = shape, .sync = false, .speed = WobbleSpeed{170}}}) {
            CAPTURE(static_cast<int>(shape));
            CAPTURE(filter.sync);
            CAPTURE(filter.steps.inSteps());
            TrackFilter strong = filter;
            strong.wobble = Wobble{100};
            const Octaves whole = playedFrom(strong, {0, 0}, 4 * pattern);
            CHECK(whole == playedFrom(strong, {0, 0}, 4 * pattern));
            constexpr float nearly = 1e-4f;
            CHECK(difference(playedFrom(strong, {2, 0}, pattern), part(whole, 2 * pattern, pattern)) < nearly);

            Playing jumping(strong);
            jumping.sequencer.play({0, 0});
            jumping.play(3 * step + 100);
            jumping.sequencer.jumpTo({3, 2});
            jumping.play(step - 100);
            CHECK(difference(jumping.play(5 * step), part(whole, 3 * pattern + 2 * step, 5 * step)) < nearly);

            Playing looping(strong);
            looping.sequencer.setOptions({.loopPattern = true});
            looping.sequencer.play({1, 0});
            for (int round = 0; round < 3; ++round) // In the last 6 ms, it is on its way to the next round.
                CHECK(difference(part(looping.play(pattern), 0, pattern - turn), part(whole, pattern, pattern - turn))
                    < nearly);
        }
}

TEST_CASE("Random has another value for each wave of the song")
{
    for (const WobbleSteps steps : {WobbleSteps{1}, WobbleSteps{32}}) {
        Playing playing(TrackFilter{.wobble = Wobble{100}, .shape = Shape::random, .steps = steps}, songOf(16));
        playing.sequencer.play({0, 0});
        const int length = static_cast<int>(steps.of(step));
        Octaves values;
        for (int number = 0; number < 16 * pattern / length; ++number)
            values.push_back(playing.play(length).front());
        std::ranges::sort(values);
        CHECK(std::ranges::adjacent_find(values) == values.end());
    }
}

TEST_CASE("blocks of any size give exactly the same swing, also after Stop and with keys")
{
    for (const Shape shape : shapes)
        for (const bool sync : {true, false}) {
            const auto swing = [&](int mostFrames) {
                Song song = songOf(4);
                song.tempo = Tempo{97};
                song.shuffle = Shuffle{37};
                Playing playing(TrackFilter{.wobble = Wobble{70}, .shape = shape, .sync = sync}, song);
                playing.sequencer.play({0, 5});
                Octaves all = playing.play(50000, mostFrames);
                playing.sequencer.stop();
                for (const int frames : {7001, 5000, 12000, 9001}) {
                    const Octaves more = playing.play(frames, mostFrames);
                    all.insert(all.end(), more.begin(), more.end());
                    playing.isHeard = !playing.isHeard;
                }
                return all;
            };
            const Octaves expected = swing(512);
            for (const int mostFrames : {1, 37, 4096})
                CHECK(swing(mostFrames) == expected);
        }
}

TEST_CASE("when a loop goes back in the middle of a long sweep, the wave takes 6 ms for it and is there on the beat")
{
    Playing playing(TrackFilter{.wobble = Wobble{100}, .shape = Shape::ramp, .steps = WobbleSteps{32}});
    playing.sequencer.setOptions({.loopPattern = true});
    playing.sequencer.play({0, 0});
    const Octaves octaves = playing.play(2 * pattern);
    const auto share = [](int frame) { return static_cast<double>(frame) / (32 * step); };
    CHECK(at(octaves, pattern - turn - 1) == doctest::Approx(ramp(share(pattern - turn - 1))));
    CHECK(at(octaves, pattern) == doctest::Approx(4));
    CHECK(steepest(octaves) < 2.0f / shortestJump + 1e-4f); // It has sunk by 2 octaves.
}

TEST_CASE("nothing that happens makes the wave jump")
{
    for (const Shape shape : shapes) {
        CAPTURE(static_cast<int>(shape));
        TrackFilter filter{.wobble = Wobble{100}, .shape = shape, .steps = WobbleSteps{1}};
        Playing playing(filter);
        playing.sequencer.play({0, 0});
        Octaves all;
        const auto go = [&](int frames) {
            const Octaves more = playing.play(frames);
            all.insert(all.end(), more.begin(), more.end());
        };
        go(17000);
        filter.steps = WobbleSteps{64};
        playing.settings = asHeard(filter);
        go(9000);
        playing.sequencer.jumpTo({3, 6});
        go(20000);
        filter.shape = Shape::square;
        filter.sync = false;
        playing.settings = asHeard(filter);
        go(9000);
        playing.sequencer.play({0, 3});
        go(9000);
        playing.sequencer.stop();
        go(9000);
        playing.settings = asHeard(TrackFilter{});
        go(2000);
        CHECK(all.back() == 0);
        CHECK(steepest(all) <= mostInFrame);
    }
}

TEST_CASE("without Sync, the wave goes on while Speed slides")
{
    Playing playing(TrackFilter{.wobble = Wobble{100}, .sync = false, .speed = WobbleSpeed{100}});
    playing.sequencer.play({3, 0}); // Late in the song, where another speed would be far away.
    Octaves all;
    for (int piece = 0; piece < 100; ++piece) {
        playing.settings.speed = {1 + 0.02f * static_cast<float>(piece), true};
        const Octaves more = playing.play(64, 64);
        all.insert(all.end(), more.begin(), more.end());
    }
    CHECK(steepest(all) < 1.05f * 4 * 6.2832f * 3 / static_cast<float>(sampleRate));
}

TEST_CASE("while the song stands still the wave goes on, and a sound after a silence begins a new one")
{
    Playing playing(TrackFilter{.wobble = Wobble{100}, .shape = Shape::ramp});
    const Octaves first = playing.play(wave + 1000);
    for (const int frame : {0, 5000, wave, wave + 999})
        CHECK(at(first, frame) == doctest::Approx(ramp(static_cast<double>(frame) / wave)).epsilon(0.001));
    playing.isHeard = false;
    CHECK(at(playing.play(untilRest - 1), untilRest - 2)
        == doctest::Approx(ramp((1000.0 + untilRest - 2) / wave)).epsilon(0.001));
    playing.play(3000);
    playing.isHeard = true;
    CHECK(at(playing.play(100), 0) == 4);

    playing.sequencer.play({0, 0});
    playing.play(5000);
    playing.sequencer.stop(); // It goes on from there.
    CHECK(at(playing.play(1000), 0) == doctest::Approx(ramp(5000.0 / wave)).epsilon(0.001));
}

TEST_CASE("backwards, a wave has the same form, and begins where the note on its first step begins")
{
    Playing playing(
        TrackFilter{.wobble = Wobble{100}, .shape = Shape::ramp}, songWithFourPatterns(), PlayDirection::backwards);
    playing.sequencer.play({0, 28}); // The first step of the last wave.
    const Octaves octaves = playing.play(2 * wave);
    for (const int frame : {0, 5000, wave - turn - 1, wave, wave + 5000})
        CHECK(at(octaves, frame) == doctest::Approx(ramp(static_cast<double>(frame) / wave)).epsilon(0.001));
}
