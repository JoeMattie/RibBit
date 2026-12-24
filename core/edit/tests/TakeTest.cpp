// Live recording by the rules in the feature spec. The examples there are played here with their own
// times: 120 BPM without shuffle, so a step lasts 125 ms. See PatternText.h for the drawings.

#include "core/edit/Take.h"

#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/tests/PatternText.h"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Rows = std::vector<std::string>;
using GoesOn = Take::SoundGoesOn;

constexpr PatternId a{1};
constexpr PatternId b{2};
constexpr double stepLength = 125;
const Note played = noteFor('a');
const Note playedLater = noteFor('c');

Song songOf(const std::vector<Rows>& patterns)
{
    Song song = makeNewSong();
    song.instruments.resize(3);
    song.patterns.clear();
    song.order.clear();
    for (const Rows& rows : patterns) {
        const PatternId id = patternWithNumber(static_cast<int>(song.patterns.size()));
        song.patterns.push_back(drawn(id, rows));
        song.order.push_back(id);
    }
    return song;
}

/// Plays the song and reports to the take what is heard, up to any moment in time.
class Recording {
public:
    /// The step, counted from 1 as on the screen, starts at 0 ms.
    Recording(Song song, int firstStep, RecordOptions options = {}, PlayOptions playing = {})
        : editor(std::move(song)), take(std::in_place, editor, options), playOptions(playing)
    {
        come({editor.song().order.front(), 0, firstStep - 1}, Take::Arrival::inOrder);
    }

    void press(double time, const Note& note = played, int track = 0)
    {
        playUntil(time);
        const bool isInFirstHalf = time - stepStart < stepLength / 2;
        lastStatus = take->press(track, note, isInFirstHalf ? Take::NearestStep::current : Take::NearestStep::next);
    }

    GoesOn letGo(double time)
    {
        playUntil(time);
        return take->letGo();
    }

    void jumpAt(double time, const PlayPosition& to)
    {
        playUntil(time);
        jump = to;
    }

    void playUntil(double time)
    {
        while (true) {
            if (!isPastMiddle && time >= stepStart + stepLength / 2) {
                isPastMiddle = true;
                take->passMiddle();
            }
            if (time < stepStart + stepLength)
                return;
            stepStart += stepLength;
            goOn();
        }
    }

    PlayPosition next() const
    {
        const Song& song = editor.song();
        PlayPosition following = position;
        ++following.step;
        if (canPlay(song, following))
            return following;
        return nextPlayableAfter(song, *position.orderIndex, playOptions).value();
    }

    Rows rows(PatternId pattern, int tracks, int steps) const
    {
        return textOf(*editor.song().findPattern(pattern), {.tracks = tracks, .steps = steps});
    }
    std::string row(PatternId pattern, int steps) const { return rows(pattern, 1, steps).front(); }
    std::string lastSteps(PatternId pattern, int steps) const
    {
        return textOf(*editor.song().findPattern(pattern), {.step = stepCount - steps, .steps = steps}).front();
    }

    Editor editor;
    std::optional<Take> take;
    PlayOptions playOptions;
    Status lastStatus = Done{};

private:
    void goOn()
    {
        const auto target = std::exchange(jump, std::nullopt);
        const bool isIntoMiddle = target && target->step != 0;
        come(target.value_or(next()), isIntoMiddle ? Take::Arrival::jumpIntoMiddle : Take::Arrival::inOrder);
    }
    void come(const PlayPosition& step, Take::Arrival arrival)
    {
        position = step;
        isPastMiddle = false;
        lastStatus = take->reach(step, arrival);
    }

    PlayPosition position;
    std::optional<PlayPosition> jump;
    double stepStart = 0;
    bool isPastMiddle = false;
};

constexpr RecordOptions wiping{.oldNotes = OldNotes::wipe};

} // namespace

TEST_CASE("example A: a loop of one step")
{
    Recording recording(songOf({{".|"}}), 1);
    recording.press(30);
    CHECK(recording.letGo(90) == GoesOn::withGrid);
    recording.playUntil(400);
    CHECK(recording.row(a, 3) == "a|.");
}

TEST_CASE("example A with the key held: the note starts again, and the key is done")
{
    Recording recording(songOf({{".|"}}), 1);
    recording.press(30);
    recording.playUntil(124);
    CHECK(recording.take->heldTrack() == 0);
    recording.playUntil(125);
    CHECK_FALSE(recording.take->heldTrack());
    CHECK(recording.letGo(300) == GoesOn::no);
    CHECK(recording.row(a, 3) == "a|.");
}

TEST_CASE("example B: a key that is pressed and let go before its step starts")
{
    Recording recording(songOf({{"..|"}}), 1);
    recording.press(80);
    CHECK(recording.take->isWaiting(0));
    CHECK(recording.letGo(110) == GoesOn::withGrid);
    recording.playUntil(124);
    CHECK(recording.row(a, 3) == "..|");
    recording.playUntil(500);
    CHECK_FALSE(recording.take->isWaiting());
    CHECK(recording.row(a, 3) == ".a|");
}

TEST_CASE("example C: held across the loop point")
{
    Recording recording(songOf({{"........|"}}), 7);
    recording.press(10);
    CHECK(recording.letGo(400) == GoesOn::no);
    recording.playUntil(2000);
    CHECK(recording.row(a, 9) == "-.....a-|");
}

TEST_CASE("example D: a new pattern while a note waits")
{
    Recording recording(songOf({{""}}), 32, {}, {.loopPattern = true});
    recording.press(80);
    recording.playUntil(90);
    REQUIRE(recording.editor.apply(addPattern(1)).ok());
    recording.jumpAt(95, {b, 1, 0});
    CHECK(recording.letGo(100) == GoesOn::withGrid);
    recording.playUntil(300);
    CHECK(recording.row(b, 3) == "a..");
    CHECK(recording.editor.song().findPattern(a)->slots == Pattern{}.slots);
}

TEST_CASE("example E: held through a jump to step 1")
{
    Recording recording(songOf({{""}, {""}}), 1);
    recording.press(10);
    recording.jumpAt(100, {b, 1, 0});
    CHECK(recording.letGo(300) == GoesOn::no);
    CHECK(recording.row(a, 3) == "a..");
    CHECK(recording.row(b, 3) == "-..");
}

TEST_CASE("example F: wiping an old note with a tail")
{
    Recording recording(songOf({{".x--..x-"}}), 1, wiping);
    recording.press(10);
    recording.playUntil(125);
    CHECK(recording.row(a, 8) == "a.....x-"); // Both marks go with the note, before the playhead is there.
    recording.playUntil(200);
    recording.take->close();
    recording.playUntil(1000);
    CHECK(recording.row(a, 8) == "a-....x-");
}

TEST_CASE("example G: marks that are already in the next pattern")
{
    Recording recording(songOf({{""}, {"--...|"}}), 32);
    recording.press(10);
    CHECK(recording.letGo(150) == GoesOn::withGrid);
    recording.playUntil(700);
    CHECK(recording.lastSteps(a, 2) == ".a");
    CHECK(recording.row(b, 6) == "--...|");
}

TEST_CASE("example G with marks from the same take")
{
    Recording recording(songOf({{""}, {"...|"}}), 32);
    recording.press(10);
    CHECK(recording.letGo(340) == GoesOn::withGrid);
    CHECK(recording.row(b, 4) == "--.|");
    constexpr double secondPass = (3 + stepCount) * stepLength;
    recording.press(secondPass + 10, playedLater);
    CHECK(recording.letGo(secondPass + 150) == GoesOn::withGrid);
    CHECK(recording.lastSteps(a, 2) == ".c");
    CHECK(recording.row(b, 4) == "--.|");
}

TEST_CASE("the note goes to the nearest step, and exactly halfway to the next one")
{
    for (const auto& [time, expected] : {std::pair{0.0, "a.."}, {62.4, "a.."}, {62.5, ".a."}, {124.9, ".a."}, {125.0, ".a."}}) {
        CAPTURE(time);
        Recording recording(songOf({{""}}), 1);
        recording.press(time);
        recording.letGo(time);
        recording.playUntil(1000);
        CHECK(recording.row(a, 3) == expected);
    }
}

TEST_CASE("each step gets a mark if the key is down at its middle")
{
    for (const auto& [time, expected, goesOn] :
        {std::tuple{20.0, "a...", GoesOn::withGrid}, {124.9, "a...", GoesOn::withGrid}, {187.4, "a...", GoesOn::no},
            {187.6, "a-..", GoesOn::withGrid}, {249.9, "a-..", GoesOn::withGrid}, {250.0, "a-..", GoesOn::no},
            {312.6, "a--.", GoesOn::withGrid}}) {
        CAPTURE(time);
        Recording recording(songOf({{""}}), 1);
        recording.press(10);
        CHECK(recording.letGo(time) == goesOn);
        recording.playUntil(1000);
        CHECK(recording.row(a, 4) == expected);
    }
}

TEST_CASE("the tail stops at an old note, which keeps its own length")
{
    Recording recording(songOf({{"...x--"}}), 1);
    recording.press(10);
    recording.playUntil(375);
    CHECK_FALSE(recording.take->heldTrack());
    CHECK(recording.letGo(800) == GoesOn::no);
    CHECK(recording.row(a, 7) == "a--x--.");
}

TEST_CASE("a new note replaces an old one, and does not take over its tail")
{
    Recording recording(songOf({{"x---x"}}), 1);
    recording.press(10);
    recording.letGo(50);
    recording.playUntil(1000);
    CHECK(recording.row(a, 5) == "a...x");
}

TEST_CASE("a new note on a tail ends the old note, and the marks after it go")
{
    Recording recording(songOf({{"x-----"}}), 1);
    recording.press(260);
    recording.letGo(300);
    CHECK(recording.row(a, 6) == "x-a...");
}

TEST_CASE("wiping")
{
    SUBCASE("starts with the first key, and goes on between the notes until the take ends")
    {
        Recording recording(songOf({{"xyx.xyx.xx"}}), 1, wiping);
        recording.press(260);
        recording.letGo(300);
        recording.playUntil(700);
        CHECK(recording.row(a, 10) == "xya...x.xx");
        recording.take->close();
        recording.playUntil(2000);
        CHECK(recording.row(a, 10) == "xya...x.xx");
    }
    SUBCASE("never takes away what was recorded, also in a loop")
    {
        Recording recording(songOf({{"xx--|"}}), 1, wiping);
        recording.press(10);
        recording.letGo(200);
        recording.playUntil(2200);
        CHECK(recording.row(a, 5) == "a-..|");
    }
    SUBCASE("leaves other rows and breaks alone")
    {
        Recording recording(songOf({{"....|", "xx-x."}}), 1, wiping);
        recording.press(10);
        recording.playUntil(1200);
        CHECK(recording.rows(a, 2, 5) == Rows{"a---|", "xx-x."});
    }
    SUBCASE("follows the row of the last key")
    {
        Recording recording(songOf({{"xxxxxx", "yyyyyy"}}), 1, wiping);
        recording.press(10);
        recording.letGo(20);
        recording.press(260, playedLater, 1);
        recording.letGo(270);
        recording.playUntil(520);
        CHECK(recording.rows(a, 2, 6) == Rows{"a..xxx", "yyc..y"});
    }
}

TEST_CASE("what is about to be wiped is not heard, but still shown")
{
    Recording recording(songOf({{"x.x-|", "yyyy."}, {"-x"}}), 1, wiping);
    CHECK(recording.take->songToHear() == recording.editor.snapshot());
    recording.press(10);
    recording.letGo(20);
    const auto heard = recording.take->songToHear();
    const SlotRect corner{.tracks = 2, .steps = 5};
    CHECK(textOf(*heard->findPattern(a), corner) == Rows{"a...|", "yyyy."});
    CHECK(textOf(*heard->findPattern(b), corner) == Rows{".....", "....."});
    CHECK(recording.rows(a, 2, 5) == Rows{"a.x-|", "yyyy."});

    CHECK(recording.take->setOptions({.oldNotes = OldNotes::keep}));
    CHECK_FALSE(recording.take->setOptions({.oldNotes = OldNotes::keep}));
    CHECK(recording.take->songToHear() == recording.editor.snapshot());
}

TEST_CASE("a second key counts as letting go of the first one")
{
    SUBCASE("on the same row")
    {
        Recording recording(songOf({{""}}), 1);
        recording.press(10);
        recording.press(260, playedLater);
        recording.letGo(500);
        CHECK(recording.row(a, 5) == "a-c-.");
    }
    SUBCASE("on another row")
    {
        Recording recording(songOf({{""}}), 1);
        recording.press(10);
        recording.press(260, playedLater, 1);
        recording.letGo(500);
        CHECK(recording.rows(a, 2, 5) == Rows{"a-...", "..c-."});
    }
    SUBCASE("two notes that wait on one row: only the later one is written")
    {
        Recording recording(songOf({{""}}), 1);
        recording.press(70);
        recording.press(100, playedLater);
        recording.letGo(110);
        recording.playUntil(500);
        CHECK(recording.row(a, 4) == ".c..");
    }
    SUBCASE("two notes that wait on two rows: both are written on the same step")
    {
        Recording recording(songOf({{""}}), 1);
        recording.press(70);
        recording.press(100, playedLater, 1);
        recording.letGo(110);
        recording.playUntil(500);
        CHECK(recording.rows(a, 2, 4) == Rows{".a..", ".c.."});
    }
    SUBCASE("a key at the start of a step does not hurry a note that waits on another row")
    {
        Recording recording(songOf({{""}}), 1);
        recording.press(70);
        CHECK(recording.take->press(1, playedLater, Take::NearestStep::current).ok());
        recording.letGo(110);
        recording.playUntil(500);
        CHECK(recording.rows(a, 2, 4) == Rows{".a..", "c..."});
    }
}

TEST_CASE("a jump into the middle of a pattern counts as letting go")
{
    Recording recording(songOf({{""}, {".....-"}}), 1);
    SUBCASE("for a note that is written")
    {
        recording.press(10);
        recording.jumpAt(20, {b, 1, 4});
        recording.playUntil(130);
        CHECK_FALSE(recording.take->heldTrack());
        recording.playUntil(500);
        CHECK(recording.row(a, 4) == "a...");
        CHECK(recording.row(b, 7) == ".....-.");
    }
    SUBCASE("but not for one that waits")
    {
        recording.press(70);
        recording.jumpAt(80, {b, 1, 4});
        CHECK(recording.letGo(320) == GoesOn::withGrid);
        CHECK(recording.row(a, 4) == "....");
        CHECK(recording.row(b, 7) == "....a-.");
    }
}

TEST_CASE("ending the take")
{
    Recording recording(songOf({{""}, {""}}), 32);
    SUBCASE("a held key counts as let go")
    {
        recording.press(10);
        recording.take->close();
        recording.playUntil(1000);
        CHECK(recording.lastSteps(a, 1) == "a");
        CHECK(recording.row(b, 3) == "...");
    }
    SUBCASE("a note that waits is still written when its step starts")
    {
        recording.press(70);
        recording.take->close();
        CHECK(recording.take->isWaiting());
        recording.playUntil(1000);
        CHECK(recording.row(b, 3) == "a..");
    }
    SUBCASE("or, when the music stops, where the song would have gone")
    {
        recording.press(70);
        CHECK(recording.take->closeAfterStop(recording.next()).ok());
        CHECK(recording.row(b, 3) == "a..");
    }
    SUBCASE("but not when nothing would have come")
    {
        recording.press(70);
        CHECK(recording.take->closeAfterStop(std::nullopt).ok());
        CHECK_FALSE(recording.take->isWaiting());
        CHECK(recording.lastSteps(a, 1) == ".");
        CHECK(recording.row(b, 3) == "...");
    }
}

TEST_CASE("a take is one undo step, whatever else is changed meanwhile")
{
    Recording recording(songOf({{"x.x-"}}), 1, wiping);
    const Song before = recording.editor.song();
    recording.press(10);
    recording.letGo(20);
    REQUIRE(recording.editor.apply(setTempo(Tempo{90})).ok());
    recording.press(140, playedLater);
    recording.letGo(500);
    recording.take.reset();
    CHECK(recording.row(a, 5) == "ac--.");
    CHECK(recording.editor.undo()->label == "Live recording");
    CHECK(recording.editor.song() == before);
    CHECK_FALSE(recording.editor.canUndo());
}

TEST_CASE("a take without a key leaves nothing to undo")
{
    Recording recording(songOf({{"x-"}}), 1, wiping);
    recording.playUntil(5000);
    recording.take.reset();
    CHECK_FALSE(recording.editor.canUndo());
}

TEST_CASE("a note is stored without glide, and one with a missing sound is refused")
{
    Recording recording(songOf({{""}}), 1);
    Note note = played;
    note.glide = true;
    recording.press(10, note);
    CHECK(recording.row(a, 2) == "a.");

    note.instrument = InstrumentNumber{9};
    recording.press(140, note);
    REQUIRE_FALSE(recording.lastStatus.ok());
    CHECK(recording.lastStatus.error().message == "Choose a sound first.");
    CHECK_FALSE(recording.take->heldTrack());
    CHECK_FALSE(recording.take->isWaiting());
    recording.playUntil(1000);
    CHECK(recording.row(a, 4) == "a...");
}

TEST_CASE("a note for a pattern that was removed is refused")
{
    Recording recording(songOf({{""}, {""}}), 1);
    REQUIRE(recording.editor.apply(removePattern(a)).ok());
    CHECK_FALSE(recording.take->press(0, played, Take::NearestStep::current).ok());
    CHECK_FALSE(recording.take->heldTrack());
}
