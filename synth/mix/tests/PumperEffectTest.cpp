#include "synth/mix/PumperEffect.h"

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
#include <optional>
#include <random>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Amounts = PumperEffect::Amounts;
using Sound = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.
constexpr int beat = 4 * step;
constexpr int fall = 480;        // The usual attack at one duck per beat: 2% of it, which is 10 ms.
constexpr int shortestWay = 288; // 6 ms, down or back.
constexpr int longestJump = 192; // 4 ms, for as much as from whole to silent.
constexpr int backAfterStop = 7200;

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

/// Plays a song without any notes, and lets a steady level of 1 go through a pumper. So what comes out is its gain.
struct Playing {
    explicit Playing(const Pumper& pumper, Song songToPlay = songWithFourPatterns(),
        PlayDirection direction = PlayDirection::forwards)
        : song(std::move(songToPlay)), settings(asHeard(pumper))
    {
        sequencer.setDirection(direction);
        sequencer.play({0, direction == PlayDirection::forwards ? 0 : stepCount - 1});
    }

    Sound play(int frames, int mostFrames = 512)
    {
        Sound sound;
        while (static_cast<int>(sound.size()) < frames)
            playSlice(sound, std::min(mostFrames, frames - static_cast<int>(sound.size())));
        return sound;
    }

    /// As the player does it: a step begins only with a slice.
    void playSlice(Sound& sound, int mostFrames)
    {
        events.clear();
        const std::uint32_t stepsBefore = sequencer.stepsStarted();
        sequencer.carryOutRequests(song, events);
        const bool isPlaying = sequencer.state() == PlayState::playing;
        const std::int64_t due = isPlaying ? sequencer.framesLeftInStep(song) : 0;
        const int frames = due == 0 ? mostFrames : static_cast<int>(std::min<std::int64_t>(mostFrames, due));
        sequencer.render(song, frames, events);
        if (sequencer.stepsStarted() != stepsBefore)
            stepStarts.push_back({framesPlayed, sequencer.position().step});
        framesPlayed += frames;

        const TrackBlocks tracks = buffers.blocks(frames);
        for (const StereoBlock& track : tracks)
            for (const auto side : {track.left, track.right})
                std::ranges::fill(side, level);
        const auto place = sequencer.state() == PlayState::playing
            ? std::optional(sequencer.placeSince(song, frames))
            : std::nullopt;
        const std::size_t allocations = allocationsOnThisThread();
        effect.follow(settings, amounts);
        effect.letThrough(tracks, place, isOnScreen ? &shown : nullptr, isOnScreen ? &round : nullptr);
        CHECK(allocationsOnThisThread() == allocations);
        sound.insert(sound.end(), tracks[0].left.begin(), tracks[0].left.end());
    }

    /// Without the effect, so an hour takes no time.
    void goOnUnheard(int frames)
    {
        for (const int end = framesPlayed + frames; framesPlayed < end;) {
            events.clear();
            const std::uint32_t stepsBefore = sequencer.stepsStarted();
            sequencer.carryOutRequests(song, events);
            const std::int64_t due = sequencer.framesLeftInStep(song);
            const int slice = static_cast<int>(std::min<std::int64_t>(due == 0 ? 512 : due, end - framesPlayed));
            sequencer.render(song, slice, events);
            if (sequencer.stepsStarted() != stepsBefore)
                stepStarts.push_back({framesPlayed, sequencer.position().step});
            framesPlayed += slice;
        }
    }

    struct StepStart {
        int frame;
        int step;
    };

    Song song;
    HeardPumper settings;
    Amounts amounts = allTracks(1);
    Sequencer sequencer{sampleRate};
    PumperEffect effect{sampleRate};
    TrackBuffers buffers{512};
    std::vector<NoteEvent> events;
    std::vector<StepStart> stepStarts;
    int framesPlayed = 0;
    float level = 1; ///< Of what goes in.
    bool isOnScreen = false;
    Squash shown;
    WatchedRound round;
};

/// The frames at which the sound is down.
std::vector<int> ducksIn(const Sound& sound, float down)
{
    std::vector<int> ducks;
    for (std::size_t frame = 0; frame + 1 < sound.size(); ++frame) {
        const bool stopsFalling = frame == 0 || sound[frame] < sound[frame - 1];
        if (stopsFalling && sound[frame] <= sound[frame + 1] && sound[frame] < down + 0.0001f)
            ducks.push_back(static_cast<int>(frame));
    }
    return ducks;
}

float steepest(const Sound& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

Sound part(const Sound& sound, int from, int count)
{
    return {sound.begin() + from, sound.begin() + from + count};
}

/// The second round and all of the third one, with the beat between them. It ducks to silence.
Sound twoRounds(Pumper pumper)
{
    pumper.depth = PumperDepth{100};
    return part(Playing(pumper).play(3 * beat), beat, 2 * beat);
}

float furthestApart(const Sound& one, const Sound& other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

/// One that is longer than a round in all: 50% and 30% and 100%.
constexpr Pumper tooLong{.depth = PumperDepth{100},
    .attack = PumperAttack{50},
    .hold = PumperHold{30},
    .release = PumperRelease{100}};

} // namespace

TEST_CASE("a new pumper is down when each beat begins, and whole again long before the next one")
{
    const Sound sound = Playing(Pumper{}).play(3 * beat);
    CHECK(ducksIn(sound, 0.3f) == std::vector{0, beat, 2 * beat});
    for (const int start : {0, beat, 2 * beat}) {
        CHECK(sound[start] == doctest::Approx(0.3));
        const int back = static_cast<int>(0.6 * beat);
        CHECK(sound[start + back / 2] == doctest::Approx(0.65).epsilon(0.001));
        CHECK(std::ranges::is_sorted(part(sound, start, back)));
        const Sound rest = part(sound, start + back, beat - fall - back);
        CHECK(std::ranges::count(rest, 1.0f) == beat - fall - back);
        CHECK(std::ranges::is_sorted(part(sound, start + beat - fall, fall), std::greater{}));
    }
}

TEST_CASE("Depth goes from the exact samples to silence")
{
    CHECK(Playing(Pumper{.depth = PumperDepth{0}}).play(2 * beat) == Sound(2 * beat, 1.0f));
    CHECK(Playing(Pumper{.depth = PumperDepth{50}}).play(2 * beat)[beat] == doctest::Approx(0.5));
    CHECK(Playing(Pumper{.depth = PumperDepth{100}}).play(2 * beat)[beat] == 0);
}

TEST_CASE("Attack says how long the sound takes to go down, and it is always down exactly on the beat")
{
    for (const auto& [percent, frames] : {std::pair{0, shortestWay}, {2, fall}, {25, beat / 4}, {50, beat / 2}}) {
        CAPTURE(percent);
        const Sound sound = twoRounds({.attack = PumperAttack{percent}, .release = PumperRelease{40}});
        CHECK(sound[beat] == 0);
        CHECK(sound[beat - 1 - frames / 100] > 0); // Nearer to the beat, a float may not tell it from silence.
        CHECK(sound[beat - frames / 2] == doctest::Approx(0.5).epsilon(0.01));
        CHECK(sound[beat - frames - 1] == 1);
        CHECK(sound[beat - frames + 5] < 1);
        CHECK(std::ranges::is_sorted(part(sound, beat - frames, frames), std::greater{}));
    }
}

TEST_CASE("Hold says how long the sound stays down after the beat")
{
    for (const int percent : {0, 10, 50}) {
        CAPTURE(percent);
        const int held = percent * beat / 100;
        const Sound sound = twoRounds({.hold = PumperHold{percent}, .release = PumperRelease{30}});
        CHECK(std::ranges::count(part(sound, beat, held + 1), 0.0f) == held + 1);
        CHECK(sound[beat + held + 100] > 0);
        CHECK(sound[beat + held + beat * 15 / 100] == doctest::Approx(0.5).epsilon(0.001));
    }
}

TEST_CASE("Release says how long the sound takes to come back")
{
    for (const auto& [percent, frames] : {std::pair{0, shortestWay}, {30, beat * 3 / 10}, {98, beat * 98 / 100}}) {
        CAPTURE(percent);
        const Sound sound = twoRounds({.release = PumperRelease{percent}});
        CHECK(sound[beat + frames / 2] == doctest::Approx(0.5).epsilon(0.01));
        CHECK(sound[beat + frames - 5] < 1);
        CHECK(std::ranges::is_sorted(part(sound, beat, frames)));
        CHECK(std::ranges::count(part(sound, beat, beat), 1.0f) >= beat - frames - fall - 10);
    }
}

TEST_CASE("Shape says whether the sound comes back early or late, and both ends are mirror images")
{
    const auto wayBack = [](int percent) {
        return part(twoRounds({.release = PumperRelease{50}, .shape = PumperShape{percent}}), beat, beat / 2 + 1);
    };
    const auto shareUntilHalf = [&](int percent) {
        const Sound way = wayBack(percent);
        const auto half = std::ranges::find_if(way, [](float gain) { return gain >= 0.5f; });
        return static_cast<double>(half - way.begin()) / (beat / 2);
    };
    CHECK(shareUntilHalf(0) == doctest::Approx(0.1).epsilon(0.01));
    CHECK(shareUntilHalf(25) == doctest::Approx(0.3).epsilon(0.01));
    CHECK(shareUntilHalf(50) == doctest::Approx(0.5).epsilon(0.01));
    CHECK(shareUntilHalf(100) == doctest::Approx(0.9).epsilon(0.01));
    const Sound early = wayBack(20);
    Sound late = wayBack(80);
    std::ranges::reverse(late);
    std::ranges::transform(late, late.begin(), [](float gain) { return 1 - gain; });
    CHECK(furthestApart(early, late) < 0.001f);
}

TEST_CASE("backwards, the ducks run backwards, and the sound is down when the step of each beat is heard")
{
    for (const int percent : {0, 25}) {
        CAPTURE(percent);
        const Pumper pumper{.attack = PumperAttack{5}, .hold = PumperHold{10}, .shift = PumperShift{percent}};
        const Sound forwards = Playing(pumper).play(32 * step);
        Playing playing(pumper, songWithFourPatterns(), PlayDirection::backwards);
        const Sound backwards = playing.play(32 * step);
        // Forwards a beat is at the left edge of its step, and backwards at the right one.
        Sound mirrored = part(forwards, 3 * step, 24 * step + 1);
        std::ranges::reverse(mirrored);
        CHECK(furthestApart(part(backwards, 4 * step, 24 * step + 1), mirrored) < 0.001f);
        if (percent != 0)
            continue;
        for (const auto& start : playing.stepStarts)
            if (start.step % 4 == 0)
                CHECK(backwards[static_cast<std::size_t>(start.frame)] == doctest::Approx(0.3).epsilon(0.001));
    }
}

TEST_CASE("Shift moves the whole duck earlier or later and keeps its form")
{
    const Pumper middle{.attack = PumperAttack{20}, .hold = PumperHold{10}, .release = PumperRelease{50}};
    const Sound straight = Playing(middle).play(4 * beat);
    for (const int percent : {-50, -10, 25, 50}) {
        CAPTURE(percent);
        Pumper moved = middle;
        moved.shift = PumperShift{percent};
        const Sound sound = Playing(moved).play(4 * beat);
        const int later = percent * beat / 100;
        CHECK(furthestApart(part(sound, beat + later, 2 * beat), part(straight, beat, 2 * beat)) < 0.001f);
        CHECK(sound[2 * beat + later] == doctest::Approx(0.3));
    }
}

TEST_CASE("with values longer than a round, the next attack begins where the release has got to")
{
    const Sound sound = twoRounds(tooLong);
    CHECK(std::ranges::max(sound) < 0.2f); // Never whole again.
    CHECK(sound[0] == 0);
    CHECK(sound[beat] == 0);
    const auto highest = std::ranges::max_element(sound.begin(), sound.begin() + beat) - sound.begin();
    CHECK(std::abs(highest - beat / 2) <= 1);
    CHECK(steepest(sound) < 3.0f / beat);
    CHECK(furthestApart(part(sound, 0, beat), part(sound, beat, beat)) < 0.0001f); // Each round is like the one before.
}

TEST_CASE("Speed counts the steps, and each pattern begins with a duck")
{
    const auto ducks = [](int steps) {
        return ducksIn(Playing(Pumper{.steps = PumperSteps{steps}}, songOfSteps(6)).play(12 * step), 0.3f);
    };
    CHECK(ducks(3) == std::vector{0, 3 * step, 6 * step, 9 * step});
    CHECK(ducks(4) == std::vector{0, 4 * step, 6 * step, 10 * step});
    CHECK(ducks(16) == std::vector{0, 6 * step});
}

TEST_CASE("a duck comes after each length in the list, on its exact sample at any tempo")
{
    for (const int tempo : {60, 120, 137})
        for (int place = 0; place < PumperSteps::count; ++place) {
            const PumperSteps length = PumperSteps::at(place);
            CAPTURE(tempo);
            CAPTURE(length.inSteps());
            Song song = songWithFourPatterns();
            song.tempo = Tempo{tempo};
            const double stepFrames = framesPerStep(song.tempo, sampleRate);
            constexpr int steps = 4;
            const auto ducks =
                ducksIn(Playing(Pumper{.steps = length}, song).play(static_cast<int>(steps * stepFrames)), 0.3f);
            REQUIRE(static_cast<int>(ducks.size())
                == (steps * PumperSteps::twelfthsInStep + length.twelfths() - 1) / length.twelfths());
            for (std::size_t number = 0; number < ducks.size(); ++number)
                CHECK(std::abs(ducks[number] - static_cast<double>(number) * length.of(stepFrames)) <= 1);
        }
}

TEST_CASE("with a third of a step, each third duck is on a step again, also after an hour")
{
    constexpr int hour = 3600 * static_cast<int>(sampleRate), tempo = 137, stepsInHour = 60 * 4 * tempo;
    for (const PumperSteps length : {PumperSteps{1, 3}, PumperSteps{2, 3}, PumperSteps{4, 3}})
        for (const int hours : {0, 1}) {
            CAPTURE(length.inSteps());
            CAPTURE(hours);
            Song song = songWithFourPatterns();
            song.tempo = Tempo{tempo};
            const double stepFrames = framesPerStep(song.tempo, sampleRate);
            Playing playing(Pumper{.steps = length}, song);
            playing.goOnUnheard(hours * hour);
            const auto stepsBefore = static_cast<int>(playing.stepStarts.size());
            CHECK(stepsBefore == hours * stepsInHour);
            const Sound sound = playing.play(static_cast<int>(stepCount * stepFrames));
            const auto ducks = ducksIn(sound, 0.3f);
            int together = 0;
            for (int number = stepsBefore; number < static_cast<int>(playing.stepStarts.size()); ++number) {
                const auto& start = playing.stepStarts[static_cast<std::size_t>(number)];
                CHECK(std::abs(start.frame - number * stepFrames) <= 0.5);
                if (start.step * PumperSteps::twelfthsInStep % length.twelfths() != 0)
                    continue;
                ++together;
                CHECK(std::ranges::count(ducks, start.frame - hours * hour) == 1);
            }
            CHECK(together >= stepCount / 4);
            const double all = stepCount / length.inSteps();
            CHECK(std::abs(static_cast<double>(ducks.size()) - all) <= 1);
        }
}

TEST_CASE("with shuffle, the parts of a step share the time that the step has")
{
    Song song = songWithFourPatterns();
    song.shuffle = Shuffle{100}; // The first step is half as long again, and the second one half as long.
    const auto ducks = [&](PumperSteps length) {
        return ducksIn(Playing(Pumper{.steps = length}, song).play(4 * step), 0.3f);
    };
    CHECK(ducks(PumperSteps{1, 2})
        == std::vector{0, step * 3 / 4, step * 3 / 2, step * 7 / 4, 2 * step, step * 11 / 4, step * 7 / 2,
            step * 15 / 4});
    CHECK(ducks(PumperSteps{3, 2}) == std::vector{0, step * 7 / 4, step * 7 / 2});
}

TEST_CASE("without Sync, Speed counts the time, whatever the tempo is")
{
    for (const int tempo : {60, 120, 240}) {
        Song song = songOfSteps(stepCount);
        song.tempo = Tempo{tempo};
        const Sound sound = Playing(Pumper{.sync = false, .speed = PumperSpeed{25}}, song).play(60000);
        const auto ducks = ducksIn(sound, 0.3f);
        REQUIRE(ducks.size() == 4);
        for (std::size_t number = 0; number < ducks.size(); ++number)
            CHECK(std::abs(ducks[number] - 19200 * static_cast<int>(number)) <= 1);
    }
    const Sound sound = Playing(Pumper{.sync = false, .speed = PumperSpeed{25}}, songOfSteps(6)).play(12 * step);
    CHECK(ducksIn(sound, 0.3f) == std::vector{0, 19200, 6 * step, 6 * step + 19200});
}

TEST_CASE("without Sync, the round goes on while Speed moves, and the next pattern begins as the song has it")
{
    const Pumper slow{.sync = false,
        .depth = PumperDepth{100},
        .attack = PumperAttack{50},
        .release = PumperRelease{50}};
    Pumper quick = slow;
    quick.speed = PumperSpeed{100};
    Playing playing(slow);
    playing.play(24 * step);
    Sound sliding; // From 2 to 10 Hz in the time of four steps, late in the pattern.
    for (int speed = slow.speed.value() + 1; speed <= quick.speed.value(); ++speed) {
        playing.settings.speed = {static_cast<float>(speed) / 10};
        const Sound more = playing.play(4 * step / 80);
        sliding.insert(sliding.end(), more.begin(), more.end());
    }
    CHECK(ducksIn(sliding, 0).size() == 4); // One at the start, and 6 Hz on average for half a second.
    CHECK(steepest(sliding) < 1.6f / 2400); // As in a round of 10 Hz.

    const Sound asTheSongHasIt = Playing(quick).play(12 * step);
    SUBCASE("the next pattern")
    {
        const Sound rest = playing.play(4 * step + 12 * step);
        CHECK(steepest(rest) < 2.2f / 2400);
        CHECK(furthestApart(part(rest, 4 * step, 12 * step), asTheSongHasIt) < 0.001f);
    }
    SUBCASE("a jump")
    {
        playing.play(100);
        playing.sequencer.jumpTo({0, 5});
        playing.play(step - 100); // The step ends before the jump.
        CHECK(furthestApart(playing.play(4 * step), part(asTheSongHasIt, 5 * step, 4 * step)) < 0.001f);
    }
    SUBCASE("a jump to a whole column, which goes on with the next number")
    {
        Sound rest = playing.play(100);
        playing.sequencer.jumpToPlace(0);
        const Sound more = playing.play(step - 100 + 2 * step);
        rest.insert(rest.end(), more.begin(), more.end());
        REQUIRE(playing.stepStarts.back().step == 30);
        CHECK(steepest(rest) < 2.2f / 2400);
        const Sound expected = part(Playing(quick).play(stepCount * step), 29 * step, 2 * step);
        CHECK(furthestApart(part(rest, step, 2 * step), expected) < 0.001f);
    }
    SUBCASE("a track that comes in after silence")
    {
        playing.amounts = {};
        playing.play(step);
        playing.amounts = allTracks(1);
        const Sound rest = playing.play(2 * step);
        const Sound expected = part(Playing(quick).play(stepCount * step), 29 * step, 2 * step);
        CHECK(furthestApart(part(rest, step, step), part(expected, step, step)) < 0.001f);
    }
}

TEST_CASE("without Sync, a new tempo and half speed in the middle of a pattern leave the ducks where they are")
{
    Playing playing(Pumper{.sync = false, .speed = PumperSpeed{25}});
    Sound sound = playing.play(30000);
    const auto add = [&](int frames) {
        const Sound more = playing.play(frames);
        sound.insert(sound.end(), more.begin(), more.end());
    };
    playing.song.tempo = Tempo{97};
    add(15000);
    playing.sequencer.setHalfSpeed(true);
    add(40000);
    const auto ducks = ducksIn(sound, 0.3f);
    REQUIRE(ducks.size() == 5);
    for (std::size_t number = 0; number < ducks.size(); ++number)
        CHECK(std::abs(ducks[number] - 19200 * static_cast<int>(number)) <= 1);
}

TEST_CASE("it is down at the moment in which a step is heard, with shuffle, at half speed and after a new tempo")
{
    for (const PumperSteps length : {PumperSteps{1}, PumperSteps{1, 3}})
        for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards}) {
            CAPTURE(length.inSteps());
            Playing playing(Pumper{.steps = length}, songWithFourPatterns(), direction);
            playing.song.shuffle = Shuffle{100};
            Sound sound = playing.play(2 * step);
            const auto add = [&](int frames) {
                const Sound more = playing.play(frames);
                sound.insert(sound.end(), more.begin(), more.end());
            };
            playing.sequencer.setHalfSpeed(true);
            add(5 * step);
            playing.song.tempo = Tempo{97};
            playing.song.shuffle = Shuffle{30};
            add(5 * step);
            REQUIRE(playing.stepStarts.size() > 5);
            const bool isForwards = direction == PlayDirection::forwards;
            CHECK(playing.stepStarts[1].frame == (isForwards ? step + step / 2 : step / 2)); // Late by the shuffle.
            for (const auto& start : playing.stepStarts)
                CHECK(sound[static_cast<std::size_t>(start.frame)] == doctest::Approx(0.3).epsilon(0.001));
        }
}

TEST_CASE("blocks of any size give exactly the same samples")
{
    std::mt19937 dice(1);
    const Pumper quick{.steps = PumperSteps{3},
        .speed = PumperSpeed{47},
        .attack = PumperAttack{0},
        .release = PumperRelease{0}};
    Pumper moved = tooLong;
    moved.steps = PumperSteps{4, 3};
    moved.speed = quick.speed;
    moved.shape = PumperShape{15};
    moved.shift = PumperShift{-35};
    for (Pumper pumper : {quick, moved})
        for (const auto& [sync, direction] :
            {std::pair{true, PlayDirection::forwards}, {false, PlayDirection::forwards},
                {true, PlayDirection::backwards}, {false, PlayDirection::backwards}}) {
            pumper.sync = sync;
            Song song = songOfSteps(7);
            song.tempo = Tempo{97};
            song.shuffle = Shuffle{37};
            const Sound sound = Playing(pumper, song, direction).play(100000);
            CHECK(Playing(pumper, song, direction).play(100000, 64) == sound);
            Playing playing(pumper, song, direction);
            Sound inPieces;
            while (inPieces.size() < sound.size())
                playing.playSlice(inPieces, 1 + static_cast<int>(dice() % 500));
            inPieces.resize(sound.size());
            CHECK(inPieces == sound);
        }
}

TEST_CASE("at the end of a short pattern and before a jump, the sound goes over to the new place without a jump")
{
    for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards})
        for (const int percent : {-40, 0, 30}) {
            CAPTURE(percent);
            const Pumper pumper{.depth = PumperDepth{100}, .attack = PumperAttack{20}, .shift = PumperShift{percent}};
            const Sound shortPattern = Playing(pumper, songOfSteps(6), direction).play(18 * step);
            CHECK(steepest(shortPattern) < 8.0f / beat);
            CHECK(furthestApart(part(shortPattern, 6 * step, 5 * step), part(shortPattern, 0, 5 * step)) < 0.001f);

            const Song song = songWithFourPatterns();
            Playing jumping(pumper, song, direction);
            Sound sound = jumping.play(2 * step + 1);
            const int stepsLater = 7;
            jumping.sequencer.jumpTo( // When the third step is over.
                {0, direction == PlayDirection::forwards ? stepsLater : stepCount - 1 - stepsLater});
            const Sound rest = jumping.play(3 * step);
            sound.insert(sound.end(), rest.begin(), rest.end());
            CHECK(steepest(sound) < 8.0f / beat);
            const Sound whole = Playing(pumper, song, direction).play((stepsLater + 2) * step);
            CHECK(furthestApart(part(sound, 3 * step, 2 * step), part(whole, stepsLater * step, 2 * step)) < 0.001f);
        }
}

TEST_CASE("a place in the song sounds the same in the next round, after a jump and after a new Play")
{
    const Pumper deep{.steps = PumperSteps{8},
        .depth = PumperDepth{100},
        .release = PumperRelease{100},
        .shift = PumperShift{10}};
    Playing playing(deep, songOfSteps(16));
    const Sound first = playing.play(16 * step);
    CHECK(playing.play(16 * step) == first);

    playing.play(2 * step + 100);
    playing.sequencer.jumpTo({0, 13});
    playing.play(step - 100); // The step ends before the jump.
    const Sound afterJump = playing.play(2 * step);
    CHECK(part(afterJump, longestJump, step) == part(first, 13 * step + longestJump, step));

    playing.sequencer.stop();
    playing.play(100);
    playing.sequencer.play({0, 5});
    const Sound afterPlay = playing.play(2 * step);
    CHECK(part(afterPlay, longestJump, step) == part(first, 5 * step + longestJump, step));
}

TEST_CASE("while the song stands still, the sound comes back gently and stays whole")
{
    Playing playing(Pumper{.depth = PumperDepth{100}});
    playing.play(beat + 10);
    playing.sequencer.stop();
    const Sound sound = playing.play(2 * beat);
    CHECK(sound.front() < 0.001f);
    CHECK(std::ranges::is_sorted(sound));
    CHECK(steepest(sound) < 1.01f / backAfterStop);
    CHECK(sound[backAfterStop + 10] == 1);
    CHECK(playing.effect.isAtRest());
}

TEST_CASE("the sound does not go down for a beat that never comes, because the song ends")
{
    Playing playing(Pumper{}, songOfSteps(8));
    CHECK(playing.play(8 * step).back() < 0.31f); // The song begins again.
    playing.sequencer.setOptions({.loopPattern = false, .repeatSong = false});
    CHECK(playing.play(8 * step).back() == doctest::Approx(1));
    CHECK(playing.play(step) == Sound(step, 1.0f));

    Playing backwards(Pumper{.steps = PumperSteps{1}}, songOfSteps(8), PlayDirection::backwards);
    CHECK(backwards.play(8 * step).back() < 0.31f);
    backwards.sequencer.setOptions({.loopPattern = false, .repeatSong = false});
    CHECK(backwards.play(8 * step).back() == doctest::Approx(1));
    CHECK(backwards.play(step) == Sound(step, 1.0f));
}

TEST_CASE("nothing that happens makes the sound jump")
{
    std::mt19937 dice(1);
    const auto upTo = [&](int highest) { return static_cast<int>(dice() % static_cast<unsigned>(highest + 1)); };
    Playing playing(Pumper{.depth = PumperDepth{100}}, songOfSteps(13));
    Sound sound;
    for (int change = 0; change < 400; ++change) {
        switch (upTo(5)) {
        case 0: playing.sequencer.jumpTo({0, upTo(12)}); break;
        case 1: playing.sequencer.stop(); break;
        case 2: playing.song.tempo = Tempo{Tempo::lowest + upTo(200)}; break;
        case 3: playing.song.shuffle = Shuffle{upTo(100)}; break;
        case 4:
            playing.settings = asHeard(Pumper{.sync = upTo(1) == 1,
                .steps = PumperSteps::at(upTo(PumperSteps::count - 1)),
                .speed = PumperSpeed{PumperSpeed::lowest + upTo(90)},
                .depth = PumperDepth{upTo(100)},
                .attack = PumperAttack{upTo(50)},
                .hold = PumperHold{upTo(50)},
                .release = PumperRelease{upTo(100)},
                .shape = PumperShape{upTo(100)},
                .shift = PumperShift{upTo(100) - 50}});
            break;
        default: playing.sequencer.play({0, upTo(12)}); break;
        }
        const Sound more = playing.play(1 + upTo(2 * step));
        sound.insert(sound.end(), more.begin(), more.end());
    }
    CHECK(steepest(sound) < 1.01f / longestJump);
}

TEST_CASE("the amount of a track says how much of it goes through, and the others keep their exact samples")
{
    Playing playing(Pumper{.depth = PumperDepth{100}});
    playing.amounts = {};
    playing.amounts[0] = {0.5f};
    const TrackBlocks tracks = playing.buffers.blocks(64);
    playing.sequencer.render(playing.song, 64, playing.events);
    for (std::size_t track = 0; track < tracks.size(); ++track)
        for (const auto side : {tracks[track].left, tracks[track].right})
            std::ranges::fill(side, 0.1f * static_cast<float>(track + 1));
    playing.effect.follow(playing.settings, playing.amounts);
    playing.effect.letThrough(tracks, playing.sequencer.placeSince(playing.song, 64));
    CHECK(tracks[0].left[0] == doctest::Approx(0.05));
    CHECK(tracks[0].right[0] == doctest::Approx(0.05));
    for (std::size_t track = 1; track < tracks.size(); ++track)
        CHECK(std::ranges::count(tracks[track].left, 0.1f * static_cast<float>(track + 1)) == 64);
}

TEST_CASE("the tracks leave it in 20 ms, and come back to where it is then")
{
    const Pumper slow{.depth = PumperDepth{100}, .release = PumperRelease{98}};
    Playing playing(slow);
    playing.play(step);
    playing.amounts = allTracks(0);
    const Sound leaving = playing.play(step);
    CHECK(leaving[960] == 1);
    CHECK(steepest(leaving) < 1.0f / 900);
    playing.amounts = allTracks(1);
    const Sound coming = playing.play(step);
    CHECK(steepest(coming) < 1.0f / 900);
    CHECK(coming.back() == Playing(slow).play(3 * step).back());
}

TEST_CASE("a setting that is no number or out of range counts as the nearest one")
{
    const float noNumber = std::numeric_limits<float>::quiet_NaN();
    for (const bool sync : {true, false}) {
        Playing broken(Pumper{});
        broken.settings = {.sync = sync, .steps = PumperSteps{1}, .speed{noNumber}, .depth{1000},
            .attack{noNumber}, .hold{-1}, .release{noNumber}, .shape{-5}, .shift{-51}};
        Playing right(Pumper{.sync = sync,
            .steps = PumperSteps{1},
            .speed = PumperSpeed{PumperSpeed::lowest},
            .depth = PumperDepth{100},
            .attack = PumperAttack{0},
            .hold = PumperHold{0},
            .release = PumperRelease{0},
            .shape = PumperShape{0},
            .shift = PumperShift{-50}});
        CHECK(broken.play(beat) == right.play(beat));
    }
}

TEST_CASE("the screen gets how far the sound is down, also while no track goes through")
{
    const auto gainAt = [](float decibels) { return std::pow(10.0f, -decibels / 20); };
    const Pumper pumper{.depth = PumperDepth{100}, .attack = PumperAttack{20}, .shift = PumperShift{30}};
    Playing heard(pumper);
    Playing unheard(pumper);
    unheard.amounts = {};
    for (Playing* each : {&heard, &unheard})
        each->isOnScreen = true;
    const Sound asWithoutScreen = Playing(pumper).play(2 * beat);
    float highest = 0;
    float lowest = 1;
    Sound all;
    while (static_cast<int>(all.size()) < 2 * beat) {
        Sound sound;
        Sound whole;
        heard.playSlice(sound, 512);
        unheard.playSlice(whole, 512);
        CHECK(gainAt(heard.shown.last) == doctest::Approx(sound.back()).epsilon(0.0001));
        CHECK(std::abs(gainAt(heard.shown.most) - std::ranges::min(sound)) < 0.02f);
        CHECK(std::abs(gainAt(unheard.shown.last) - sound.back()) < 0.001f);
        CHECK(std::ranges::all_of(whole, [](float level) { return level == 1; }));
        highest = std::max(highest, gainAt(unheard.shown.last));
        lowest = std::min(lowest, gainAt(unheard.shown.most));
        all.insert(all.end(), sound.begin(), sound.end());
    }
    CHECK(highest > 0.99f);
    CHECK(lowest < 0.02f);
    all.resize(asWithoutScreen.size());
    CHECK(all == asWithoutScreen);

    heard.sequencer.stop();
    heard.play(backAfterStop + 1000);
    CHECK(heard.shown.last == 0);
    heard.shown = {.most = 3, .last = 3};
    heard.effect.leave();
    heard.effect.letThrough(heard.buffers.blocks(64), std::nullopt, &heard.shown);
    CHECK(heard.shown.last == 3); // Whatever comes in its place shows its own.
}

TEST_CASE("the gain in a picture of a whole round is the one that is heard")
{
    for (const Pumper& pumper : {Pumper{},
             tooLong,
             Pumper{.depth = PumperDepth{100}, .attack = PumperAttack{20}, .hold = PumperHold{10},
                 .release = PumperRelease{40}, .shape = PumperShape{20}, .shift = PumperShift{30}},
             Pumper{.depth = PumperDepth{45}, .attack = PumperAttack{0}, .hold = PumperHold{30},
                 .release = PumperRelease{0}, .shift = PumperShift{-25}}}) {
        const Sound heard = part(Playing(pumper).play(2 * beat), beat, beat);
        for (int frame = 0; frame < beat; frame += 50) {
            CAPTURE(frame);
            const double share = static_cast<double>(frame) / beat;
            const float drawn = gainInRound(pumper, share, static_cast<double>(shortestWay) / beat);
            CHECK(std::abs(heard[static_cast<std::size_t>(frame)] - drawn) < 0.01f);
        }
    }
}

TEST_CASE("the screen gets how loud the sound comes in at each place of a round, and where the song is")
{
    for (const auto direction : {PlayDirection::forwards, PlayDirection::backwards}) {
        CAPTURE(static_cast<int>(direction));
        Playing playing({.depth = PumperDepth{100}}, songWithFourPatterns(), direction);
        playing.isOnScreen = true;
        playing.amounts = allTracks(0.5f);
        const bool isForwards = direction == PlayDirection::forwards;
        playing.level = 0;
        playing.play(isForwards ? 0 : 3 * step); // To the first beat.
        for (int quarter = 0; quarter < 8; ++quarter) { // Loud in the first one after a beat.
            playing.level = quarter % 4 == 0 ? 1.0f : 0.25f;
            playing.play(step);
        }
        const WatchedRound::Seen seen = playing.round.look();
        CHECK(seen.seconds == doctest::Approx(0.5));
        CHECK(seen.share.value() == doctest::Approx(isForwards ? 1 : 0).epsilon(0.01));
        const auto loudnessAfter = [&](int points) { // As the song goes.
            return seen.loudness[static_cast<std::size_t>(isForwards ? points : WatchedRound::pointCount - 1 - points)];
        };
        CHECK(loudnessAfter(1) == 0.5f);
        CHECK(loudnessAfter(11) == 0.5f);
        CHECK(loudnessAfter(14) < 0.5f); // It goes down softly.
        CHECK(loudnessAfter(14) > 0.125f);
        CHECK(loudnessAfter(40) == 0.125f);

        playing.sequencer.stop();
        playing.play(1000);
        CHECK_FALSE(playing.round.look().share.has_value());
        CHECK(playing.round.look().loudness == seen.loudness);
    }
}

TEST_CASE("the screen gets a number at every moment while Depth slides to 100% and nothing is heard")
{
    for (const float from : {99.9f, 99.99f, 99.995f, 99.999f}) {
        for (int frames = 1; frames <= framesPerSlide; ++frames) {
            Playing playing({.depth = PumperDepth{100}, .hold = PumperHold{50}});
            playing.isOnScreen = true;
            playing.settings.depth = {from};
            playing.play(1000);
            playing.settings.depth = {100, true};
            Sound sound;
            playing.playSlice(sound, frames);
            CAPTURE(from);
            CAPTURE(frames);
            CHECK((playing.shown.last > 50 && playing.shown.last <= 100)); // Something that is not a number is neither.
            CHECK((playing.shown.most > 50 && playing.shown.most <= 100));
        }
    }
}
