#include "synth/mix/PumperEffect.h"

#include "core/playback/Sequencer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <random>
#include <utility>
#include <variant>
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

/// Plays a song without any notes, and lets a steady level of 1 go through a pumper. So what comes out is its gain, if
/// nobody gives it another sound.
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
        const TrackBlocks tracks = buffers.blocks(frames);
        for (const StereoBlock& track : tracks)
            for (const auto side : {track.left, track.right})
                for (std::size_t frame = 0; frame < side.size(); ++frame)
                    side[frame] = level * goingIn(framesPlayed + static_cast<int>(frame));
        framesPlayed += frames;
        const auto place = sequencer.state() == PlayState::playing
            ? std::optional(sequencer.placeSince(song, frames))
            : std::nullopt;
        const std::size_t allocations = allocationsOnThisThread();
        effect.follow(settings, amounts, sequencer.stepLength(song));
        effect.letThrough(tracks,
            place,
            isOnScreen ? &shown : nullptr,
            isOnScreen ? &round : nullptr,
            {.notes = notesFor(frames)},
            screen);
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

    /// Those of the song, and what was played by hand since the last slice.
    SidechainNotes notesFor(int frames)
    {
        SidechainNotes notes{.begin = std::exchange(keys, {}), .step = sequencer.stepsStarted()};
        for (const NoteEvent& event : events)
            if (std::holds_alternative<NoteStart>(event.action))
                notes.begin.set(static_cast<std::size_t>(event.track));
        notes.ahead = sequencer.stepsAhead(song, frames, stepsAhead);
        return notes;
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
    std::bitset<trackCount> keys;
    std::array<StepAhead, SidechainNotes::mostAhead> stepsAhead;
    int framesPlayed = 0;
    float level = 1; ///< Of what goes in.
    bool isOnScreen = false;
    Squash shown;
    WatchedRound round;
    WatchedSound* screen = nullptr;
    std::function<float(int)> goingIn = [](int) { return 1.0f; };
};

/// How loud a tone comes out during a long duck.
float loudnessInDuck(double hertz, const Pumper& pumper, float amount)
{
    Playing playing(pumper);
    playing.amounts = allTracks(amount);
    playing.goingIn = [=](int frame) {
        return static_cast<float>(std::sin(2 * std::numbers::pi * hertz * frame / sampleRate));
    };
    playing.play(12000);
    return std::ranges::max(playing.play(24000));
}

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

constexpr int kick = 4; ///< A track.

/// It listens to the kick. A round has 6000 frames, so a duck takes 10% and 20% and 40% of that.
constexpr Pumper listening{.steps = PumperSteps{1},
    .depth = PumperDepth{100},
    .attack = PumperAttack{10},
    .hold = PumperHold{20},
    .release = PumperRelease{40},
    .sidechain = Sidechain{kick + 1}};

Song withNotes(const std::vector<int>& steps, int track = kick)
{
    Song song = songWithFourPatterns();
    for (const int at : steps)
        slotIn(song, 0, {track, at}) = Note{};
    return song;
}

/// The last frames at which the sound is whole before it goes down.
std::vector<int> beginningsIn(const Sound& sound)
{
    std::vector<int> beginnings;
    for (std::size_t frame = 0; frame + 1 < sound.size(); ++frame)
        if (sound[frame] == 1 && sound[frame + 1] < 1)
            beginnings.push_back(static_cast<int>(frame));
    return beginnings;
}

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
    playing.effect.follow(playing.settings, playing.amounts, step);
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

TEST_CASE("the screen gets what comes out, all tracks together and each by its amount, and that changes no sound")
{
    constexpr int frames = 2 * step; // From the first beat on, so through a whole dip.
    for (const Pumper& pumper :
        {Pumper{.depth = PumperDepth{80}}, Pumper{.depth = PumperDepth{80}, .bassOnly = PumperBass{150}}}) {
        CAPTURE(pumper.bassOnly.has_value());
        WatchedSound screen;
        Playing unused(pumper);
        unused.screen = &screen;
        unused.amounts = {};
        unused.play(1000);
        CHECK(screen.framesHeard() == 0); // No track goes through.

        // A steady level with 480 Hz on it.
        const auto lowAndHigh = [](int frame) { return frame / 50 % 2 == 0 ? 1.0f : 0.5f; };
        Playing playing(pumper), withoutScreen(pumper);
        playing.goingIn = withoutScreen.goingIn = lowAndHigh;
        playing.screen = &screen;
        playing.amounts = {};
        playing.amounts[0] = {1};
        playing.amounts[5] = {0.5f}; // Half of it goes past the pumper.
        const Sound heard = playing.play(frames);
        CHECK(heard == withoutScreen.play(frames));
        REQUIRE(screen.framesHeard() == heard.size());
        Sound left(heard.size());
        Sound right(heard.size());
        screen.copyNewest({left, right});
        float furthest = 0;
        for (std::size_t frame = 0; frame < heard.size(); ++frame)
            furthest = std::max(furthest, std::abs(left[frame] - 1.5f * heard[frame]));
        CHECK(furthest < 0.0001f);
        CHECK(left == right);
        CHECK(std::ranges::min(left) < 0.31f);
        CHECK(std::ranges::max(left) > 1);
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

TEST_CASE("with a Sidechain, a duck begins on the sample of each note of that track, and the sound is whole in between")
{
    Song song = withNotes({0, 3, 6});
    slotIn(song, 0, {kick + 1, 5}) = Note{};
    slotIn(song, 0, {kick, 8}) = Stop{};
    song.shuffle = Shuffle{40};
    const int late = step / 5;
    const Sound sound = Playing(listening, song).play(12 * step);
    CHECK(beginningsIn(sound) == std::vector{0, 3 * step + late, 6 * step});
    for (const int start : {0, 3 * step + late, 6 * step}) {
        CHECK(std::ranges::is_sorted(part(sound, start, 600), std::greater{}));
        CHECK(sound[start + 300] == doctest::Approx(0.5).epsilon(0.001));
        CHECK(std::ranges::count(part(sound, start + 600, 1201), 0.0f) == 1201);
        CHECK(std::ranges::is_sorted(part(sound, start + 1800, 2400)));
        CHECK(sound[start + 3000] == doctest::Approx(0.5).epsilon(0.001));
    }
    CHECK(std::ranges::count(part(sound, 4201, 2 * step), 1.0f) == 2 * step);
}

TEST_CASE("with a Sidechain, Speed says how long a duck is, in steps or in time")
{
    const auto lengthOf = [](Pumper pumper) {
        const Sound sound = Playing(pumper, withNotes({0})).play(16 * step);
        return std::ranges::find_if(sound.rbegin(), sound.rend(), [](float gain) { return gain < 1; }).base()
            - sound.begin();
    };
    Pumper pumper = listening; // A duck is 70% of a round.
    CHECK(lengthOf(pumper) == doctest::Approx(0.7 * step).epsilon(0.01));
    pumper.steps = PumperSteps{8};
    CHECK(lengthOf(pumper) == doctest::Approx(0.7 * 8 * step).epsilon(0.01));
    pumper.steps = PumperSteps{2, 3};
    CHECK(lengthOf(pumper) == doctest::Approx(0.7 * 2 * step / 3).epsilon(0.01));
    pumper.sync = false;
    pumper.speed = PumperSpeed{25};
    CHECK(lengthOf(pumper) == doctest::Approx(0.7 * 19200).epsilon(0.01));
}

TEST_CASE("a note that comes before the end of a duck starts a new one from where the sound is then")
{
    Pumper pumper = listening;
    pumper.steps = PumperSteps{2};
    pumper.attack = PumperAttack{20}; // 2400 frames down and 2400 held, so the next note comes in the way back.
    const Sound sound = Playing(pumper, withNotes({4, 5})).play(10 * step);
    const float before = sound[5 * step];
    CHECK((before > 0.05f && before < 0.95f));
    CHECK(std::ranges::is_sorted(part(sound, 5 * step, 2400), std::greater{}));
    CHECK(sound[5 * step + 1200] == doctest::Approx(before / 2).epsilon(0.001));
    CHECK(std::ranges::count(part(sound, 5 * step + 2400, 2400), 0.0f) == 2400);
    CHECK(steepest(sound) < 1.6f / 2400);
    CHECK(sound.back() == 1);
}

TEST_CASE("Shift makes the duck of each note later, or earlier than the note")
{
    Pumper pumper = listening;
    pumper.steps = PumperSteps{4};
    pumper.release = PumperRelease{0};
    const auto beginnings = [&](int percent) {
        pumper.shift = PumperShift{percent};
        // The pattern is 8 steps long. So a duck can belong to a note of the round before or after.
        Song song = withNotes({1, 6});
        slotIn(song, 0, {0, 8}) = PatternBreak{};
        return beginningsIn(Playing(pumper, song).play(14 * step));
    };
    CHECK(beginnings(0) == std::vector{step, 6 * step, 9 * step});
    CHECK(beginnings(50) == std::vector{3 * step, 8 * step, 11 * step});
    CHECK(beginnings(-10) == std::vector{step - 2400, 6 * step - 2400, 9 * step - 2400, 14 * step - 2400});
    CHECK(beginnings(-50) == std::vector{0, 4 * step, 7 * step, 12 * step}); // The first one as early as it can be.
}

TEST_CASE("a silent song restart gives the first Sidechain note its dip after an early Shift")
{
    Pumper pumper = listening;
    pumper.shift = PumperShift{-10};
    Song song = withNotes({0});
    slotIn(song, 0, {0, 8}) = PatternBreak{};
    Playing playing(pumper, song);
    playing.sequencer.setOptions({.loopPattern = false, .repeatSong = true});
    const Sound first = playing.play(8 * step);
    REQUIRE(first.back() < 1);
    playing.effect.startAfresh();
    const Sound again = playing.play(step);
    CHECK(again[step / 5] < 0.01f);
}

TEST_CASE("a key starts a duck when it is played, never earlier, also while the song stands still")
{
    Pumper pumper = listening;
    pumper.shift = PumperShift{-30};
    Playing playing(pumper, withNotes({}));
    SUBCASE("while the song plays") {}
    SUBCASE("while it stands still") { playing.sequencer.stop(); }
    CHECK(playing.play(2 * step) == Sound(2 * step, 1.0f));
    playing.keys.set(kick);
    const Sound sound = playing.play(step);
    CHECK(beginningsIn(sound) == std::vector{0});
    CHECK(playing.play(1) == Sound{1.0f});
    CHECK(playing.effect.isAtRest());
    playing.keys.set(kick + 1);
    CHECK(playing.play(step) == Sound(step, 1.0f));
}

TEST_CASE("after a jump, a note starts its duck although others had begun before their notes")
{
    Pumper pumper = listening;
    pumper.steps = PumperSteps{8};
    pumper.attack = PumperAttack{0};
    pumper.hold = PumperHold{0};
    pumper.release = PumperRelease{0};
    pumper.shift = PumperShift{-25}; // Two steps.
    Playing playing(pumper, withNotes({4, 5, 6, 7}));
    CHECK(beginningsIn(playing.play(3 * step)) == std::vector{2 * step});
    playing.sequencer.jumpTo({0, 6}); // Its duck has not begun yet.
    CHECK(beginningsIn(playing.play(2 * step)).front() == 0);
}

TEST_CASE("backwards, a duck begins when its note is heard and goes the same way as forwards")
{
    const Sound sound = Playing(listening, withNotes({29, 26}), PlayDirection::backwards).play(10 * step);
    CHECK(beginningsIn(sound) == std::vector{2 * step, 5 * step});
    const Sound forwards = Playing(listening, withNotes({2, 5})).play(10 * step);
    CHECK(sound == forwards);
}

TEST_CASE("the ducks of notes are the same in blocks of any size, and nobody hears them from another track")
{
    for (const int percent : {-37, 0, 23}) {
        CAPTURE(percent);
        Pumper pumper = listening;
        pumper.steps = PumperSteps{3};
        pumper.shift = PumperShift{percent};
        Song song = withNotes({0, 1, 3, 7, 12, 13, 20});
        song.tempo = Tempo{97};
        song.shuffle = Shuffle{37};
        const Sound sound = Playing(pumper, song).play(100000);
        CHECK(Playing(pumper, song).play(100000, 64) == sound);
        CHECK(Playing(pumper, song).play(100000, 1) == sound);
        CHECK(steepest(sound) < 1.01f / longestJump);
        pumper.sidechain = Sidechain{kick + 2};
        CHECK(Playing(pumper, song).play(100000) == Sound(100000, 1.0f));
    }
}

TEST_CASE("a duck begins on the same sample in blocks of any size, also while Shift moves over its note")
{
    const auto play = [](int mostFrames) {
        Pumper pumper = listening;
        pumper.steps = PumperSteps{2};
        Playing playing(pumper, withNotes({1, 5}));
        Sound sound = playing.play(4 * step, mostFrames);
        playing.settings.shift = {-50}; // One step earlier. So the next duck is due before Shift has got there.
        const Sound more = playing.play(4 * step, mostFrames);
        sound.insert(sound.end(), more.begin(), more.end());
        return sound;
    };
    const Sound sound = play(512);
    CHECK(beginningsIn(sound).size() == 2);
    CHECK(play(64) == sound);
    CHECK(play(1) == sound);
}

TEST_CASE("the screen gets the ducks of notes, also while no track goes through, and a track comes in where they are")
{
    const auto gainAt = [](float decibels) { return std::pow(10.0f, -decibels / 20); };
    Pumper pumper = listening;
    pumper.steps = PumperSteps{4};
    pumper.depth = PumperDepth{80};
    const Song song = withNotes({1, 4});
    const Sound expected = Playing(pumper, song).play(6 * step);
    Playing unheard(pumper, song);
    unheard.amounts = {};
    unheard.isOnScreen = true;
    Sound sound;
    while (static_cast<int>(sound.size()) < 2 * step) {
        unheard.playSlice(sound, 256);
        CHECK(std::abs(gainAt(unheard.shown.last) - expected[sound.size() - 1]) < 0.001f);
    }
    CHECK(gainAt(unheard.shown.last) < 0.3f);
    CHECK(sound == Sound(sound.size(), 1.0f));
    unheard.amounts = allTracks(1);
    const Sound rest = unheard.play(4 * step);
    CHECK(part(rest, 960, 3 * step) == part(expected, static_cast<int>(sound.size()) + 960, 3 * step));
}

TEST_CASE("the screen gets each note of the chosen track, and the place in a round where its duck sounds the same")
{
    Pumper pumper = listening;
    pumper.steps = PumperSteps{4};
    pumper.shift = PumperShift{20};
    Playing playing(pumper, withNotes({1, 4}));
    playing.isOnScreen = true;
    Sound sound;
    const auto playUntil = [&](int frame) {
        while (static_cast<int>(sound.size()) < frame)
            playing.playSlice(sound, 32);
        return playing.round.look();
    };
    CHECK(playUntil(step).hits == 0);
    const WatchedRound::Seen atNote = playUntil(step + 32);
    CHECK(atNote.hits == 1);
    CHECK_FALSE(atNote.share.has_value()); // The duck comes later than its note.
    for (int frame = step + beat / 5 + 320; frame < step + beat / 5 + beat / 2; frame += 320) {
        CAPTURE(frame);
        const WatchedRound::Seen seen = playUntil(frame);
        CHECK(seen.seconds == doctest::Approx(0.5));
        const float drawn = gainInRound(pumper, seen.share.value(), static_cast<double>(shortestWay) / beat);
        CHECK(std::abs(drawn - sound[sound.size() - 33]) < 0.01f);
    }
    CHECK(playUntil(4 * step).hits == 1);
    playing.keys.set(kick);
    CHECK(playUntil(4 * step + 32).hits == 2); // Both at once.
    playing.sequencer.stop();
    playing.play(beat);
    CHECK_FALSE(playing.round.look().share.has_value());
    playing.keys.set(kick);
    playing.play(32);
    CHECK(playing.round.look().hits == 3);
}

TEST_CASE("with Bass only, the bass ducks and the rest stays as loud as it is, for each amount of a track")
{
    // The sound is down for a second.
    Pumper pumper{.sync = false, .speed = PumperSpeed{5}, .depth = PumperDepth{100}, .hold = PumperHold{50}};
    pumper.bassOnly = PumperBass{150};
    for (const float amount : {0.25f, 0.5f, 1.0f}) {
        CAPTURE(amount);
        const auto isAbout = [](float loudness) { return doctest::Approx(loudness).epsilon(0.01); };
        CHECK(loudnessInDuck(37.5, pumper, amount) + 1 == isAbout(1 - amount + 1));
        CHECK(loudnessInDuck(150, pumper, amount) == isAbout(1 - amount / 2));
        CHECK(loudnessInDuck(600, pumper, amount) == isAbout(1));
    }
    pumper.depth = PumperDepth{0};
    for (const double hertz : {37.5, 150.0, 600.0})
        CHECK(loudnessInDuck(hertz, pumper, 0.5f) == doctest::Approx(1).epsilon(0.01));
}

TEST_CASE("20 ms after Bass only is taken away, the pumper gives the exact samples of one that never had it")
{
    Playing playing(Pumper{.bassOnly = PumperBass{100}}), other(Pumper{});
    playing.play(step + 77);
    other.play(step + 77);
    playing.settings.bassOnly = {0};
    CHECK(playing.play(960) != other.play(960));
    CHECK(playing.play(beat) == other.play(beat));
    CHECK(playing.effect.isSilent());
}

TEST_CASE("with Bass only, a sound rings on for a moment when it ends, unless somebody ends that too")
{
    Playing playing(Pumper{.bassOnly = PumperBass{60}});
    playing.goingIn = [](int frame) { return frame < step ? 1.0f : 0.0f; };
    playing.play(step + 10);
    CHECK_FALSE(playing.effect.isSilent());
    SUBCASE("by itself") { playing.play(4800); }
    SUBCASE("at once") { playing.effect.turnDown({}); }
    CHECK(playing.effect.isSilent());
}

TEST_CASE("with Bass only, the tracks leave the pumper in 20 ms without a jump, whatever the size of the blocks is")
{
    const auto leaving = [](int mostFrames) {
        Playing playing(Pumper{.depth = PumperDepth{100}, .release = PumperRelease{98}, .bassOnly = PumperBass{500}});
        playing.play(step);
        playing.amounts = allTracks(0);
        return playing.play(step, mostFrames);
    };
    const Sound sound = leaving(512);
    CHECK(sound[900] != 1);
    CHECK(sound[960] == 1);
    CHECK(steepest(sound) < 1.0f / 500);
    CHECK(leaving(1) == sound);
    CHECK(leaving(333) == sound);
}

TEST_CASE("Bass only gives the same samples in blocks of any size, also after a sound that ends")
{
    const auto play = [](int mostFrames) {
        Playing playing(Pumper{.bassOnly = PumperBass{60}});
        playing.goingIn = [](int frame) { return frame % 3001 < 100 ? 0.001f : 0.0f; };
        return playing.play(beat, mostFrames);
    };
    const Sound sound = play(512);
    CHECK(std::ranges::count(sound, 0.0f) > beat / 4); // The rest of each sound is forgotten before the next one.
    CHECK(play(1) == sound);
    CHECK(play(333) == sound);
}

TEST_CASE("Bass only gives the same samples in blocks of any size, also while its frequency moves")
{
    const auto play = [](int mostFrames) {
        Playing playing(Pumper{.bassOnly = PumperBass{200}});
        playing.goingIn = [](int frame) { return static_cast<float>(frame % 97) / 97; };
        Sound sound = playing.play(step + 100, mostFrames);
        playing.settings.bassOnly = {400};
        const Sound more = playing.play(beat, mostFrames);
        sound.insert(sound.end(), more.begin(), more.end());
        return sound;
    };
    const Sound sound = play(512);
    CHECK(play(64) == sound);
    CHECK(play(333) == sound);
}

TEST_CASE("a pumper with a custom curve follows its points, respects Depth, Shift and Sidechain, and stays block-invariant")
{
    const PumperCurve curve = doublePumperCurve(); // (0,8), (16,15), (36,86), (56,35), (76,94), (100,96)
    const Pumper custom{.depth = PumperDepth{100}, .customCurve = curve};

    const auto playWith = [&](const Pumper& pumper, int mostFrames) {
        Playing playing(pumper);
        return playing.play(2 * beat, mostFrames);
    };
    const Sound sound = playWith(custom, 512);
    CHECK(playWith(custom, 1) == sound);
    CHECK(playWith(custom, 333) == sound);

    // Check key points along the second beat (after start-of-play transient):
    // 0% -> 0.08, 36% -> 0.86, 56% -> 0.35, 76% -> 0.94.
    const auto atPercent = [&](int percent) { return sound[static_cast<std::size_t>(beat + beat * percent / 100)]; };
    CHECK(atPercent(0) == doctest::Approx(0.08f).epsilon(0.02));
    CHECK(atPercent(36) == doctest::Approx(0.86f).epsilon(0.02));
    CHECK(atPercent(56) == doctest::Approx(0.35f).epsilon(0.02));
    CHECK(atPercent(76) == doctest::Approx(0.94f).epsilon(0.02));
    // Double dip: 56% is clearly quieter than both 36% and 76%.
    CHECK(atPercent(56) < atPercent(36) - 0.4f);
    CHECK(atPercent(56) < atPercent(76) - 0.5f);

    // Depth scales the custom curve; at Depth 0% every sample is untouched (1.0f).
    const Sound halfDepth = playWith(Pumper{.depth = PumperDepth{50}, .customCurve = curve}, 512);
    CHECK(halfDepth[static_cast<std::size_t>(beat + beat * 56 / 100)] == doctest::Approx(1.0f - 0.5f * (1.0f - 0.35f)).epsilon(0.02));
    const Sound zeroDepth = playWith(Pumper{.depth = PumperDepth{0}, .customCurve = curve}, 512);
    CHECK(std::ranges::all_of(zeroDepth, [](float s) { return s == 1.0f; }));

    // Shift moves the custom curve later by 25% of a round.
    const Sound shifted = playWith(Pumper{.depth = PumperDepth{100}, .shift = PumperShift{25}, .customCurve = curve}, 512);
    CHECK(shifted[static_cast<std::size_t>(beat + beat * 81 / 100)] == doctest::Approx(0.35f).epsilon(0.02));

    // Sidechain triggers one pass of the custom curve per note, and returns to 1.0f between notes.
    const auto playSidechain = [&](int mostFrames) {
        Song song = songWithFourPatterns();
        slotIn(song, 0, {1, 0}) = Note{};
        Playing playing(Pumper{.depth = PumperDepth{100}, .sidechain = Sidechain{2}, .customCurve = curve}, song);
        return playing.play(2 * beat, mostFrames);
    };
    const Sound sidechained = playSidechain(512);
    CHECK(playSidechain(1) == sidechained);
    CHECK(playSidechain(333) == sidechained);
    CHECK(sidechained[static_cast<std::size_t>(beat * 36 / 100)] == doctest::Approx(0.86f).epsilon(0.02));
    CHECK(sidechained[static_cast<std::size_t>(beat * 56 / 100)] == doctest::Approx(0.35f).epsilon(0.02));
    // Well after the one-round pass ends (with no second note), sound is back to 1.0f.
    CHECK(sidechained[static_cast<std::size_t>(beat + step)] == 1.0f);
}

TEST_CASE("a pumper without a custom curve stays bit-identical to the slider reference, and returning from a custom curve restores it smoothly")
{
    const Pumper sliderOnly{.depth = PumperDepth{80}, .attack = PumperAttack{5}, .hold = PumperHold{10},
        .release = PumperRelease{55}, .shape = PumperShape{35}, .shift = PumperShift{-10}};
    Playing baseline(sliderOnly);
    const Sound baselineSound = baseline.play(2 * beat);

    // Independent reference check for every frame using the exact float->double share precision (no hardcoded hash).
    const auto referenceGain = [&](int frame) -> float {
        const double share = static_cast<double>(frame % beat) / beat;
        const double shift = static_cast<double>(-10.0f / 100.0f);
        const double attack = static_cast<double>(5.0f / 100.0f);
        const double hold = static_cast<double>(10.0f / 100.0f);
        const double release = static_cast<double>(55.0f / 100.0f);
        const double shape = static_cast<double>(35.0f / 100.0f);
        const double sinceBeat = share - shift;
        const double sinceDuck = sinceBeat - std::floor(sinceBeat);
        const auto after = [&](double since) { return wayBack((since - hold) / release, shape); };
        const double open = sinceDuck < 1.0 - attack ? after(sinceDuck) : after(1.0 - attack) * sCurve((1.0 - sinceDuck) / attack);
        const float gain = 1.0f - (80.0f / 100.0f) * static_cast<float>(1.0 - open);
        return 1.0f + (gain - 1.0f);
    };
    for (int frame = 0; frame < 2 * beat; ++frame)
        REQUIRE(baselineSound[static_cast<std::size_t>(frame)] == referenceGain(frame));

    // Switching from custom curve back to slider curve transitions smoothly and then matches baseline bit-for-bit.
    Pumper withCustom = sliderOnly;
    withCustom.customCurve = doublePumperCurve();
    Playing live(withCustom);
    const Sound first = live.play(step);
    live.settings = asHeard(sliderOnly);
    const Sound afterSwitch = live.play(2 * beat - step);
    CHECK(steepest(afterSwitch) < 1.0f / 100); // Smooth, no click jump.
    for (int frame = beat; frame < 2 * beat; ++frame)
        CHECK(afterSwitch[static_cast<std::size_t>(frame - step)] == baselineSound[static_cast<std::size_t>(frame)]);
}
