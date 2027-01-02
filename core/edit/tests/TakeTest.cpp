#include "core/edit/Take.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/tests/PatternText.h"
#include "core/playback/PlayOrder.h"
#include "core/playback/SongNames.h"

#include <doctest/doctest.h>

#include <concepts>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

/// Pattern 0 is the first one, and each ends where its drawing does. The order counts from 0, too.
Song songWith(const std::vector<std::vector<std::string>>& patterns, const std::vector<int>& order)
{
    Song song = makeNewSong();
    song.instruments.resize(3); // The letters use so many.
    song.patterns.clear();
    song.order.clear();
    for (const auto& rows : patterns) {
        Pattern pattern = drawn(patternWithNumber(static_cast<int>(song.patterns.size())), rows);
        if (const int end = static_cast<int>(rows.front().size()); end < stepCount)
            pattern.at({tracksInPattern - 1, end}) = PatternBreak{};
        song.patterns.push_back(pattern);
    }
    for (const int number : order)
        song.order.push_back(Column::with(patternWithNumber(number)));
    return song;
}

/// A take over a song that starts again after its last pattern. Notes are the letters of PatternText.h, and those with
/// glide lose it, so the tests play only a, c, e and so on.
struct Looping {
    explicit Looping(const std::vector<std::string>& rows) : Looping(songWith({rows}, {0}))
    {
        steps = static_cast<int>(rows.front().size());
        before = pattern();
    }
    /// Only for a real Song, because the braces of the rows could begin one, too.
    explicit Looping(std::same_as<Song> auto song) : editor(std::move(song)) { editor.beginGroup(); }

    /// Goes on until the playhead has come to this many steps in all.
    void reach(std::uint32_t visit)
    {
        while (newest < visit) {
            const Song& song = editor.song();
            next = next ? nextStep(song, *next, options, direction)
                        : firstPlayable(song, {0, isBackwards() ? stepCount - 1 : 0}, options, direction);
            take.reach({++newest, namePlace(song, next->place.value()), next->step});
        }
    }
    void turn(PlayDirection wanted)
    {
        direction = wanted;
        take.turn(wanted);
    }
    bool isBackwards() const { return direction == PlayDirection::backwards; }
    void jumpTo(int place, int step)
    {
        take.jump();
        next = {place, step - 1};
    }

    Take::Silence silenceNow(const std::vector<int>& moreTracks = {}) const
    {
        return take.silenceAfter({newest, namePlace(editor.song(), next->place.value()), next->step}, moreTracks);
    }

    bool press(char letter, std::uint32_t visit, int track = 0) { return take.press(track, noteFor(letter), visit); }
    std::uint32_t release(std::uint32_t visit, int track = 0) { return take.release(track, visit); }

    std::vector<std::string> pattern(int tracks = 1, int number = 0) const
    {
        const auto& pattern = editor.song().patterns.at(static_cast<std::size_t>(number));
        return textOf(pattern, {.track = 0, .step = 0, .tracks = tracks, .steps = steps});
    }

    Editor editor;
    PlayOptions options;
    PlayDirection direction = PlayDirection::forwards;
    int steps = 8;
    std::vector<std::string> before;
    std::uint32_t newest = 0;
    std::optional<PlayPosition> next;
    Take take{editor, [this](const Command& command) { return editor.apply(command).ok(); },
              [this] { return options; }};
};

using Rows = std::vector<std::string>;

} // namespace

TEST_CASE("a note on the step that plays is written at once, and its stop too")
{
    // Example C of the spec: held from step 7 to step 2 of the next pass.
    Looping loop{{"........"}};
    loop.reach(7);
    CHECK(loop.press('a', 7));
    CHECK(loop.pattern() == Rows{"......a."});
    loop.reach(10);
    CHECK(loop.release(10) == 10);
    CHECK(loop.pattern() == Rows{".-....a."});
}

TEST_CASE("a note and a stop for the next step wait until that begins")
{
    // Example B of the spec: a loop of two steps, and both the key and the release count for step 2.
    Looping loop{{".."}};
    loop.reach(1);
    CHECK(loop.press('a', 2));
    CHECK(loop.release(2) == 3);
    CHECK(loop.pattern() == Rows{".."});
    loop.reach(2);
    CHECK(loop.pattern() == Rows{".a"});
    loop.reach(3);
    CHECK(loop.pattern() == Rows{"-a"});
    loop.reach(9);
    CHECK(loop.pattern() == Rows{"-a"});
}

TEST_CASE("a note is never lost to its own stop")
{
    // Example A of the spec: a loop of one step.
    Looping loop{{"."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    CHECK(loop.release(2) == 2);
    loop.reach(5);
    CHECK(loop.pattern() == Rows{"a"});
}

TEST_CASE("the shortest note is one step long")
{
    Looping loop{{"...."}};
    loop.reach(2);
    CHECK(loop.press('a', 2));
    CHECK(loop.release(2) == 3);
    CHECK(loop.pattern() == Rows{".a.."});
    loop.reach(3);
    CHECK(loop.pattern() == Rows{".a-."});
}

TEST_CASE("what one hears can be some steps behind the engine")
{
    Looping loop{{"......e."}};
    loop.reach(5);
    CHECK(loop.press('a', 2));
    CHECK(loop.pattern() == Rows{".a....e."});
    loop.reach(7);
    CHECK(loop.release(4) == 4);
    CHECK(loop.pattern() == Rows{".a.-..e."});
}

TEST_CASE("an old note stays unless the new one lands on it")
{
    Looping loop{{"..a..c.."}};
    loop.reach(2);
    CHECK(loop.press('e', 2));
    loop.reach(4);
    loop.release(4); // The note on step 3 has ended the new one.
    CHECK(loop.pattern() == Rows{".ea..c.."});
    loop.reach(6);
    CHECK(loop.press('g', 6));
    CHECK(loop.pattern() == Rows{".ea..g.."});
}

TEST_CASE("a stop that is there already does for the new note as well")
{
    // Example D of the spec, up to its second pass.
    Looping loop{{"........"}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(4);
    loop.release(4);
    CHECK(loop.pattern() == Rows{"a..-...."});
    loop.reach(11);
    CHECK(loop.press('c', 11));
    loop.reach(12);
    loop.release(12);
    CHECK(loop.pattern() == Rows{"a.c-...."});
}

TEST_CASE("a stop that waits gives way to the next note")
{
    Looping loop{{"...."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.release(1);
    CHECK(loop.press('c', 2));
    loop.reach(2);
    CHECK(loop.pattern() == Rows{"ac.."});
    loop.release(2);
    loop.reach(3);
    CHECK(loop.pattern() == Rows{"ac-."});
}

TEST_CASE("a second key on the same row takes over, and the first gets no stop")
{
    Looping loop{{"....g..."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(3);
    CHECK(loop.press('c', 3));
    CHECK(loop.pattern() == Rows{"a.c.g..."});

    SUBCASE("and is let go")
    {
        loop.reach(4);
        loop.release(4);
        CHECK(loop.pattern() == Rows{"a.c-g..."});
    }
    SUBCASE("and meets an old note, as the first would")
    {
        loop.reach(6);
        loop.release(6);
        CHECK(loop.pattern() == Rows{"a.c.g..."});
    }
    SUBCASE("and a third one lands on an old note, as the first would")
    {
        loop.reach(5);
        CHECK(loop.press('e', 5));
        CHECK(loop.pattern() == Rows{"a.c.e..."});
        loop.reach(6);
        loop.release(6);
        CHECK(loop.pattern() == Rows{"a.c.e-.."});
    }
    loop.editor.endGroup();
    loop.editor.undo();
    CHECK(loop.pattern() == loop.before);
    CHECK_FALSE(loop.editor.canUndo());
}

TEST_CASE("of two keys for the same step, the later one is written")
{
    Looping loop{{"...."}};
    loop.reach(1);

    SUBCASE("while the first is held")
    {
        CHECK(loop.press('a', 1));
        CHECK(loop.press('c', 1));
    }
    SUBCASE("while the stop of the first waits")
    {
        CHECK(loop.press('a', 1));
        loop.release(1);
        CHECK(loop.press('c', 1));
    }
    loop.release(1);
    loop.reach(4);
    CHECK(loop.pattern() == Rows{"c-.."});
}

TEST_CASE("of two keys that wait for the same step, the later one is written")
{
    Looping loop{{"...."}};
    loop.reach(1);
    CHECK(loop.press('a', 2));
    CHECK(loop.press('c', 2));
    loop.release(2);
    loop.reach(4);
    CHECK(loop.pattern() == Rows{".c-."});
}

TEST_CASE("each row waits for its own notes and stops")
{
    Looping loop{{"....", "a..."}};
    loop.reach(1);
    CHECK(loop.press('c', 2));
    CHECK(loop.release(2) == 3);
    CHECK(loop.press('e', 2, 1));
    CHECK(loop.pattern(2) == Rows{"....", "a..."});
    loop.reach(3);
    CHECK(loop.pattern(2) == Rows{".c-.", "ae.."});
    CHECK(loop.release(4, 1) == 4);
    loop.reach(4);
    CHECK(loop.pattern(2) == Rows{".c-.", "ae.-"});
}

TEST_CASE("a new note on one of the same take also takes away the stop that only that one needs")
{
    // Example D of the spec.
    Looping loop{{"........"}};
    const auto play = [&](char letter, std::uint32_t from, std::uint32_t to) {
        loop.reach(from);
        CHECK(loop.press(letter, from));
        loop.reach(to);
        loop.release(to);
    };
    play('a', 1, 4);
    play('c', 11, 12);
    REQUIRE(loop.pattern() == Rows{"a.c-...."});

    SUBCASE("but not one that another note needs")
    {
        play('e', 17, 18);
        CHECK(loop.pattern() == Rows{"e-c-...."});
    }
    SUBCASE("so the new one can be longer")
    {
        loop.reach(19);
        CHECK(loop.press('e', 19));
        CHECK(loop.pattern() == Rows{"a.e....."});
        loop.reach(22);
        loop.release(22);
        CHECK(loop.pattern() == Rows{"a.e..-.."});
    }
    SUBCASE("also when it has waited")
    {
        loop.reach(18);
        CHECK(loop.press('e', 19));
        CHECK(loop.pattern() == Rows{"a.c-...."});
        loop.reach(19);
        CHECK(loop.pattern() == Rows{"a.e....."});
    }
}

TEST_CASE("an old stop stays when the note before it is replaced")
{
    Looping loop{{"...-"}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.release(1);
    loop.reach(2);
    CHECK(loop.pattern() == Rows{"a-.-"});
    loop.reach(5);
    CHECK(loop.press('c', 5));
    CHECK(loop.pattern() == Rows{"c..-"});
    loop.reach(9);
    CHECK(loop.press('e', 9));
    CHECK(loop.pattern() == Rows{"e..-"});
}

TEST_CASE("a stop stays when a note of another pattern needs it, too")
{
    // The second pattern plays after the first and after the third.
    Looping loop{songWith({{"...."}, {"...."}, {"..a."}}, {0, 1, 2, 1})};
    loop.reach(4);
    CHECK(loop.press('c', 4));
    loop.reach(6);
    loop.release(6);
    REQUIRE(loop.pattern(1, 0) == Rows{"...c...."});
    REQUIRE(loop.pattern(1, 1) == Rows{".-......"});

    SUBCASE("in the song")
    {
        loop.reach(20);
    }
    SUBCASE("also while only the first two are looped")
    {
        loop.options = {.loopPattern = true, .group = PlaceRange{0, 1}};
        loop.reach(12);
    }
    CHECK(loop.press('e', loop.newest));
    CHECK(loop.pattern(1, 0) == Rows{"...e...."});
    CHECK(loop.pattern(1, 1) == Rows{".-......"});
}

TEST_CASE("a stop stays when the same pattern needs it in another row")
{
    Song song = songWith({{"...."}, {"...a"}, {"...."}}, {0, 2});
    song.order.at(0).at(1) = patternWithNumber(1);
    song.order.at(1).at(1) = patternWithNumber(2);
    Looping loop{song};
    loop.reach(4);
    CHECK(loop.press('c', 4));
    loop.release(4);
    loop.reach(12);
    REQUIRE(loop.pattern(1, 2) == Rows{"-......."});
    CHECK(loop.press('e', 12));
    CHECK(loop.pattern(1, 0) == Rows{"...e...."});
    CHECK(loop.pattern(1, 2) == Rows{"-......."});
}

TEST_CASE("a stop comes after the glides that carry the note on")
{
    Looping loop{{"..bd...."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));

    SUBCASE("which are still to come")
    {
        loop.reach(2);
        CHECK(loop.release(3) == 3);
        loop.reach(4);
        CHECK(loop.pattern() == Rows{"a.bd...."});
        loop.reach(5);
        CHECK(loop.pattern() == Rows{"a.bd-..."});
    }
    SUBCASE("which play already")
    {
        loop.reach(4);
        CHECK(loop.release(3) == 5);
        loop.reach(5);
        CHECK(loop.pattern() == Rows{"a.bd-..."});
    }
    SUBCASE("which are over")
    {
        loop.reach(7);
        CHECK(loop.release(6) == 6);
        CHECK(loop.pattern() == Rows{"a.bd.-.."});
    }
}

TEST_CASE("a stop behind a glide stays when the note before the glide is replaced")
{
    // Example E of the spec.
    Looping loop{songWith({{"...."}, {"b..."}, {"...-"}}, {0, 1, 2, 1})};
    loop.reach(4);
    CHECK(loop.press('a', 4));
    loop.reach(6);
    loop.release(6);
    CHECK(loop.pattern(1, 0) == Rows{"...a...."});
    CHECK(loop.pattern(1, 1) == Rows{"b-......"});
    loop.reach(20);
    CHECK(loop.press('c', 20));
    CHECK(loop.pattern(1, 0) == Rows{"...c...."});
    CHECK(loop.pattern(1, 1) == Rows{"b-......"});
}

TEST_CASE("a stop that meets a glide for the second time is dropped")
{
    // The song is A, B. The last step of A and all of B are glides.
    Looping loop{songWith({{"...b"}, {"bd"}}, {0, 1})};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(3);
    loop.release(4);
    loop.reach(5);
    loop.options = {.loopPattern = true, .group = PlaceRange{1, 1}};
    loop.reach(6);
    CHECK(loop.take.isWaiting());

    SUBCASE("when B comes round again")
    {
        loop.reach(7);
        CHECK_FALSE(loop.take.isWaiting());
    }
    SUBCASE("but not after a jump, which starts the count again")
    {
        loop.jumpTo(1, 0);
        loop.reach(8);
        CHECK(loop.take.isWaiting());
        loop.reach(9);
        CHECK_FALSE(loop.take.isWaiting());
    }
    CHECK(loop.pattern(1, 0) == Rows{"a..b...."});
    CHECK(loop.pattern(1, 1) == Rows{"bd......"});
}

TEST_CASE("what waits is written on the step that plays after a jump")
{
    Looping loop{songWith({{"........"}, {"..b....."}}, {0, 1})};
    loop.reach(1);

    SUBCASE("a stop")
    {
        // Example F of the spec.
        CHECK(loop.press('a', 1));
        loop.release(1);
        loop.jumpTo(1, 0);
        loop.reach(2);
        CHECK(loop.pattern(1, 0) == Rows{"a......."});
        CHECK(loop.pattern(1, 1) == Rows{"-.b....."});
    }
    SUBCASE("a stop that meets a glide there")
    {
        CHECK(loop.press('a', 1));
        loop.release(1);
        loop.jumpTo(1, 2);
        loop.reach(3);
        CHECK(loop.pattern(1, 0) == Rows{"a......."});
        CHECK(loop.pattern(1, 1) == Rows{"..b-...."});
    }
    SUBCASE("a note, and its stop after it")
    {
        // Example 3 of the spec about jumping.
        CHECK(loop.press('a', 2));
        loop.release(2);
        loop.jumpTo(1, 0);
        loop.reach(3);
        CHECK(loop.pattern(1, 0) == Rows{"........"});
        CHECK(loop.pattern(1, 1) == Rows{"a-b....."});
    }
    SUBCASE("the stop of a key that is held through it")
    {
        CHECK(loop.press('a', 1));
        loop.jumpTo(1, 5);
        loop.reach(4);
        loop.release(4);
        CHECK(loop.pattern(1, 0) == Rows{"a......."});
        CHECK(loop.pattern(1, 1) == Rows{"..b....-"});
    }
}

TEST_CASE("when the music stops, what waits is written where the song would have gone")
{
    Looping loop{songWith({{"...."}, {"bd.."}}, {0, 1})};

    SUBCASE("a stop")
    {
        loop.reach(1);
        CHECK(loop.press('a', 1));
        loop.release(1);
        loop.take.finishInSilence();
        CHECK(loop.pattern(1, 0) == Rows{"a-......"});
    }
    SUBCASE("a stop behind the glides of the next pattern")
    {
        loop.reach(4);
        CHECK(loop.press('a', 4));
        loop.release(4);
        loop.take.finishInSilence();
        CHECK(loop.pattern(1, 0) == Rows{"...a...."});
        CHECK(loop.pattern(1, 1) == Rows{"bd-....."});
    }
    SUBCASE("a note, and its stop after it")
    {
        loop.reach(4);
        loop.options = {.loopPattern = true, .group = PlaceRange{0, 0}};
        CHECK(loop.press('a', 5));
        loop.release(5);
        loop.take.finishInSilence();
        CHECK(loop.pattern(1, 0) == Rows{"a-......"});
    }
    SUBCASE("but not when nothing would have come")
    {
        loop.reach(8);
        loop.options = {.repeatSong = false};
        CHECK(loop.press('a', 9));
        loop.release(9);
        loop.take.finishInSilence();
        CHECK(loop.pattern(1, 0) == Rows{"........"});
        CHECK(loop.pattern(1, 1) == Rows{"bd......"});
    }
    CHECK_FALSE(loop.take.isWaiting());
}

TEST_CASE("a note finds its step after the song has changed")
{
    Looping loop{{"........"}};
    loop.reach(2);

    SUBCASE("another pattern stands before it now")
    {
        REQUIRE(loop.editor.apply(addPatternAfter({0, 0})).ok());
        REQUIRE(loop.editor.apply(moveInOrder(0, 1)).ok());
        CHECK(loop.press('a', 2));
        CHECK(loop.pattern() == Rows{".a......"});
    }
    SUBCASE("a break stands on the step now")
    {
        REQUIRE(loop.editor.apply(setSlot(0, {0, 1}, PatternBreak{})).ok());
        CHECK_FALSE(loop.press('a', 2));
        CHECK(loop.pattern() == Rows{".|......"});
    }
    SUBCASE("the step is gone")
    {
        loop.take.reach({3, std::nullopt, 0});
        CHECK_FALSE(loop.press('a', 3));
        CHECK(loop.pattern() == Rows{"........"});
    }
}

TEST_CASE("what somebody changes by hand while a key is held counts when it goes up")
{
    Song song = songWith({{"........"}, {"........"}}, {0});
    song.order.at(0).at(1) = patternWithNumber(1); // So the column stays when the first pattern goes.
    Looping loop{std::move(song)};
    loop.reach(5); // The ears are at step 2.
    REQUIRE(loop.press('a', 2));

    SUBCASE("a note in the slot of its stop stays")
    {
        REQUIRE(loop.editor.apply(setSlot(0, {0, 3}, noteFor('e'))).ok());
        CHECK(loop.release(4) == 4);
        CHECK(loop.pattern() == Rows{".a.e...."});
    }
    SUBCASE("a note that is erased needs no stop")
    {
        REQUIRE(loop.editor.apply(setSlot(0, {0, 1}, Empty{})).ok());
        loop.release(7);
        loop.reach(8);
        CHECK(loop.pattern() == Rows{"........"});
    }
    SUBCASE("neither does one whose pattern is taken out, and none is made for it")
    {
        REQUIRE(loop.editor.apply(removeFromColumn({0, 0})).ok());
        loop.release(7);
        loop.reach(8);
        CHECK_FALSE(loop.editor.song().order.at(0).at(0));
        CHECK(loop.editor.song().patterns.size() == 2);
    }
    CHECK_FALSE(loop.take.isWaiting());
}

TEST_CASE("while it wipes, all old notes and stops go that the playhead reaches after the first key")
{
    Looping loop{{"eg-.b.-."}};
    loop.take.setWiping(true);
    loop.reach(3);
    CHECK(loop.pattern() == loop.before);
    CHECK(loop.silenceNow().tracks.empty());
    loop.take.wipeOn({0});
    CHECK(loop.press('a', 4));
    loop.reach(4);
    CHECK(loop.pattern() == Rows{"eg-ab.-."});
    CHECK(loop.silenceNow() == Take::Silence{5, {0}}); // It must not be heard before it goes.
    loop.reach(5);
    CHECK(loop.pattern() == Rows{"eg-a..-."});
    CHECK(loop.silenceNow().tracks.empty());
    CHECK(loop.release(7) == 7);
    loop.reach(7);
    CHECK(loop.pattern() == Rows{"eg-a..-."}); // Its own stop, in the place of an old one.

    SUBCASE("and what is new stays when it comes round again")
    {
        loop.reach(24);
        CHECK(loop.pattern() == Rows{"...a..-."});
    }
    SUBCASE("until it is turned off")
    {
        loop.reach(9);
        loop.take.setWiping(false);
        CHECK(loop.silenceNow().tracks.empty());
        loop.reach(24);
        CHECK(loop.pattern() == Rows{".g-a..-."});
    }
}

TEST_CASE("it wipes on all tracks of the last chord and on no others")
{
    Looping loop{{"eeeeeeee", "gggggggg", "cccccccc", "eeeeeeee"}};
    loop.take.setWiping(true);
    loop.reach(1);
    loop.take.wipeOn({0, 1, 2});
    for (const int track : {0, 1, 2})
        CHECK(loop.press('a', 1, track));
    loop.reach(3);
    CHECK(loop.pattern(4) == Rows{"a..eeeee", "a..ggggg", "a..ccccc", "eeeeeeee"});
    CHECK(loop.silenceNow() == Take::Silence{4, {0, 1, 2}});
    CHECK(loop.silenceNow({3}) == Take::Silence{4, {0, 1, 2, 3}});

    loop.take.wipeOn({1});
    CHECK(loop.press('a', 4, 1));
    loop.reach(6);
    CHECK(loop.pattern(4) == Rows{"a..eeeee", "a..a..gg", "a..ccccc", "eeeeeeee"});
}

TEST_CASE("on a track that is not wiped any more, a stop that still waits leaves an old note alone")
{
    Looping loop{{"eeeeeeee", "gggggggg"}};
    loop.take.setWiping(true);
    loop.reach(1);
    loop.take.wipeOn({0});
    CHECK(loop.press('a', 1));
    loop.reach(3);
    CHECK(loop.release(4) == 4);
    loop.take.wipeOn({1});
    CHECK(loop.press('a', 3, 1));
    loop.reach(5);
    CHECK(loop.pattern(2) == Rows{"a..eeeee", "gga..ggg"});
}

TEST_CASE("what somebody puts on a wiped track by hand during the take stays, and so does the pattern break")
{
    Looping loop{{"........"}};
    loop.take.setWiping(true);
    loop.reach(1);
    constexpr int trackOfBreak = tracksInPattern - 1; // It comes after step 8.
    loop.take.wipeOn({trackOfBreak});
    CHECK(loop.press('a', 1, trackOfBreak));
    REQUIRE(loop.editor.apply(setSlot(0, {trackOfBreak, 3}, noteFor('e'))).ok());
    loop.reach(17);
    CHECK(loop.pattern(tracksInPattern).back() == "a..e....");
    CHECK(loop.next->step == 0); // The third time round, so the break is still there.
}

TEST_CASE("what plays already when a key goes down for an earlier step is wiped, too")
{
    Looping loop{{".eeeee.."}};
    loop.take.setWiping(true);
    loop.reach(4);
    loop.take.wipeOn({0});
    CHECK(loop.press('a', 2)); // The ears are later than the engine.
    CHECK(loop.pattern() == Rows{".a..ee.."});
    CHECK(loop.silenceNow() == Take::Silence{5, {0}});
}

TEST_CASE("backwards, a note goes to the step that plays, and the key writes no stop when it goes up")
{
    Looping loop{{"........"}};
    loop.turn(PlayDirection::backwards);
    loop.reach(3);
    CHECK(loop.press('a', 3));
    CHECK(loop.pattern() == Rows{".....a.."});
    loop.reach(5);
    CHECK(loop.release(5) == 5);
    CHECK_FALSE(loop.take.isWaiting());
    loop.reach(20);
    CHECK(loop.pattern() == Rows{".....a.."});
}

TEST_CASE("backwards, a note for the next step waits until that begins, also when the key is up by then")
{
    Looping loop{{"........"}};
    loop.turn(PlayDirection::backwards);
    loop.reach(1);
    CHECK(loop.press('a', 2));
    CHECK(loop.release(2) == 3);
    CHECK(loop.pattern() == loop.before);
    CHECK(loop.take.isWaiting());
    SUBCASE("which it does")
    {
        loop.reach(2);
    }
    SUBCASE("or until the music stops")
    {
        loop.take.finishInSilence();
    }
    CHECK_FALSE(loop.take.isWaiting());
    CHECK(loop.pattern() == Rows{"......a."});
}

TEST_CASE("a stop that waits when the song turns around is written where the song would have gone")
{
    Looping loop{{"........"}};
    loop.reach(3);
    CHECK(loop.press('a', 3));
    loop.reach(5);
    CHECK(loop.release(6) == 6);
    CHECK(loop.pattern() == Rows{"..a....."});
    loop.turn(PlayDirection::backwards);
    CHECK(loop.pattern() == Rows{"..a..-.."});
    CHECK_FALSE(loop.take.isWaiting());
    loop.reach(20);
    CHECK(loop.pattern() == Rows{"..a..-.."});
}

TEST_CASE("a key that is held while the song turns around gets no stop, and the next one goes where the song goes")
{
    Looping loop{{"........"}};
    loop.reach(3);
    CHECK(loop.press('a', 3));
    CHECK(loop.press('c', 4, 1));
    loop.turn(PlayDirection::backwards);
    loop.reach(4);
    CHECK(loop.pattern(2) == Rows{"..a.....", ".c......"});
    CHECK(loop.release(4) == 4);
    loop.turn(PlayDirection::forwards);
    loop.reach(6);
    CHECK(loop.release(6, 1) == 6);
    CHECK(loop.press('e', 6));
    CHECK(loop.release(7) == 7);
    loop.reach(12);
    CHECK(loop.pattern(2) == Rows{"..ae-...", ".c......"}); // Forwards again, a key writes its stop.
}

TEST_CASE("backwards, it wipes the old notes that the playhead reaches")
{
    Looping loop{{"a-c.e.g."}};
    loop.turn(PlayDirection::backwards);
    loop.take.wipeOn({0});
    loop.take.setWiping(true);
    loop.reach(3); // Step 6.
    CHECK(loop.pattern() == Rows{"a-c.e..."});
    CHECK(loop.silenceNow() == Take::Silence{.visit = 4, .tracks = {0}});
    loop.reach(4);
    CHECK(loop.pattern() == Rows{"a-c....."});
    CHECK(loop.silenceNow().tracks.empty());
}

TEST_CASE("a note stores the key without glide")
{
    Looping loop{{".."}};
    loop.reach(1);
    Note note = noteFor('b');
    REQUIRE(note.glide);
    CHECK(loop.take.press(0, note, 1));
    note.glide = false;
    CHECK(slotAt(loop.editor.song(), loop.editor.song().order.at(0), {0, 0}) == Slot{note});
}

TEST_CASE("Rec Snap can schedule a note two visits ahead")
{
    Looping loop{{"........"}};
    loop.reach(3);
    REQUIRE(loop.press('a', 5));
    loop.release(4);
    loop.reach(6);
    CHECK(loop.pattern() == Rows{"....a-.."});
}
