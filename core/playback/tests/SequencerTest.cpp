#include "core/playback/Sequencer.h"
#include "core/playback/Timing.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <tuple>
#include <vector>

using namespace iconsequence;

namespace {

/// Plays a song in blocks of one size and lists the frame of every note start.
std::vector<std::int64_t> noteStarts(const Song& song, int blockSize, std::int64_t frames)
{
    Sequencer sequencer(44100.0);
    sequencer.play(startOfSong(song));
    std::vector<std::int64_t> starts;
    std::vector<NoteEvent> events;
    for (std::int64_t blockStart = 0; blockStart < frames; blockStart += blockSize) {
        events.clear();
        sequencer.render(song, blockSize, events);
        for (const NoteEvent& event : events)
            if (std::holds_alternative<NoteStart>(event.action))
                starts.push_back(blockStart + event.frame);
    }
    return starts;
}

Song songWithNoteOnEveryStep()
{
    Song song = songWithFourPatterns();
    for (int step = 0; step < stepCount; ++step)
        song.patterns[0].at({0, step}) = Note{};
    return song;
}

} // namespace

TEST_CASE("each step starts on the nearest sample, in blocks of any size")
{
    // At 120 beats a minute a step is 5512.5 samples.
    for (const int blockSize : {1, 64, 511, 4096, 60000}) {
        const auto starts = noteStarts(songWithNoteOnEveryStep(), blockSize, 60000);
        REQUIRE(starts.size() >= 5);
        CHECK(starts[0] == 0);
        CHECK(starts[1] == 5513);
        CHECK(starts[2] == 11025);
        CHECK(starts[3] == 16538);
        CHECK(starts[4] == 22050);
    }
}

TEST_CASE("timing does not drift")
{
    // At 97 beats a minute a step is 6819.587... samples. Step 9700 is due after exactly 1500 seconds.
    Song song = songWithNoteOnEveryStep();
    song.tempo = Tempo{97};
    const auto starts = noteStarts(song, 4096, 66150001);
    REQUIRE(starts.size() > 9700);
    CHECK(starts[9700] == 66150000);
}

TEST_CASE("at half speed every step lasts exactly twice as long, at any tempo and shuffle")
{
    for (const int tempo : {40, 97, 120, 280})
        for (const int shuffle : {0, 37, 100})
            for (const int blockSize : {64, 511, 60000}) {
                CAPTURE(tempo);
                CAPTURE(shuffle);
                CAPTURE(blockSize);
                Song song = songWithNoteOnEveryStep();
                song.tempo = Tempo{tempo};
                song.shuffle = Shuffle{shuffle};
                Sequencer sequencer(44100);
                sequencer.setHalfSpeed(true);
                sequencer.play(startOfSong(song));
                std::vector<NoteEvent> events;
                const double stepLength = 2 * framesPerStep(song.tempo, 44100);
                int step = 0, wrong = 0;
                for (std::int64_t blockStart = 0; step < 2 * stepCount; blockStart += blockSize) {
                    events.clear();
                    sequencer.render(song, blockSize, events);
                    for (const NoteEvent& event : events) {
                        const auto atFullSpeed = exactFrame(
                            static_cast<double>(stepStartTick(step++, song.shuffle)), song.tempo, 44100);
                        wrong += blockStart + event.frame != std::llround(2 * atFullSpeed);
                        wrong += std::get<NoteStart>(event.action).framesPerStep != stepLength;
                    }
                }
                CHECK(wrong == 0);
            }
}

TEST_CASE("half speed in the middle of a step counts from where the music has got to")
{
    const Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(48000);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 9000, events); // One and a half steps of 6000 samples.
    events.clear();
    sequencer.setHalfSpeed(true);
    CHECK(sequencer.framesLeftInStep(song) == 6000);
    sequencer.render(song, 9000, events); // The other half takes twice as long.
    REQUIRE(events.size() == 1);
    CHECK(events[0].frame == 6000);
    CHECK(std::get<NoteStart>(events[0].action).step == 2);

    events.clear();
    sequencer.setHalfSpeed(false); // After a quarter of step 3.
    sequencer.render(song, 4501, events);
    REQUIRE(events.size() == 1);
    CHECK(events[0].frame == 4500);
    CHECK(std::get<NoteStart>(events[0].action).step == 3);
}

TEST_CASE("however often half speed is switched, no step is left out or played twice")
{
    const Song song = songWithNoteOnEveryStep();
    std::mt19937 dice(415);
    Sequencer sequencer(44100);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    for (int block = 0; block < 20000; ++block) {
        sequencer.setHalfSpeed(dice() % 2 == 0);
        sequencer.render(song, static_cast<int>(1 + dice() % 700), events);
    }
    REQUIRE(events.size() > 800);
    int wrong = 0;
    for (std::size_t index = 0; index < events.size(); ++index)
        wrong += std::get<NoteStart>(events[index].action).step != static_cast<int>(index % stepCount);
    CHECK(wrong == 0);
}

TEST_CASE("a tempo change is heard from where the music has got to")
{
    Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(48000.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 9000, events); // One and a half steps of 6000 samples.
    song.tempo = Tempo{60};
    events.clear();
    sequencer.render(song, 6001, events); // Half a step of 12000 samples is left.
    REQUIRE(events.size() == 1);
    CHECK(events[0].frame == 6000);
    CHECK(std::get<NoteStart>(events[0].action).framesPerStep == 12000.0);
}

TEST_CASE("many tempo changes move no step from its exact sample")
{
    // Half an hour at 120, where a step is 5512.5 samples. Then the tempo wavers around 120 and is back
    // where it would have been after 192,000 samples.
    Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(44100);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 66150000, events);
    for (int pair = 0; pair < 200; ++pair)
        for (const int tempo : {119, 121}) {
            song.tempo = Tempo{tempo};
            sequencer.render(song, 480, events);
        }
    song.tempo = Tempo{120};
    events.clear();
    sequencer.render(song, 2000, events);
    REQUIRE_FALSE(events.empty());
    CHECK(66150000 + 200 * 960 + events[0].frame == 66342938); // Step 12,036 is due at 66,342,937.5.
}

TEST_CASE("full shuffle makes every second step late by half a step")
{
    Song song = songWithNoteOnEveryStep();
    song.shuffle = Shuffle{100};
    const auto starts = noteStarts(song, 512, 60000);
    CHECK(starts[1] == 8269); // 5512.5 x 1.5 = 8268.75
    CHECK(starts[2] == 11025);
    CHECK(starts[3] == 19294); // 11025 + 8268.75 = 19293.75
}

TEST_CASE("a note says by how much its sample is late or early")
{
    // At 97 beats a minute a step is 6819.587 samples, so step 2 is due at 6819.587 and step 3 at 13639.175.
    Song song = songWithNoteOnEveryStep();
    song.tempo = Tempo{97};
    Sequencer sequencer(44100);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 14000, events);
    REQUIRE(events.size() == 3);
    const auto samplesLate = [&](std::size_t index) {
        const auto& note = std::get<NoteStart>(events[index].action);
        return note.stepsLate * note.framesPerStep;
    };
    CHECK(samplesLate(0) == 0.0);
    CHECK(events[1].frame == 6820);
    CHECK(samplesLate(1) == doctest::Approx(40.0 / 97));
    CHECK(events[2].frame == 13639);
    CHECK(samplesLate(2) == doctest::Approx(-17.0 / 97));
}

TEST_CASE("without its lateness, each note is at its exact place in the music, whatever the tempo and the shuffle")
{
    // The place is added up here from the length of a step in each block. Some blocks hold several steps, and most do
    // not begin on one. Half the tempo is also what SLOW does to a step.
    for (const double rate : {8000.0, 44100.0, 48000.0})
        for (const int shuffle : {0, 37, 100})
            for (const int blockFrames : {64, 511, 30000}) {
                CAPTURE(rate);
                CAPTURE(shuffle);
                CAPTURE(blockFrames);
                Song song = songWithNoteOnEveryStep();
                song.shuffle = Shuffle{shuffle};
                Sequencer sequencer(rate);
                sequencer.play(startOfSong(song));
                std::vector<NoteEvent> events;
                double stepsPlayed = 0;
                double furthest = 0;
                int step = 0;
                for (int block = 0; step < 100; ++block) {
                    song.tempo = Tempo{std::vector{120, 60, 97, 280, 40, 133}[static_cast<std::size_t>(block % 6)]};
                    events.clear();
                    sequencer.render(song, blockFrames, events);
                    const double stepLength = framesPerStep(song.tempo, rate);
                    for (const NoteEvent& event : events) {
                        const double place = stepsPlayed + event.frame / stepLength;
                        const double exact = static_cast<double>(stepStartTick(step++, song.shuffle)) / ticksPerStep;
                        const double late = std::get<NoteStart>(event.action).stepsLate;
                        furthest = std::max(furthest, std::abs(place - late - exact));
                    }
                    stepsPlayed += blockFrames / stepLength;
                }
                CHECK(furthest < 1e-9);
            }
}

TEST_CASE("a step that is late because the shuffle was turned down counts from where it starts")
{
    // Step 2 is due at 8268.75 with full shuffle, and at 5512.5 without.
    Song song = songWithNoteOnEveryStep();
    song.shuffle = Shuffle{100};
    Sequencer sequencer(44100);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 7000, events);
    song.shuffle = Shuffle{0};
    events.clear();
    sequencer.render(song, 5000, events);
    REQUIRE(events.size() == 2);
    CHECK(events[0].frame == 0);
    CHECK(std::get<NoteStart>(events[0].action).stepsLate == 0.0);
    CHECK(events[1].frame == 4025); // Step 3 is on its place again.
    CHECK(std::get<NoteStart>(events[1].action).stepsLate == 0.0);
}

TEST_CASE("a break ends the pattern early and the next one starts there")
{
    Song song = songWithNoteOnEveryStep();
    slotIn(song, 0, {5, 3}) = PatternBreak{};
    Sequencer sequencer(44100.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 16538, events);
    CHECK(sequencer.position().step == 2);
    sequencer.render(song, 1, events);
    CHECK(sequencer.position().step == 0);
}

TEST_CASE("playback ends with a reason when nothing can play")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = PatternBreak{};
    Sequencer sequencer(44100.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 512, events);
    CHECK(sequencer.state() == PlayState::nothingToPlay);
}

TEST_CASE("an edit that puts a break before the playhead moves on to the next pattern")
{
    Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(44100.0);
    sequencer.play({0, 10});
    std::vector<NoteEvent> events;
    sequencer.render(song, 512, events);
    REQUIRE(sequencer.position().step == 10);
    song.patterns[0].at({0, 4}) = PatternBreak{};
    sequencer.render(song, 5512, events);
    CHECK(sequencer.position().step == 0);
}

TEST_CASE("a song that does not repeat ends and lets go of every track")
{
    const Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(44100.0);
    sequencer.setOptions({.loopPattern = false, .repeatSong = false});
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 176400, events); // 32 steps of 5512.5 samples
    CHECK(sequencer.state() == PlayState::playing);
    events.clear();
    sequencer.render(song, 1, events);
    CHECK(sequencer.state() == PlayState::songEnded);
    CHECK(events.size() == trackCount);
}

namespace {

/// Two full patterns of notes, one after the other, with a step of 6000 samples.
struct TwoPatterns {
    TwoPatterns()
    {
        song = songWithNoteOnEveryStep();
        Pattern second = song.patterns[0];
        second.id = PatternId{2};
        second.identity = Identity();
        song.patterns = {song.patterns[0], second};
        song.order = inFirstRow({song.patterns[0].id, second.id});
        sequencer.play({0, 0});
    }

    /// Plays this many samples and gives the frame of each note start, counted from Play.
    std::vector<int> play(int frames)
    {
        events.clear();
        sequencer.render(song, frames, events);
        std::vector<int> starts;
        for (const NoteEvent& event : events)
            if (std::holds_alternative<NoteStart>(event.action))
                starts.push_back(played + event.frame);
        played += frames;
        return starts;
    }

    Song song;
    Sequencer sequencer{48000.0};
    std::vector<NoteEvent> events;
    int played = 0;
};

} // namespace

TEST_CASE("a jump waits for the step that plays now to end")
{
    TwoPatterns two;
    two.play(6100); // Into step 2.
    two.sequencer.jumpTo({0, 20});
    CHECK(two.play(5900).empty());
    CHECK(two.sequencer.position().step == 1);
    CHECK(two.play(6001) == std::vector{12000, 18000});
    CHECK(two.sequencer.position() == PlayPosition{0, 21});
}

TEST_CASE("a jump to a step on or after a break is ignored, and playback goes on in order")
{
    TwoPatterns two;
    two.play(100);
    two.sequencer.jumpTo({0, 9});
    two.song.patterns[0].at({2, 9}) = PatternBreak{}; // Put there after the tap, before the step ends.
    two.play(6000);
    CHECK(two.sequencer.position() == PlayPosition{0, 1});
    two.play(6000);
    CHECK(two.sequencer.position().step == 2);
}

TEST_CASE("a jump into another pattern counts only the break in that pattern")
{
    TwoPatterns two;
    two.song.patterns[0].at({0, 5}) = PatternBreak{};
    two.song.patterns[1].at({0, 9}) = PatternBreak{};
    two.play(6100); // Step 2 of the first pattern.

    two.sequencer.jumpTo({1, 9}); // On the break of the second pattern.
    two.play(6000);
    CHECK(two.sequencer.position() == PlayPosition{0, 2});

    two.sequencer.jumpTo({1, 7}); // After the break of the first, before that of the second.
    two.play(5800);
    CHECK(two.sequencer.position() == PlayPosition{0, 2});
    CHECK(two.play(200) == std::vector{18000});
    CHECK(two.sequencer.position() == PlayPosition{1, 7});

    two.play(6000 * 2); // The second pattern ends, and the song goes round to its start.
    CHECK(two.sequencer.position() == PlayPosition{0, 0});
}

TEST_CASE("after a jump to a late step, the shuffle stays in place")
{
    TwoPatterns two;
    two.song.shuffle = Shuffle{100};
    CHECK(two.play(1) == std::vector{0});
    two.sequencer.jumpTo({1, 5}); // Step 6 is a short one.
    CHECK(two.play(23000) == std::vector{9000, 12000, 21000});
}

TEST_CASE("a song says which step another one has to play next to take its place, and how late that is")
{
    Song song = songWithNoteOnEveryStep();
    song.shuffle = Shuffle{40};
    slotIn(song, 0, {5, 9}) = PatternBreak{};
    Sequencer sequencer(44100);
    std::vector<NoteEvent> events;
    for (const auto& [playing, next, ticksLate] :
         {std::tuple(0, 1, 40), std::tuple(1, 2, 0), std::tuple(6, 7, 40), std::tuple(8, 0, 0)}) {
        CAPTURE(playing);
        sequencer.play({0, playing});
        sequencer.render(song, 10, events);
        CHECK(sequencer.nextStep(song).step == next);
        CHECK(sequencer.nextStep(song).ticksLate == ticksLate);
    }
}

TEST_CASE("a jump that waits says which step another song has to play next, unless it cannot happen")
{
    Song song = songWithNoteOnEveryStep();
    song.shuffle = Shuffle{40};
    song.patterns.push_back({.id = patternWithNumber(rowCount)});
    song.order.push_back(Column::with(patternWithNumber(rowCount)));
    slotIn(song, 1, {0, 9}) = PatternBreak{};
    const auto nextAfter = [&song](int playing, const auto& jump) {
        Sequencer sequencer(44100);
        std::vector<NoteEvent> events;
        sequencer.play({0, playing});
        jump(sequencer);
        sequencer.render(song, 10, events);
        const Sequencer::NextStep next = sequencer.nextStep(song);
        return std::pair(next.step, next.ticksLate);
    };
    CHECK(nextAfter(4, [](Sequencer& sequencer) { sequencer.jumpTo({0, 20}); }) == std::pair(20, 0));
    CHECK(nextAfter(4, [](Sequencer& sequencer) { sequencer.jumpTo({1, 3}); }) == std::pair(3, 40));
    CHECK(nextAfter(4, [](Sequencer& sequencer) { sequencer.jumpTo({1, 9}); }) == std::pair(5, 40));
    CHECK(nextAfter(4, [](Sequencer& sequencer) { sequencer.jumpTo({2, 0}); }) == std::pair(5, 40));
    CHECK(nextAfter(6, [](Sequencer& sequencer) { sequencer.jumpToPlace(1); }) == std::pair(7, 40));
    CHECK(nextAfter(8, [](Sequencer& sequencer) { sequencer.jumpToPlace(1); }) == std::pair(0, 0));
}

TEST_CASE("a jump counts for the next step of another song as soon as it is asked for")
{
    const Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(44100);
    std::vector<NoteEvent> events;
    sequencer.play({0, 4});
    sequencer.render(song, 10, events);
    CHECK(sequencer.nextStep(song).step == 5);
    sequencer.jumpTo({0, 20});
    CHECK(sequencer.nextStep(song).step == 20);
}

TEST_CASE("a song says which step comes after this one, and then that one plays")
{
    Song song = songWithNoteOnEveryStep();
    song.patterns[0].at({0, 12}) = PatternBreak{};
    song.order.resize(3, song.order.front());
    for (Column& column : song.order)
        column.identity = Identity();
    std::mt19937 random(8);
    const auto below = [&](int limit) { return static_cast<int>(random() % static_cast<unsigned>(limit)); };
    for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards})
        for (const PlayOptions& options : {PlayOptions{}, PlayOptions{.loopPattern = true},
                 PlayOptions{.repeatSong = false}, PlayOptions{.loopPattern = true, .group = PlaceRange{1, 2}}}) {
            Sequencer sequencer(44100);
            sequencer.setDirection(direction);
            sequencer.setOptions(options);
            std::vector<NoteEvent> events;
            for (int visit = 0; visit < 300; ++visit) {
                CAPTURE(visit);
                if (sequencer.state() != PlayState::playing)
                    sequencer.play({1, 3});
                sequencer.render(song, 10, events);
                if (below(8) == 0)
                    sequencer.jumpTo({below(4), below(15)}); // Some of these do not exist.
                if (below(12) == 0)
                    sequencer.jumpToPlace(below(4));
                if (below(2) == 0)
                    sequencer.render(song, 10, events);
                const int step = sequencer.position().step;
                const auto after = sequencer.stepAfter(song);
                sequencer.render(song, static_cast<int>(sequencer.framesLeftInStep(song)) + 1, events);
                REQUIRE(after.has_value() == (sequencer.state() == PlayState::playing));
                if (!after)
                    continue;
                CHECK(sequencer.position() == after->position);
                CHECK(sequencer.startedAnew() == after->startsAnew);
                const int follows = direction == PlayDirection::forwards ? step + 1 : step - 1;
                CHECK(after->isInSameColumn == (!after->startsAnew && after->position.step == follows));
            }
        }
}

TEST_CASE("a song that takes the place of a late step makes that one shorter, and then its own shuffle counts")
{
    // At 120 beats a minute a step is 6000 samples at this rate, and a tick is 30.
    Song song = songWithNoteOnEveryStep();
    song.shuffle = Shuffle{20};
    struct Case {
        int from, ticksLate;
        std::vector<int> expected;
    };
    const std::vector<Case> cases{{3, 60, {0, 4200, 10800, 16200}},
        {3, 0, {0, 6000, 12600, 18000}},
        {3, 20, {0, 5400, 12000, 17400}},
        {4, 0, {0, 6600, 12000, 18600}},
        {0, 100, {0, 3600, 9000, 15600}}};
    for (const auto& [from, ticksLate, expected] : cases) {
        CAPTURE(from);
        CAPTURE(ticksLate);
        Sequencer sequencer(48000);
        sequencer.play({0, from}, RingingNotes::letGo, ticksLate);
        std::vector<NoteEvent> events;
        sequencer.render(song, 19000, events);
        std::vector<int> starts;
        for (const NoteEvent& event : events) {
            if (const auto* start = std::get_if<NoteStart>(&event.action)) {
                starts.push_back(event.frame);
                CHECK(start->stepsLate == 0.0);
            }
        }
        CHECK(starts == expected);
    }
}

TEST_CASE("play on or after a break starts at step 1 of the same pattern")
{
    TwoPatterns two;
    two.song.patterns[0].at({1, 10}) = PatternBreak{};
    two.sequencer.play({0, 10});
    two.play(1);
    CHECK(two.sequencer.position() == PlayPosition{0, 0});
}

TEST_CASE("a jump while stopped does nothing")
{
    TwoPatterns two;
    two.play(100);
    two.sequencer.stop();
    two.sequencer.jumpTo({1, 4});
    two.play(12000);
    CHECK(two.sequencer.state() == PlayState::stopped);
    CHECK(two.sequencer.position() == PlayPosition{0, 0});
}

TEST_CASE("each note says which step it stands on")
{
    TwoPatterns two;
    two.play(6000 * 3);
    std::vector<int> steps;
    for (const NoteEvent& event : two.events)
        if (const auto* start = std::get_if<NoteStart>(&event.action))
            steps.push_back(start->step);
    CHECK(steps == std::vector{0, 1, 2});
}

TEST_CASE("carrying on from another sequencer replaces what was asked before")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 7}) = Note{};
    std::vector<NoteEvent> events;
    const Sequencer stopped(48000);

    Sequencer waitsToStart(48000);
    waitsToStart.play({0, 7});
    waitsToStart.carryOnFrom(stopped);
    waitsToStart.render(song, 1, events);
    CHECK(events.empty());
    CHECK(waitsToStart.state() == PlayState::stopped);

    Sequencer waitsToRelease(48000);
    waitsToRelease.play({0, 7});
    waitsToRelease.stop();
    waitsToRelease.carryOnFrom(stopped);
    waitsToRelease.render(song, 1, events);
    CHECK(events.empty());
}

namespace {

struct ReleaseAt {
    int frame;
    int track;

    friend bool operator==(const ReleaseAt&, const ReleaseAt&) = default;
};

std::vector<ReleaseAt> releasesIn(const std::vector<NoteEvent>& events)
{
    std::vector<ReleaseAt> releases;
    for (const NoteEvent& event : events)
        if (std::holds_alternative<NoteRelease>(event.action))
            releases.push_back({event.frame, event.track});
    return releases;
}

} // namespace

TEST_CASE("a step that somebody plays by hand is left out once, on that track only")
{
    TwoPatterns two;
    two.song.patterns[0].at({0, 3}) = PatternBreak{};
    two.song.patterns[0].at({2, 1}) = Note{};
    two.sequencer.setOptions({.loopPattern = true});
    two.play(100);
    two.sequencer.leaveOut(0, 2);
    two.play(11900);
    REQUIRE(two.events.size() == 1);
    CHECK(two.events.front().track == 2);
    CHECK(two.play(18000) == std::vector{12000, 18000, 24000, 24000}); // Step 2 of the next pass has both notes.
}

TEST_CASE("nothing is left out after another start or a stop, but the step after a jump is")
{
    TwoPatterns two;
    two.play(100);
    two.sequencer.leaveOut(0, 2);

    SUBCASE("a jump")
    {
        two.sequencer.jumpTo({1, 4});
        CHECK(two.play(12000) == std::vector{12000});
    }
    SUBCASE("a jump to a place")
    {
        two.sequencer.jumpToPlace(1);
        CHECK(two.play(12000) == std::vector{12000});
    }
    SUBCASE("another start")
    {
        two.sequencer.play({0, 0});
        CHECK(two.play(6000) == std::vector{100});
    }
    SUBCASE("a stop")
    {
        two.sequencer.stop();
        two.sequencer.play({0, 0});
        CHECK(two.play(6000) == std::vector{100});
    }
}

TEST_CASE("a track is let go on the sample where the step begins")
{
    Song song = makeNewSong();
    Sequencer sequencer(48000.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 100, events);
    sequencer.letGoAt(3, 3);
    events.clear();

    SUBCASE("which is empty")
    {
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events) == std::vector{ReleaseAt{11900, 3}});
    }
    SUBCASE("unless a note stands there")
    {
        song.patterns[0].at({3, 2}) = Note{};
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events).empty());
        CHECK(events.size() == 1);
    }
    SUBCASE("or after the glides that stand there")
    {
        song.patterns[0].at({3, 2}) = Note{.glide = true};
        song.patterns[0].at({3, 3}) = Note{.glide = true};
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events) == std::vector{ReleaseAt{23900, 3}});
    }
    SUBCASE("also when a glide stands before it")
    {
        song.patterns[0].at({3, 1}) = Note{.glide = true};
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events) == std::vector{ReleaseAt{11900, 3}});
    }
    SUBCASE("also when the note that stands there is left out")
    {
        song.patterns[0].at({3, 2}) = Note{};
        sequencer.leaveOut(3, 3);
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events) == std::vector{ReleaseAt{11900, 3}});
        CHECK(events.size() == 1);
    }
    SUBCASE("and only once when a stop stands there")
    {
        song.patterns[0].at({3, 2}) = Stop{};
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events) == std::vector{ReleaseAt{11900, 3}});
    }
    SUBCASE("unless the song has needed it before")
    {
        song.patterns[0].at({3, 1}) = Note{};
        sequencer.render(song, 60000, events);
        CHECK(releasesIn(events).empty());
        CHECK(events.size() == 1);
    }
    SUBCASE("unless it is held again")
    {
        sequencer.keepHolding(3);
        sequencer.render(song, 60000, events);
        CHECK(events.empty());
    }
}

TEST_CASE("note offsets follow each shuffled step through the last step and loop")
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{150};
    song.shuffle = Shuffle{60};
    song.patterns[0].at({0, 0}) = Note{.offset = NoteOffset{12}};
    song.patterns[0].at({1, 0}) = Note{.offset = NoteOffset{8}};
    song.patterns[0].at({2, 0}) = Note{};
    song.patterns[0].at({0, 1}) = Note{.offset = NoteOffset{12}};
    song.patterns[0].at({1, 1}) = Note{.offset = NoteOffset{21}};
    song.patterns[0].at({0, 2}) = PatternBreak{};

    // Half of 130 ms and 70 ms puts the hits at 65 ms and 165 ms.
    const std::vector<std::int64_t> expected{0, 1911, 2867, 7277, 8434, 8820};
    for (const int block : {1, 257, 8821})
        CHECK(noteStarts(song, block, 8821) == expected);
}

TEST_CASE("each note offset stays inside the last step of a full pattern")
{
    Song song = songWithFourPatterns();
    song.shuffle = Shuffle{100};
    song.tempo = Tempo{150};
    constexpr int end = stepCount * 4410;
    constexpr int last = end - 2205;
    for (const int parts : NoteOffset::choices) {
        CAPTURE(parts);
        song.patterns[0].at({0, stepCount - 1}) = Note{.offset = NoteOffset{parts}};
        const auto starts = noteStarts(song, 511, end);
        REQUIRE(starts.size() == 1);
        CHECK(starts.front() == last + std::llround(2205.0 * parts / 24));
        CHECK(starts.front() < end);
    }
}

TEST_CASE("a pending note offset follows a speed change and disappears on stop")
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{150};
    song.patterns[0].at({0, 0}) = Note{.offset = NoteOffset{12}};
    Sequencer sequencer(48000);
    std::vector<NoteEvent> events;
    sequencer.play(startOfSong(song));
    sequencer.render(song, 1200, events);
    CHECK(events.empty());
    sequencer.setHalfSpeed(true);
    events.reserve(Sequencer::mostEvents(2401, 48000));
    const auto before = allocationsOnThisThread();
    sequencer.render(song, 2401, events);
    CHECK(allocationsOnThisThread() == before);
    REQUIRE(events.size() == 1);
    CHECK(events.front().frame == 2400);
    sequencer.play(startOfSong(song));
    sequencer.render(song, 1, events);
    sequencer.stop();
    events.clear();
    sequencer.render(song, 9600, events);
    CHECK(std::ranges::none_of(events, [](const NoteEvent& event) {
        return std::holds_alternative<NoteStart>(event.action);
    }));
}
