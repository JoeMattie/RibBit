// The song changes while it plays: patterns and places come, go and move, loops change, boxes are tapped.

#include "core/playback/Sequencer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 beats a minute and 48,000 samples a second.

PatternId numbered(int number)
{
    return PatternId{static_cast<std::uint32_t>(number)};
}

constexpr int lowestPitch = Pitch::lowest;

/// Notes on every step up to a break. Their pitch says `name`, to tell which pattern a note came from.
Pattern makePattern(int number, int steps, int name)
{
    Pattern pattern;
    pattern.id = numbered(number);
    for (int step = 0; step < steps; ++step)
        pattern.at({0, step}) = Note{.pitch = Pitch{lowestPitch + name}};
    if (steps < stepCount)
        pattern.at({1, steps}) = PatternBreak{};
    return pattern;
}

/// Patterns 1 to 5 of four steps each. A note is written as its pattern and its step: 23 is step 3 of
/// pattern 2, counted from 0.
struct Session {
    explicit Session(const std::vector<int>& order)
    {
        song = makeNewSong();
        song.patterns.clear();
        for (int number = 1; number <= 5; ++number)
            song.patterns.push_back(makePattern(number, 4, number));
        song.order.clear();
        for (const int number : order)
            song.order.push_back(Column::with(numbered(number)));
    }

    void playFrom(int place, int step = 0) { sequencer.play({place, step}); }

    std::vector<int> hear(int steps)
    {
        REQUIRE_FALSE(findProblem(song));
        events.clear();
        sequencer.render(song, steps * stepFrames, events);
        std::vector<int> heard;
        for (const NoteEvent& event : events)
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                heard.push_back((start->note.pitch.value() - lowestPitch) * 10 + start->step);
        return heard;
    }

    Pattern& pattern(int number) { return *song.findPattern(numbered(number)); }
    void erasePlace(int place) { song.order.erase(song.order.begin() + place); }
    void insertPlace(int place, int number) { song.order.insert(song.order.begin() + place, Column::with(numbered(number))); }
    PlayPosition position() const { return sequencer.position(); }

    Song song;
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
};

using Heard = std::vector<int>;

} // namespace

TEST_CASE("a deleted place plays to its end, and then comes the one that took its place")
{
    Session session({1, 2, 3});
    session.playFrom(1);
    CHECK(session.hear(2) == Heard{20, 21});
    session.erasePlace(1);
    CHECK(session.hear(1) == Heard{22});
    CHECK(session.position() == PlayPosition{std::nullopt, 2});
    CHECK(session.hear(3) == Heard{23, 30, 31});
    CHECK(session.position() == PlayPosition{1, 1});
}

TEST_CASE("after the last place is deleted comes place 1")
{
    Session session({1, 2, 3});
    session.playFrom(2);
    session.hear(1);
    session.erasePlace(2);
    CHECK(session.hear(5) == Heard{31, 32, 33, 10, 11});
}

TEST_CASE("when the places after it go too, the next one that is left counts")
{
    Session session({1, 2, 3, 4, 5});
    session.playFrom(1);
    session.hear(1);
    session.erasePlace(1);
    CHECK(session.hear(1) == Heard{21});
    session.erasePlace(1); // Pattern 3, which had taken the place.
    CHECK(session.hear(3) == Heard{22, 23, 40});
}

TEST_CASE("a deleted place that comes back with undo goes on as if nothing had happened")
{
    Session session({1, 2, 1, 3});
    session.playFrom(2);
    session.hear(1);
    const Song before = session.song;
    session.erasePlace(2);
    session.hear(1);
    session.song = before;
    CHECK(session.hear(1) == Heard{12});
    CHECK(session.position() == PlayPosition{2, 2});
    CHECK(session.hear(2) == Heard{13, 30});
}

TEST_CASE("a pattern that is taken out of the song keeps its notes until it ends")
{
    Session session({1, 2, 3});
    session.playFrom(1);
    session.hear(1);
    session.erasePlace(1);
    std::erase_if(session.song.patterns, [](const Pattern& pattern) { return pattern.id == numbered(2); });
    CHECK(session.hear(1) == Heard{21});
    CHECK(session.position() == PlayPosition{std::nullopt, 1});
    CHECK(session.hear(3) == Heard{22, 23, 30});
}

TEST_CASE("a pattern whose number is used again keeps its notes until it ends")
{
    Session session({1, 2, 3});
    session.playFrom(1);
    session.hear(1);
    session.pattern(2) = makePattern(2, 2, 9); // Another pattern, so another identity.
    CHECK(session.hear(7) == Heard{21, 22, 23, 30, 31, 32, 33});
    CHECK(session.hear(5) == Heard{10, 11, 12, 13, 90});
}

TEST_CASE("changed notes and breaks in the pattern that plays count at once")
{
    Session session({1, 2});
    session.playFrom(0);
    session.hear(1);
    session.pattern(1).at({0, 1}) = Note{.pitch = Pitch{lowestPitch + 9}};
    session.pattern(1).at({2, 2}) = PatternBreak{};
    CHECK(session.hear(2) == Heard{91, 20});
}

TEST_CASE("a place that moves is followed")
{
    Session session({1, 2, 3, 4});
    session.playFrom(1);
    session.hear(1);
    session.insertPlace(0, 5);
    session.hear(1);
    CHECK(session.position().place == 2);
    std::ranges::rotate(session.song.order, session.song.order.begin() + 2); // 2 3 4 5 1
    session.hear(1);
    CHECK(session.position().place == 0);
    CHECK(session.hear(2) == Heard{23, 30});
}

TEST_CASE("places with the same pattern are told apart")
{
    Session session({1, 1, 2, 1, 3});
    session.playFrom(3);
    session.hear(1);
    session.erasePlace(0);
    session.hear(1);
    CHECK(session.position().place == 2);
    CHECK(session.hear(3) == Heard{12, 13, 30});
}

TEST_CASE("a place that gets another pattern plays the old one to its end and goes on")
{
    Session session({1, 2, 3});
    session.playFrom(0);
    session.hear(1);
    session.song.order[0].at(0) = numbered(5);
    CHECK(session.hear(4) == Heard{11, 12, 13, 20});
}

TEST_CASE("loop repeats one place or a group")
{
    Session session({1, 2, 3, 4});
    SUBCASE("the place that plays, without a group")
    {
        session.sequencer.setOptions({.loopPattern = true});
        session.playFrom(1);
        CHECK(session.hear(6) == Heard{20, 21, 22, 23, 20, 21});
    }
    SUBCASE("a group of one place")
    {
        session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 1}});
        session.playFrom(1);
        CHECK(session.hear(6) == Heard{20, 21, 22, 23, 20, 21});
    }
    SUBCASE("a group of two places")
    {
        session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 2}});
        session.playFrom(2);
        CHECK(session.hear(9) == Heard{30, 31, 32, 33, 20, 21, 22, 23, 30});
    }
    SUBCASE("a pattern in the group that has no steps is skipped")
    {
        session.pattern(3).at({0, 0}) = PatternBreak{};
        session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 2}});
        session.playFrom(1);
        CHECK(session.hear(5) == Heard{20, 21, 22, 23, 20});
    }
    SUBCASE("a group while loop is off changes nothing")
    {
        session.sequencer.setOptions({.loopPattern = false, .group = PlaceRange{1, 1}});
        session.playFrom(1);
        CHECK(session.hear(5) == Heard{20, 21, 22, 23, 30});
    }
}

TEST_CASE("a changed range counts when the playing pattern ends")
{
    Session session({1, 2, 3, 4});
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{0, 0}});
    session.playFrom(0);
    session.hear(2);
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{2, 3}});
    CHECK(session.hear(7) == Heard{12, 13, 30, 31, 32, 33, 40});
}

TEST_CASE("a changed range that comes with a jump counts at once")
{
    Session session({1, 2, 3, 4});
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{0, 0}});
    session.playFrom(0);
    session.hear(2);
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{2, 2}});
    session.sequencer.jumpToPlace(2);
    CHECK(session.hear(4) == Heard{32, 33, 30, 31});
}

TEST_CASE("a new place that loops waits for the pattern that plays")
{
    // NEW, CLONE or REPEAT while a pattern loops: the song comes first, and then the new range.
    Session session({1, 2});
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{0, 0}});
    session.playFrom(0);
    session.hear(2);
    session.insertPlace(1, 5);
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 1}});
    CHECK(session.hear(7) == Heard{12, 13, 50, 51, 52, 53, 50});
}

TEST_CASE("a group is followed until its new places are sent")
{
    Session session({1, 2, 3, 4});
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 2}});
    session.playFrom(1);
    session.hear(1);
    session.insertPlace(0, 5);
    CHECK(session.hear(8) == Heard{21, 22, 23, 30, 31, 32, 33, 20});
    session.erasePlace(3); // The last place of the group.
    CHECK(session.hear(4) == Heard{21, 22, 23, 20});
}

TEST_CASE("a tapped box goes on with the next step")
{
    Session session({1, 2, 3, 4});
    session.playFrom(0);
    session.hear(1);
    session.sequencer.jumpToPlace(2);
    CHECK(session.hear(4) == Heard{31, 32, 33, 40});
    CHECK_FALSE(session.sequencer.takeRefusedJump());
}

TEST_CASE("a tapped box without such a step starts at step 1 of the next place that can play")
{
    Session session({1, 2, 3, 4});
    session.pattern(1) = makePattern(1, 32, 1);
    session.playFrom(0, 9);
    session.hear(1);
    SUBCASE("which is the tapped one")
    {
        session.sequencer.jumpToPlace(2);
        CHECK(session.hear(2) == Heard{30, 31});
    }
    SUBCASE("which comes after it, when the tapped one has no steps")
    {
        session.pattern(3).at({0, 0}) = PatternBreak{};
        session.sequencer.jumpToPlace(2);
        CHECK(session.hear(2) == Heard{40, 41});
    }
    SUBCASE("which is the first in the song, when no other after the tapped one has steps")
    {
        session.pattern(3).at({0, 0}) = PatternBreak{};
        session.pattern(4).at({0, 0}) = PatternBreak{};
        session.sequencer.jumpToPlace(2);
        CHECK(session.hear(2) == Heard{10, 11});
    }
    SUBCASE("which stays in the group that loops")
    {
        session.pattern(4).at({0, 0}) = PatternBreak{};
        session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 3}});
        session.sequencer.jumpToPlace(3);
        CHECK(session.hear(2) == Heard{20, 21});
    }
    SUBCASE("also in the last step of a pattern")
    {
        session.sequencer.jumpTo({0, 31});
        session.hear(1);
        session.sequencer.jumpToPlace(1);
        CHECK(session.hear(2) == Heard{20, 21});
    }
    CHECK_FALSE(session.sequencer.takeRefusedJump());
}

TEST_CASE("the step after a tapped box is worked out when the step ends, so none plays twice")
{
    Session session({1, 2});
    session.playFrom(0);
    session.sequencer.render(session.song, stepFrames - 1, session.events);
    session.sequencer.jumpToPlace(1); // One sample before step 2, and heard about after it began.
    session.sequencer.render(session.song, 1, session.events);
    CHECK(session.hear(2) == Heard{21, 22});
}

TEST_CASE("a jump that waits for the end of the step is followed through edits")
{
    Session session({1, 2, 3, 4});
    session.playFrom(0);
    session.sequencer.render(session.song, 100, session.events);
    const Song before = session.song;
    SUBCASE("to a tapped box")
    {
        session.sequencer.jumpToPlace(2);
        session.sequencer.render(session.song, 100, session.events);
        session.insertPlace(0, 5);
        CHECK(session.hear(4) == Heard{31, 32, 33, 40});
    }
    SUBCASE("to a tapped slot")
    {
        session.sequencer.jumpTo({2, 2});
        session.sequencer.render(session.song, 100, session.events);
        session.insertPlace(0, 5);
        CHECK(session.hear(3) == Heard{32, 33, 40});
        CHECK(session.position().place == 4);
    }
    SUBCASE("to a place that is deleted and comes back with undo")
    {
        session.sequencer.jumpToPlace(2);
        session.sequencer.render(session.song, 100, session.events);
        session.erasePlace(2);
        session.sequencer.render(session.song, 100, session.events);
        session.song = before;
        CHECK(session.hear(2) == Heard{31, 32});
    }
    CHECK_FALSE(session.sequencer.takeRefusedJump());
}

TEST_CASE("a jump whose place is deleted while it waits is refused")
{
    Session session({1, 2, 3, 3});
    session.playFrom(0);
    session.sequencer.render(session.song, 100, session.events);
    SUBCASE("a tapped box") { session.sequencer.jumpToPlace(2); }
    SUBCASE("a tapped slot") { session.sequencer.jumpTo({2, 2}); }
    session.sequencer.render(session.song, 100, session.events);
    session.erasePlace(2);
    CHECK(session.hear(2) == Heard{11, 12});
    CHECK(session.sequencer.takeRefusedJump());
}

TEST_CASE("when every place of a group is deleted, the place that plays loops")
{
    Session session({1, 2, 3, 4});
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{1, 2}});
    session.playFrom(1);
    session.hear(1);
    session.erasePlace(1);
    session.erasePlace(1);
    CHECK(session.hear(8) == Heard{21, 22, 23, 40, 41, 42, 43, 40});
}

TEST_CASE("a jump that cannot happen is reported once")
{
    Session session({1, 2, 3});
    session.playFrom(0);
    session.hear(1);
    SUBCASE("the step is on or after a break") { session.sequencer.jumpTo({1, 4}); }
    SUBCASE("there is no place with such a step") { session.sequencer.jumpTo({3, 0}); }
    SUBCASE("there is no such place") { session.sequencer.jumpToPlace(3); }
    SUBCASE("there cannot be such a place") { session.sequencer.jumpToPlace(-1); }
    CHECK(session.hear(2) == Heard{11, 12});
    CHECK(session.sequencer.takeRefusedJump());
    CHECK_FALSE(session.sequencer.takeRefusedJump());
}

TEST_CASE("a jump goes to its place, whatever plays there by then")
{
    Session session({1, 2});
    session.playFrom(0);
    session.sequencer.render(session.song, 100, session.events);
    session.sequencer.jumpTo({1, 2});
    session.sequencer.render(session.song, 100, session.events);
    SUBCASE("another pattern")
    {
        session.pattern(2) = makePattern(2, 4, 9);
        CHECK(session.hear(2) == Heard{92, 93});
        CHECK_FALSE(session.sequencer.takeRefusedJump());
    }
    SUBCASE("a pattern that ends before the step")
    {
        session.pattern(2) = makePattern(2, 2, 9);
        CHECK(session.hear(2) == Heard{11, 12});
        CHECK(session.sequencer.takeRefusedJump());
    }
}

namespace {

/// One pattern in each row, with notes on the first track of the row. The first is `steps` long, and the others have no
/// break. A note is written as its pattern and its step, as in Session.
struct FourRows {
    explicit FourRows(int steps = 4)
    {
        song.patterns = {makePattern(1, steps, 1)};
        for (const int number : {2, 3, 4, 5})
            song.patterns.push_back(makePattern(number, stepCount, number));
        song.order = {Column{.patterns = {numbered(1), numbered(2), std::nullopt, numbered(3)}},
            Column{.patterns = {std::nullopt, numbered(4)}}};
        sequencer.play({0, 0});
    }

    /// What starts in the next step, by track.
    std::map<int, int> hearStep()
    {
        REQUIRE_FALSE(findProblem(song));
        events.clear();
        sequencer.render(song, stepFrames, events);
        std::map<int, int> heard;
        for (const NoteEvent& event : events)
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                heard[event.track] = (start->note.pitch.value() - lowestPitch) * 10 + start->step;
        return heard;
    }

    Pattern& pattern(int number) { return *song.findPattern(numbered(number)); }

    Song song = songWithFourPatterns();
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
};

using HeardByTrack = std::map<int, int>;

// The first track of each row.
constexpr int row2 = tracksInPattern;
constexpr int row3 = 2 * tracksInPattern;
constexpr int row4 = 3 * tracksInPattern;

} // namespace

TEST_CASE("the patterns of a place play together, each on the tracks of its row")
{
    FourRows session;
    CHECK(session.hearStep() == HeardByTrack{{0, 10}, {row2, 20}, {row4, 30}});
    CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row4, 31}});
}

TEST_CASE("a break in any row ends the whole place, for the rows without one too")
{
    FourRows session;
    SUBCASE("in the first row") {}
    SUBCASE("in the last row")
    {
        session.pattern(1) = makePattern(1, stepCount, 1);
        session.pattern(3).at({2, 4}) = PatternBreak{};
    }
    for (int step = 0; step < 4; ++step)
        session.hearStep();
    CHECK(session.hearStep() == HeardByTrack{{row2, 40}});
    CHECK(session.sequencer.position() == PlayPosition{1, 0});
}

TEST_CASE("loop repeats all rows of a place together")
{
    FourRows session;
    session.sequencer.setOptions({.loopPattern = true});
    for (int step = 0; step < 4; ++step)
        session.hearStep();
    CHECK(session.hearStep() == HeardByTrack{{0, 10}, {row2, 20}, {row4, 30}});
    CHECK(session.sequencer.position() == PlayPosition{0, 0});
}

TEST_CASE("a pattern that stands in two rows plays in both")
{
    FourRows session;
    session.song.order[0].at(2) = numbered(1);
    CHECK(session.hearStep() == HeardByTrack{{0, 10}, {row2, 20}, {row3, 10}, {row4, 30}});
}

TEST_CASE("the arranger can change the place that plays, row by row")
{
    FourRows session(6);
    session.hearStep();
    Column& place = session.song.order[0];

    SUBCASE("a pattern put into an empty slot joins in at once")
    {
        place.at(2) = numbered(5);
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row3, 51}, {row4, 31}});
    }
    SUBCASE("a repeat of a pattern that plays in another row joins in at once, too")
    {
        place.at(2) = numbered(1);
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row3, 11}, {row4, 31}});
        place.at(0).reset();
        CHECK(session.hearStep() == HeardByTrack{{0, 12}, {row2, 22}, {row3, 12}, {row4, 32}});
    }
    SUBCASE("a pattern that moves joins in its new row as soon as it is back in the old one as well")
    {
        std::swap(place.at(1), place.at(2));
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row4, 31}});
        place.at(1) = numbered(2);
        CHECK(session.hearStep() == HeardByTrack{{0, 12}, {row2, 22}, {row3, 22}, {row4, 32}});
    }
    SUBCASE("a pattern that is taken out plays to the end of the place, and then no more")
    {
        place.at(1).reset();
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row4, 31}});
        session.sequencer.setOptions({.loopPattern = true});
        for (int step = 2; step < 6; ++step)
            session.hearStep();
        CHECK(session.hearStep() == HeardByTrack{{0, 10}, {row4, 30}});
    }
    SUBCASE("a pattern that moves to another row of the place stays on its tracks until the end")
    {
        std::swap(place.at(1), place.at(2));
        session.sequencer.setOptions({.loopPattern = true});
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row4, 31}});
        for (int step = 2; step < 6; ++step)
            session.hearStep();
        CHECK(session.hearStep() == HeardByTrack{{0, 10}, {row3, 20}, {row4, 30}});
    }
    SUBCASE("edits of its notes count at once in every row")
    {
        session.pattern(3).at({0, 1}) = Empty{};
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}});
    }
    SUBCASE("a break that a pattern brings along ends the place")
    {
        session.pattern(5) = makePattern(5, 2, 5);
        place.at(2) = numbered(5);
        CHECK(session.hearStep() == HeardByTrack{{0, 11}, {row2, 21}, {row3, 51}, {row4, 31}});
        CHECK(session.hearStep() == HeardByTrack{{row2, 40}});
    }
}

TEST_CASE("playback that goes on when nothing is left to play says so")
{
    Session session({1, 2});
    session.playFrom(0);
    session.hear(1);
    session.sequencer.jumpToPlace(1);
    for (Pattern& pattern : session.song.patterns)
        pattern.at({0, 0}) = PatternBreak{};
    session.hear(1);
    CHECK(session.sequencer.state() == PlayState::nothingToPlay);
}

TEST_CASE("changes to the song never allocate while playing")
{
    Session session({1, 2, 3, 4});
    session.playFrom(1);
    session.events.reserve(Sequencer::mostEvents(stepFrames * 8, 48000));
    session.hear(1);
    std::vector<Song> songs(3, session.song);
    songs[0].order.erase(songs[0].order.begin() + 1);
    songs[1].order.assign(mostOrderEntries, Column::with(numbered(5)));
    songs[2].patterns[1] = makePattern(2, 3, 9);
    session.sequencer.setOptions({.loopPattern = true, .group = PlaceRange{0, 2}});
    session.events.clear();

    const std::size_t before = allocationsOnThisThread();
    for (const Song& song : songs) {
        session.sequencer.jumpToPlace(1);
        session.sequencer.render(song, stepFrames * 2, session.events);
    }
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("a new pattern that Undo takes away while it plays goes, and nothing asks for memory")
{
    Session session({1});
    const Song before = session.song;
    Pattern added = makePattern(6, stepCount, 6);
    added.beganEmpty = true;
    session.song.patterns.push_back(added);
    session.song.order[0].at(1) = added.id;
    session.playFrom(0);
    CHECK(session.hear(1) == Heard{10, 60});

    session.song = before;
    session.events.clear();
    session.events.reserve(Sequencer::mostEvents(stepFrames, 48000));
    const std::size_t allocations = allocationsOnThisThread();
    session.sequencer.render(session.song, stepFrames, session.events);
    CHECK(allocationsOnThisThread() == allocations);
    CHECK(session.hear(2) == Heard{12, 13});
}
