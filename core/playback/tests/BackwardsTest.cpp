// The song played backwards. The grid is mirrored: the right edge of a step is its beginning and the left one its end.

#include "core/playback/PlaceInPattern.h"
#include "core/playback/Sequencer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int framesInStep = 6000; // At 120 beats per minute.

class Dice {
public:
    explicit Dice(unsigned seed) : random(seed) {}
    int below(int limit) { return static_cast<int>(random() % static_cast<unsigned>(limit)); }

private:
    std::mt19937 random;
};

/// Some notes, stops and breaks in four patterns, which stand in five columns. Column 4 has a break on step 1.
Song randomSong(Dice& dice)
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{60 + dice.below(200)};
    for (Pattern& pattern : song.patterns) {
        const auto anySlot = [&]() -> Slot& {
            return pattern.at({dice.below(tracksInPattern), dice.below(stepCount)});
        };
        for (int count = 0; count < 40; ++count)
            anySlot() = Note{.pitch = Pitch{40 + dice.below(60)}};
        for (int count = 0; count < 8; ++count)
            anySlot() = Stop{};
    }
    song.patterns[1].at({2, 20 + dice.below(12)}) = PatternBreak{};
    song.patterns[2].at({1, 5 + dice.below(12)}) = PatternBreak{};
    song.patterns.push_back({.id = patternWithNumber(4)});
    song.patterns.back().at({0, 0}) = PatternBreak{};
    song.order = inFirstRow({patternWithNumber(0), patternWithNumber(1), patternWithNumber(2), patternWithNumber(4),
        patternWithNumber(3)});
    song.order[0].at(1) = patternWithNumber(3);
    song.order[2].at(3) = patternWithNumber(0);
    return song;
}

/// The same song, written the other way round by hand. Each column gets patterns of its own, because a break of one
/// pattern ends the whole column.
Song turnedAround(const Song& song)
{
    Song turned = song;
    turned.patterns.clear();
    turned.order.clear();
    for (auto column = song.order.rbegin(); column != song.order.rend(); ++column) {
        const int steps = playedStepCount(song, *column);
        Column& other = turned.order.emplace_back();
        for (int row = 0; row < rowCount; ++row) {
            if (!column->at(row))
                continue;
            Pattern pattern{.id = patternWithNumber(static_cast<int>(turned.patterns.size()))};
            for (int track = 0; track < tracksInPattern; ++track)
                for (int step = 0; step < steps; ++step)
                    pattern.at({track, step}) = song.findPattern(*column->at(row))->at({track, steps - 1 - step});
            if (steps < stepCount)
                pattern.at({0, steps}) = PatternBreak{};
            other.at(row) = pattern.id;
            turned.patterns.push_back(pattern);
        }
    }
    return turned;
}

struct Heard {
    std::int64_t frame;
    NoteEvent event;
};

/// Plays on in blocks of these sizes, taken in turn, and lists what the tracks are told.
std::vector<Heard> play(Sequencer& sequencer, const Song& song, std::int64_t frames)
{
    std::vector<Heard> heard;
    std::vector<NoteEvent> events;
    std::int64_t made = 0;
    const std::vector<std::int64_t> sizes{1, 700, 64, 9000};
    for (std::size_t block = 0; made < frames; ++block) {
        const int size = static_cast<int>(std::min(sizes[block % sizes.size()], frames - made));
        events.clear();
        sequencer.render(song, size, events);
        for (const NoteEvent& event : events)
            heard.push_back({made + event.frame, event});
        made += size;
    }
    return heard;
}

/// Everything but the number of the step, which only the noise of a sound goes by.
bool isSame(const Heard& one, const Heard& other)
{
    if (one.frame != other.frame || one.event.track != other.event.track
        || one.event.action.index() != other.event.action.index())
        return false;
    const auto* note = std::get_if<NoteStart>(&one.event.action);
    const auto* same = std::get_if<NoteStart>(&other.event.action);
    return !note
        || (note->note == same->note && note->framesPerStep == same->framesPerStep
            && note->stepsLate == same->stepsLate);
}

/// The steps that begin while this many frames go by, and when.
struct Visit {
    std::int64_t frame;
    int place;
    int step;

    friend bool operator==(const Visit&, const Visit&) = default;
};
std::vector<Visit> visits(Sequencer& sequencer, const Song& song, int frames)
{
    std::vector<Visit> found;
    std::vector<NoteEvent> events;
    auto seen = sequencer.stepsStarted();
    for (int frame = 0; frame < frames; ++frame) {
        sequencer.render(song, 1, events);
        if (sequencer.stepsStarted() != seen)
            found.push_back({frame, sequencer.position().place.value_or(-1), sequencer.position().step});
        seen = sequencer.stepsStarted();
    }
    return found;
}

std::vector<int> stepsOf(const std::vector<Visit>& all)
{
    std::vector<int> steps(all.size());
    std::ranges::transform(all, steps.begin(), &Visit::step);
    return steps;
}

Sequencer backwards()
{
    Sequencer sequencer(sampleRate);
    sequencer.setDirection(PlayDirection::backwards);
    return sequencer;
}

/// The columns are empty and have twelve steps each.
Song shortColumns(int count)
{
    Pattern pattern{.id = patternWithNumber(0)};
    pattern.at({0, 12}) = PatternBreak{};
    Song song = songOf(pattern);
    song.order = inFirstRow(std::vector(static_cast<std::size_t>(count), pattern.id));
    return song;
}

/// One pattern in each.
Song fourColumns()
{
    Song song = songWithFourPatterns();
    song.order = inFirstRow({song.patterns[0].id, song.patterns[1].id, song.patterns[2].id, song.patterns[3].id});
    return song;
}

} // namespace

TEST_CASE("backwards, a song sounds like the same one written the other way round")
{
    Dice dice(1100);
    for (int round = 0; round < 12; ++round) {
        CAPTURE(round);
        const Song song = randomSong(dice);
        const Song turned = turnedAround(song);
        const int last = static_cast<int>(song.order.size()) - 1;
        PlayOptions options, turnedOptions;
        options.repeatSong = turnedOptions.repeatSong = round % 3 != 1;
        options.loopPattern = turnedOptions.loopPattern = round % 3 == 2;
        if (round % 6 == 5) {
            options.group = PlaceRange{0, 2};
            turnedOptions.group = PlaceRange{last - 2, last};
        }
        const int place = 1 + dice.below(2);
        const int step = dice.below(5);

        Sequencer reversed = backwards();
        reversed.setOptions(options);
        reversed.play({place, step});
        Sequencer forwards(sampleRate);
        forwards.setOptions(turnedOptions);
        const int steps = playedStepCount(song, song.order[static_cast<std::size_t>(place)]);
        forwards.play({last - place, steps - 1 - step});

        const auto heard = play(reversed, song, 1'500'000);
        const auto expected = play(forwards, turned, 1'500'000);
        REQUIRE(heard.size() > 40);
        CHECK(std::ranges::equal(heard, expected, isSame));
        CHECK(reversed.state() == forwards.state());
    }
}

TEST_CASE("the playhead turns around where it is, and the step that plays does not start again")
{
    const Song song = shortColumns(1);
    Sequencer sequencer(sampleRate);
    sequencer.play({0, 4});
    CHECK(stepsOf(visits(sequencer, song, framesInStep + 1500)) == std::vector{4, 5});
    sequencer.setDirection(PlayDirection::backwards);
    CHECK(sequencer.framesLeftInStep(song) == 1500);
    CHECK(visits(sequencer, song, 8000) == std::vector<Visit>{{1500, 0, 4}, {7500, 0, 3}});
    sequencer.setDirection(PlayDirection::forwards); // After 500 samples of step 4.
    CHECK(visits(sequencer, song, 7000) == std::vector<Visit>{{500, 0, 4}, {6500, 0, 5}});
}

TEST_CASE("however often it turns around, no step is left out, and the music stays in time")
{
    Song song = shortColumns(3);
    song.tempo = Tempo{97};
    song.shuffle = Shuffle{30};
    Dice dice(7);
    Sequencer sequencer(44100);
    sequencer.play({1, 0});
    std::vector<NoteEvent> events;
    PlayPosition before = {1, 0};
    std::int64_t made = 0; // Frames to the right, less those to the left.
    for (int block = 0; block < 20000; ++block) {
        const bool isBack = dice.below(2) == 0;
        sequencer.setDirection(isBack ? PlayDirection::backwards : PlayDirection::forwards);
        const int frames = 1 + dice.below(1500);
        sequencer.render(song, frames, events);
        made += isBack ? -frames : frames;
        const PlayPosition now = sequencer.position();
        const int apart = (*now.place - *before.place) * 12 + now.step - before.step;
        REQUIRE((apart == 0 || (apart + 36) % 36 == (isBack ? 35 : 1)));
        before = now;
    }
    sequencer.setDirection(PlayDirection::forwards);
    const double ticksPerFrame = 1 / exactFrame(1, song.tempo, 44100);
    const double inSong = static_cast<double>(made) * ticksPerFrame / (12 * ticksPerStep) + 1;
    const double shown = *before.place + sequencer.ticksInColumn(song, 0) / (12 * ticksPerStep);
    CHECK(std::remainder(inSong - shown, 3) == doctest::Approx(0).epsilon(1e-6));
}

TEST_CASE("backwards, each step is as long as forwards, also with shuffle and at half speed")
{
    Song song = shortColumns(1);
    song.shuffle = Shuffle{80}; // Step 2 begins 2400 samples late, so step 1 is longer and step 2 shorter.
    Sequencer sequencer = backwards();
    sequencer.play({0, 3});
    CHECK(visits(sequencer, song, 25000)
        == std::vector<Visit>{{0, 0, 3}, {3600, 0, 2}, {12000, 0, 1}, {15600, 0, 0}, {24000, 0, 11}});

    sequencer.setHalfSpeed(true);
    sequencer.play({0, 1});
    CHECK(visits(sequencer, song, 25000) == std::vector<Visit>{{0, 0, 1}, {7200, 0, 0}, {24000, 0, 11}});
}

TEST_CASE("backwards, a column begins with its last step before a break, also with one that comes in while it plays")
{
    Song song = shortColumns(2);
    Sequencer sequencer = backwards();
    sequencer.play({0, 31});
    CHECK(visits(sequencer, song, 2 * framesInStep) == std::vector<Visit>{{0, 0, 11}, {framesInStep, 0, 10}});
    song.patterns[0].at({2, 5}) = PatternBreak{};
    CHECK(visits(sequencer, song, 1).front().step == 4);
}

TEST_CASE("backwards, a glide goes from the same note to the same other one")
{
    Song song = shortColumns(1);
    Pattern& pattern = song.patterns[0];
    const auto note = [](int pitch, int instrument, bool glide) {
        return Note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument}, .glide = glide};
    };
    pattern.at({0, 1}) = note(40, 1, false);
    pattern.at({0, 3}) = note(47, 2, true); // Forwards, these two go on with the sound of the first one.
    pattern.at({0, 5}) = note(52, 3, true);
    pattern.at({0, 7}) = Stop{};
    pattern.at({0, 9}) = note(60, 4, true); // After a stop it begins like any other note.
    pattern.at({0, 11}) = note(64, 5, false);
    song.instruments.resize(5, song.instruments.front());
    REQUIRE_FALSE(song.trackLock);

    Sequencer sequencer = backwards();
    const auto notesFrom = [&](int step) {
        std::vector<Note> notes;
        sequencer.play({0, step});
        for (const Heard& heard : play(sequencer, song, (step + 1) * framesInStep))
            if (const auto* start = std::get_if<NoteStart>(&heard.event.action))
                notes.push_back(start->note);
        return notes;
    };
    CHECK(notesFrom(11)
        == std::vector{note(64, 5, false), note(60, 4, false), note(52, 1, false), note(47, 1, true),
            note(40, 1, true)});
    CHECK(notesFrom(3) == std::vector{note(47, 1, false), note(40, 1, true)});

    // Turned around on the second of three notes, it plays the first one next, and slides to it.
    sequencer.setDirection(PlayDirection::forwards);
    sequencer.play({0, 1});
    play(sequencer, song, 2 * framesInStep + 100);
    sequencer.setDirection(PlayDirection::backwards);
    const auto after = play(sequencer, song, 2 * framesInStep);
    REQUIRE(after.size() == 1);
    CHECK(std::get<NoteStart>(after[0].event.action).note == note(40, 1, true));
}

TEST_CASE("backwards, a jump goes on to the left from there")
{
    const Song song = shortColumns(3);
    Sequencer sequencer = backwards();
    sequencer.play({2, 6});
    visits(sequencer, song, 100);
    sequencer.jumpTo({0, 1});
    CHECK(visits(sequencer, song, 3 * framesInStep)
        == std::vector<Visit>{{5900, 0, 1}, {11900, 0, 0}, {17900, 2, 11}}); // The song goes on at its end.
    CHECK(sequencer.startedAnew());
    sequencer.jumpToPlace(1);
    CHECK(visits(sequencer, song, framesInStep) == std::vector<Visit>{{5900, 1, 10}});
    sequencer.jumpTo({0, 20});
    CHECK(visits(sequencer, song, framesInStep) == std::vector<Visit>{{5900, 1, 9}});
    CHECK(sequencer.takeRefusedJump());
}

TEST_CASE("backwards, an edit of the order is followed as forwards")
{
    Song song = shortColumns(4);
    Sequencer sequencer = backwards();
    sequencer.play({2, 1});
    visits(sequencer, song, 100);
    song.order.erase(song.order.begin() + 2); // The column that plays goes on to its first step.
    CHECK(visits(sequencer, song, 2 * framesInStep) == std::vector<Visit>{{5900, -1, 0}, {11900, 1, 11}});
}

TEST_CASE("another song takes over in the same beat backwards")
{
    Song song = shortColumns(1);
    song.shuffle = Shuffle{40};
    Sequencer sequencer = backwards();
    std::vector<NoteEvent> events;
    const auto nextFrom = [&](int step) {
        sequencer.play({0, step});
        sequencer.render(song, 10, events);
        const Sequencer::NextStep next = sequencer.nextStep(song);
        return std::pair(next.step, next.ticksLate);
    };
    CHECK(nextFrom(5) == std::pair(4, 40)); // It begins at the line between steps 5 and 6, which is late.
    CHECK(nextFrom(4) == std::pair(3, 0));
    CHECK(nextFrom(0) == std::pair(stepCount - 1, 0)); // The end of the other column, however long that is.

    Song other = shortColumns(1);
    Sequencer second = backwards();
    second.play({0, 4}, RingingNotes::letGo, 40);
    CHECK(visits(second, other, 14000) == std::vector<Visit>{{0, 0, 4}, {7200, 0, 3}, {13200, 0, 2}});
}

TEST_CASE("backwards, a frame has the same place in the song in blocks of any size, and the ticks run down")
{
    Song song = shortColumns(2);
    song.tempo = Tempo{97};
    song.shuffle = Shuffle{37};
    const auto ticksOf = [&](int mostFrames) {
        Sequencer sequencer = backwards();
        sequencer.play({1, 11});
        std::vector<double> ticks;
        std::vector<NoteEvent> events;
        while (ticks.size() < 200'000) {
            sequencer.carryOutRequests(song, events);
            const std::int64_t due = sequencer.framesLeftInStep(song);
            const int frames = due == 0 ? mostFrames : static_cast<int>(std::min<std::int64_t>(mostFrames, due));
            sequencer.render(song, frames, events);
            const PlaceInPattern place = sequencer.placeSince(song, frames);
            CHECK(place.tickAt(0) == doctest::Approx(sequencer.ticksInColumn(song, frames)));
            for (int frame = 0; frame < frames; ++frame)
                ticks.push_back(place.tickAt(frame));
        }
        ticks.resize(200'000);
        return ticks;
    };
    const auto ticks = ticksOf(512);
    CHECK(ticks.front() == 12 * ticksPerStep);
    CHECK(std::ranges::is_sorted(ticks.begin(), std::ranges::min_element(ticks), std::ranges::greater{}));
    CHECK(std::ranges::min(ticks) < 1);
    CHECK(ticksOf(64) == ticks);
    CHECK(ticksOf(311) == ticks);
}

TEST_CASE("backwards, the place in the song says which step comes next")
{
    const Song song = shortColumns(2);
    Sequencer sequencer = backwards();
    std::vector<NoteEvent> events;
    const auto placeOn = [&](const PlayPosition& from) {
        sequencer.play(from);
        sequencer.render(song, 64, events);
        return sequencer.placeSince(song, 64);
    };
    CHECK(placeOn({0, 3}).nextStep == 2);
    CHECK(placeOn({0, 3}).goesOn);
    CHECK(placeOn({1, 0}).nextStep == 11);
    CHECK_FALSE(placeOn({1, 0}).goesOn);
    sequencer.setOptions({.repeatSong = false});
    CHECK(placeOn({1, 0}).nextStep == 11);
    CHECK_FALSE(placeOn({0, 0}).nextStep.has_value());
}

TEST_CASE("a new sample rate keeps the direction")
{
    const Song song = shortColumns(1);
    Sequencer old = backwards();
    old.play({0, 6});
    visits(old, song, 100);
    Sequencer sequencer(24000);
    sequencer.carryOnFrom(old);
    CHECK(visits(sequencer, song, framesInStep) == std::vector<Visit>{{0, 0, 6}, {3000, 0, 5}});
}

TEST_CASE("backwards, Play begins at the end of a pattern, or where the playhead waits")
{
    constexpr auto backwards = PlayDirection::backwards;
    Song song = fourColumns();
    song.patterns[1].at({0, 12}) = PatternBreak{};
    const PlayPosition shown{1, 0}, waiting{1, 7}, elsewhere{2, 7};
    CHECK(choosePlayStart(PlayFrom::patternStart, shown, waiting, backwards) == PlayPosition{1, stepCount - 1});
    CHECK(choosePlayStart(PlayFrom::whereItStopped, shown, waiting, backwards) == waiting);
    CHECK(choosePlayStart(PlayFrom::whereItStopped, shown, elsewhere, backwards) == PlayPosition{1, stepCount - 1});

    CHECK(firstOfPlay(song, waiting, {}, backwards) == waiting);
    CHECK(firstOfPlay(song, {1, stepCount - 1}, {}, backwards) == PlayPosition{1, 11}); // Before the break.
    CHECK(firstOfPlay(song, shown, {}, backwards) == shown);
}

TEST_CASE("backwards from the very first step, Play begins at the end of what plays")
{
    constexpr auto backwards = PlayDirection::backwards;
    Song song = fourColumns();
    const int last = static_cast<int>(song.order.size()) - 1;
    const PlayPosition veryFirst{0, 0};
    CHECK(firstOfPlay(song, veryFirst, {}, PlayDirection::forwards) == veryFirst);
    CHECK(firstOfPlay(song, veryFirst, {}, backwards) == PlayPosition{last, stepCount - 1});
    CHECK(firstOfPlay(song, veryFirst, {.repeatSong = false}, backwards) == PlayPosition{last, stepCount - 1});
    CHECK(firstOfPlay(song, {1, 0}, {.loopPattern = true}, backwards) == PlayPosition{1, stepCount - 1});
    const PlayOptions group{.loopPattern = true, .group = PlaceRange{1, 2}};
    CHECK(firstOfPlay(song, {1, 0}, group, backwards) == PlayPosition{2, stepCount - 1});
    CHECK(firstOfPlay(song, {2, 0}, group, backwards) == PlayPosition{2, 0});

    song.patterns[0].at({0, 0}) = PatternBreak{}; // So the second one is the first that can play.
    CHECK(firstOfPlay(song, {1, 0}, {}, backwards) == PlayPosition{last, stepCount - 1});
    for (Pattern& pattern : song.patterns)
        pattern.at({0, 0}) = PatternBreak{};
    CHECK_FALSE(firstOfPlay(song, veryFirst, {}, backwards));
}
