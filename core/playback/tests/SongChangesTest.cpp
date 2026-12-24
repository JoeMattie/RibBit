// The song changes while it plays: patterns and places come, go and move, loops change, boxes are tapped.

#include "core/playback/Sequencer.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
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
            song.order.push_back(numbered(number));
    }

    void playFrom(int place, int step = 0) { sequencer.play({song.order.at(place), place, step}); }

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

    /// The frames on which track 1 is let go.
    std::vector<int> releases(int steps)
    {
        hear(steps);
        std::vector<int> frames;
        for (const NoteEvent& event : events)
            if (event.track == 0 && std::holds_alternative<NoteRelease>(event.action))
                frames.push_back(event.frame);
        return frames;
    }

    Pattern& pattern(int number) { return *song.findPattern(numbered(number)); }
    void erasePlace(int place) { song.order.erase(song.order.begin() + place); }
    void insertPlace(int place, int number) { song.order.insert(song.order.begin() + place, numbered(number)); }
    PlayPosition position() const { return sequencer.position(); }

    Song song;
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
};

using Heard = std::vector<int>;

} // namespace

TEST_CASE("an empty slot lets the note go, and a hold lets it go on")
{
    Session session({1, 2});
    session.pattern(1) = makePattern(1, 3, 1);
    session.pattern(1).at({0, 1}) = Hold{};
    session.pattern(1).at({0, 2}) = Empty{};
    session.pattern(2).at({0, 0}) = Hold{}; // Goes on with whatever sounds, also from the pattern before.
    session.playFrom(0);
    CHECK(session.releases(4) == std::vector{2 * stepFrames});
}

TEST_CASE("a pattern break lets the note go, unless the next pattern starts with a hold or a glide note")
{
    Session session({1, 2});
    session.pattern(1) = makePattern(1, 3, 1);
    session.playFrom(0);
    SUBCASE("a hold")
    {
        session.pattern(2).at({0, 0}) = Hold{};
        CHECK(session.releases(4).empty());
    }
    SUBCASE("a glide note")
    {
        session.pattern(2).at({0, 0}) = Note{.glide = true};
        CHECK(session.releases(4).empty());
    }
    SUBCASE("an empty slot")
    {
        session.pattern(2).at({0, 0}) = Empty{};
        CHECK(session.releases(4) == std::vector{3 * stepFrames});
    }
}

TEST_CASE("with shuffle, a note ends exactly where the next step starts as played")
{
    Session session({1});
    session.song.shuffle = Shuffle{100}; // Every second step is late by half a step.
    session.pattern(1) = makePattern(1, 6, 1);
    session.pattern(1).at({0, 1}) = Empty{};
    session.pattern(1).at({0, 4}) = Empty{};
    session.playFrom(0);
    CHECK(session.releases(6) == std::vector{stepFrames * 3 / 2, 4 * stepFrames});
}

TEST_CASE("after a jump, the step that it leads to decides whether the note goes on")
{
    Session session({1, 2});
    session.playFrom(0);
    session.hear(1);
    Slot& target = session.pattern(2).at({0, 2});
    const auto eventsOfJump = [&session] {
        session.sequencer.jumpTo({numbered(2), 1, 2});
        session.hear(1);
        std::erase_if(session.events, [](const NoteEvent& event) { return event.track != 0; });
        return session.events;
    };
    SUBCASE("a hold lets it go on")
    {
        target = Hold{};
        CHECK(eventsOfJump().empty());
    }
    SUBCASE("an empty slot lets it go")
    {
        target = Empty{};
        const auto events = eventsOfJump();
        REQUIRE(events.size() == 1);
        CHECK(std::holds_alternative<NoteRelease>(events[0].action));
    }
    SUBCASE("a glide note slides it, so nothing lets it go before")
    {
        target = Note{.glide = true};
        const auto events = eventsOfJump();
        REQUIRE(events.size() == 1);
        REQUIRE(std::holds_alternative<NoteStart>(events[0].action));
        CHECK(std::get<NoteStart>(events[0].action).note.glide);
    }
}

TEST_CASE("a deleted place plays to its end, and then comes the one that took its place")
{
    Session session({1, 2, 3});
    session.playFrom(1);
    CHECK(session.hear(2) == Heard{20, 21});
    session.erasePlace(1);
    CHECK(session.hear(1) == Heard{22});
    CHECK(session.position() == PlayPosition{numbered(2), std::nullopt, 2});
    CHECK(session.hear(3) == Heard{23, 30, 31});
    CHECK(session.position() == PlayPosition{numbered(3), 1, 1});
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
    CHECK(session.position() == PlayPosition{numbered(1), 2, 2});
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
    CHECK(session.position() == PlayPosition{PatternId{}, std::nullopt, 1});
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
    session.pattern(1).at({5, 2}) = PatternBreak{};
    CHECK(session.hear(2) == Heard{91, 20});
}

TEST_CASE("a place that moves is followed")
{
    Session session({1, 2, 3, 4});
    session.playFrom(1);
    session.hear(1);
    session.insertPlace(0, 5);
    session.hear(1);
    CHECK(session.position().orderIndex == 2);
    std::ranges::rotate(session.song.order, session.song.order.begin() + 2); // 2 3 4 5 1
    session.hear(1);
    CHECK(session.position().orderIndex == 0);
    CHECK(session.hear(2) == Heard{23, 30});
}

TEST_CASE("places with the same pattern are told apart")
{
    Session session({1, 1, 2, 1, 3});
    session.playFrom(3);
    session.hear(1);
    session.erasePlace(0);
    session.hear(1);
    CHECK(session.position().orderIndex == 2);
    CHECK(session.hear(3) == Heard{12, 13, 30});
}

TEST_CASE("a place that gets another pattern plays the old one to its end and goes on")
{
    Session session({1, 2, 3});
    session.playFrom(0);
    session.hear(1);
    session.song.order[0].pattern = numbered(5);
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
        session.sequencer.jumpTo({numbered(1), 0, 31});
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
        session.sequencer.jumpTo({numbered(3), 2, 2});
        session.sequencer.render(session.song, 100, session.events);
        session.insertPlace(0, 5);
        CHECK(session.hear(3) == Heard{32, 33, 40});
        CHECK(session.position().orderIndex == 4);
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
    SUBCASE("a tapped slot") { session.sequencer.jumpTo({numbered(3), 2, 2}); }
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
    SUBCASE("the step is on or after a break") { session.sequencer.jumpTo({numbered(2), 1, 4}); }
    SUBCASE("there is no such pattern") { session.sequencer.jumpTo({numbered(8), 1, 0}); }
    SUBCASE("there is no such place") { session.sequencer.jumpToPlace(3); }
    SUBCASE("there cannot be such a place") { session.sequencer.jumpToPlace(-1); }
    CHECK(session.hear(2) == Heard{11, 12});
    CHECK(session.sequencer.takeRefusedJump());
    CHECK_FALSE(session.sequencer.takeRefusedJump());
}

TEST_CASE("a jump does not go to another pattern that got the same number")
{
    Session session({1, 2});
    session.playFrom(0);
    session.sequencer.render(session.song, 100, session.events);
    session.sequencer.jumpTo({numbered(2), 1, 2});
    session.sequencer.render(session.song, 100, session.events);
    session.pattern(2) = makePattern(2, 4, 9);
    CHECK(session.hear(2) == Heard{11, 12});
    CHECK(session.sequencer.takeRefusedJump());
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
    songs[1].order.assign(mostOrderEntries, numbered(5));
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
