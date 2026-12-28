#include "app.h"
#include "patterns/PatternPictures.h"
#include "core/edit/AutomationCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {
constexpr PatternId first{1}, second{2}, empty{3};
constexpr int place = 0; // The only column, with these three patterns below each other.
constexpr SlotPosition inFirst{0, 4}, inSecond{tracksInPattern, 4};

Song threePatterns()
{
    Song song = songWithFourPatterns();
    song.instruments.push_back({.name = "Another", .isDrum = false, .controls = {}});
    song.patterns.clear();
    for (const PatternId id : {first, second, empty})
        song.patterns.emplace_back().id = id;
    song.patterns[0].at({0, 4}) = Note{.pitch = Pitch{40}};
    song.patterns[1].at({0, 4}) = Note{.pitch = Pitch{80}};
    Column column;
    column.patterns = {first, second, empty, std::nullopt};
    song.order = {column};
    return song;
}

// The same with sounds that fade by themselves, so that every control of the envelope makes a difference.
Song fadingPatterns()
{
    Song song = threePatterns();
    song.instruments.front().controls = {{"sustain", 0.0}, {"decay", 1000.0}};
    return song;
}

// The pictures as the arranger keeps them: they hear of every change.
struct Pictures {
    explicit Pictures(Song song = threePatterns()) : editor(std::move(song))
    {
        editor.onChange = [this] { waitsForRest = pictures.show(editor.snapshot()) || waitsForRest; };
        editor.onChange();
    }

    juce::Image of(PatternId pattern) { return pictures.of(pattern); }
    float metalOf(PatternId pattern) { return pictures.metalOf(pattern).strength; }
    bool drawWaiting(std::span<const PatternId> inView, const std::function<bool()>& isTimeUp)
    {
        return pictures.drawWaiting(inView, isTimeUp);
    }
    bool hasWaiting() const { return pictures.hasWaiting(); }
    void change(const Command& command) { REQUIRE(editor.apply(command)); }
    void turn(const std::string& control, const ControlValue& value)
    {
        change(setInstrumentControl(InstrumentNumber{1}, control, value));
    }

    // What happens when no control has moved for a moment: the sounds settle, and the pictures wait.
    void settle()
    {
        if (std::exchange(waitsForRest, false))
            pictures.soundsRest();
    }

    // Draws every waiting picture, without a time limit.
    void finish(std::span<const PatternId> inView = {})
    {
        while (pictures.drawWaiting(inView, [] { return false; })) {
        }
    }

    // The same, all drawn at once as before for the tests that are not about the portions.
    void rest()
    {
        settle();
        finish();
    }

    Editor editor;
    patterns::PatternPictures pictures;
    bool waitsForRest = false;
};

bool lookAlike(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.isValid());
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

// Equal pixel for pixel, and both empty count as equal.
bool samePicture(const juce::Image& one, const juce::Image& other)
{
    if (one.isNull() || other.isNull())
        return one.isNull() && other.isNull();
    return lookAlike(one, other);
}

// What somebody sees who opens this song now.
bool looksAsWhenOpened(Pictures& pictures, PatternId pattern)
{
    return lookAlike(pictures.of(pattern), Pictures{pictures.editor.song()}.of(pattern));
}
} // namespace

TEST_CASE("a pattern keeps the very same picture until one of its colours changes")
{
    Pictures pictures;
    const auto before = pictures.of(first);
    REQUIRE(before.isValid());
    CHECK(pictures.of(first) == before);
    CHECK_FALSE(lookAlike(before, pictures.of(second)));

    SUBCASE("what has no colour changes nothing")
    {
        pictures.change(setTempo(Tempo{99})); // This sound does not fade, so it is held as long as before.
        pictures.change(setVelocity(place, SlotRect{0, 4, 1, 1}, Velocity{20}));
        pictures.change(setSlot(place, inSecond, Note{.pitch = Pitch{50}})); // Another pattern.
        pictures.change(repeatPattern({place, 0}));
        CHECK(pictures.of(first) == before);
        pictures.rest();
        CHECK(pictures.of(first) == before);
    }
    SUBCASE("a pitch")
    {
        pictures.change(transposeSlots(place, SlotRect{0, 4, 1, 1}, 12));
        CHECK_FALSE(lookAlike(pictures.of(first), before));
    }
    SUBCASE("another instrument, with the same sound")
    {
        pictures.change(setSlot(place, inFirst, Note{.pitch = Pitch{40}, .instrument = InstrumentNumber{2}}));
        CHECK_FALSE(lookAlike(pictures.of(first), before));
    }
    SUBCASE("one more note, also of the same pitch")
    {
        pictures.change(setSlot(place, {0, 5}, Stop{})); // Else the first note fills the whole chip with this colour.
        const auto oneNote = pictures.of(first);
        pictures.change(setSlot(place, {2, 20}, Note{.pitch = Pitch{40}}));
        CHECK_FALSE(lookAlike(pictures.of(first), oneNote));
        pictures.change(setSlot(place, {2, 20}, Empty{}));
        CHECK(lookAlike(pictures.of(first), oneNote));
    }
    SUBCASE("a stop that cuts the note off, at another place")
    {
        pictures.change(setSlot(place, {0, 9}, Stop{}));
        const auto cutOff = pictures.of(first);
        CHECK_FALSE(lookAlike(cutOff, before));
        pictures.change(setSlot(place, {0, 9}, Empty{}));
        pictures.change(setSlot(place, {0, 20}, Stop{}));
        CHECK_FALSE(lookAlike(pictures.of(first), cutOff));
    }
    SUBCASE("a sound that rings shorter")
    {
        pictures.change(addInstrument({.name = "Short", .isDrum = false, .controls = {{"sustain", 0.0}}}));
        pictures.rest();
        pictures.change(setInstrumentOfNotes(place, SlotRect{0, 4, 1, 1}, InstrumentNumber{3}));
        CHECK_FALSE(lookAlike(pictures.of(first), before));
    }
}

TEST_CASE("the tempo, the shuffle and each control of the envelope count when they rest, and not before")
{
    using Turn = std::function<void(Pictures&, double part)>; // From 0 to 1
    const auto turnTo = [](const char* control, double last) {
        return [=](Pictures& pictures, double part) { pictures.turn(control, last * part); };
    };
    const std::vector<std::pair<const char*, Turn>> turns{
        {"tempo",
         [](Pictures& pictures, double part) {
             pictures.change(setTempo(Tempo{120 + static_cast<int>(160 * part)}));
         }},
        {"shuffle",
         [](Pictures& pictures, double part) {
             pictures.change(setShuffle(Shuffle{static_cast<int>(80 * part)}));
         }},
        {"attack", turnTo("attack", 900.0)},
        {"decay", turnTo("decay", 9000.0)},
        {"sustain", turnTo("sustain", 60.0)},
        {"length", turnTo("length_ms", 150.0)},
        {"release", turnTo("release", 9000.0)},
    };
    for (const auto& [name, turn] : turns) {
        CAPTURE(name);
        Song song = fadingPatterns();
        if (std::string{name} == "release")
            song.instruments.front().controls["length_ms"] = 20.0;
        if (std::string{name} == "shuffle")
            song.instruments.front().controls["decay"] = 1700.0;
        Pictures pictures{song};
        const auto before = pictures.of(first);
        for (const double part : {0.2, 0.5, 0.7, 1.0}) { // It goes on.
            turn(pictures, part);
            CHECK(pictures.of(first) == before);
        }
        REQUIRE(pictures.waitsForRest);
        pictures.rest();
        const auto after = pictures.of(first);
        CHECK_FALSE(lookAlike(after, before));
        CHECK(looksAsWhenOpened(pictures, first));

        turn(pictures, 0.5);
        CHECK(pictures.of(first) == after);
        turn(pictures, 1.0); // Back where it was
        pictures.rest();
        CHECK(pictures.of(first) == after);
    }
}

TEST_CASE("the metal of a chip comes at once with an arp note, and with Arp when it rests")
{
    Pictures pictures;
    const auto before = pictures.of(first), other = pictures.of(second);
    CHECK(pictures.metalOf(first) == 0);
    CHECK(pictures.metalOf(PatternId{99}) == 0);
    SUBCASE("a note becomes an arp note")
    {
        Note note{.pitch = Pitch{40}};
        note.arp.emplace().set(0, 4);
        pictures.change(setSlot(place, inFirst, note));
        CHECK(pictures.metalOf(first) == 1);
        CHECK_FALSE(pictures.waitsForRest);
        CHECK(pictures.metalOf(second) == 0);
        pictures.editor.undo();
        CHECK(pictures.metalOf(first) == 0);
    }
    SUBCASE("Arp goes on")
    {
        pictures.turn("arpeggio", "on");
        CHECK(pictures.metalOf(first) == 0);
        pictures.rest();
        CHECK(pictures.metalOf(first) == 1);
        CHECK(pictures.metalOf(second) == 1);
        const auto height = pictures.pictures.metalOf(first).chordHeight;
        pictures.turn("arpeggio_2", 12.0);
        CHECK(pictures.pictures.metalOf(first).chordHeight == height);
        pictures.rest();
        CHECK(pictures.pictures.metalOf(first).chordHeight == 6);
        pictures.turn("arpeggio", "off");
        pictures.rest();
        CHECK(pictures.metalOf(first) == 0);
    }
    CHECK(pictures.of(first) == before); // The colours below it stay the very same.
    CHECK(pictures.of(second) == other);
}

TEST_CASE("a chip turns to glass at once when an automation note comes, and back when one goes, and no other chip does")
{
    Pictures pictures;
    const auto before = pictures.of(first), other = pictures.of(second);
    const auto glassOf = [&](PatternId pattern) { return pictures.pictures.glassOf(pattern); };
    for (const PatternId pattern : {first, second, empty, PatternId{99}})
        CHECK(glassOf(pattern) == patterns::PatternGlass{});

    const AutomationNote quieter{.changes = {{"track.1.volume", 50.0}}};
    constexpr SlotPosition added{1, 8};
    pictures.change(setAutomationNote(place, inFirst, quieter));
    const auto withOne = glassOf(first);
    CHECK(withOne.isThere());
    CHECK(withOne.amount() == 0);
    CHECK_FALSE(withOne.isAlone);
    CHECK_FALSE(pictures.waitsForRest);
    pictures.change(setAutomationNote(place, added, quieter));
    CHECK(glassOf(first).amount() > withOne.amount());
    CHECK_FALSE(glassOf(second).isThere());
    SUBCASE("deleted")
    {
        pictures.change(clearAutomation(place, SlotRect::single(added)));
        CHECK(glassOf(first) == withOne);
        pictures.editor.undo();
        CHECK(glassOf(first).amount() > withOne.amount());
    }
    SUBCASE("moved into another pattern")
    {
        pictures.change(moveAutomation(place, SlotRect::single(added), {.tracks = tracksInPattern}));
        CHECK(glassOf(first) == withOne);
        CHECK(glassOf(second).isThere());
    }
    SUBCASE("in a pattern without notes")
    {
        pictures.change(setAutomationNote(place, {2 * tracksInPattern, 0}, quieter));
        CHECK(glassOf(empty).isAlone);
        CHECK(pictures.of(empty).isNull());
    }
    CHECK(pictures.of(first) == before); // The colours below it stay the very same.
    CHECK(pictures.of(second) == other);
}

TEST_CASE("a new colour of an instrument changes every chip with that instrument when it rests, and no other")
{
    Song song = threePatterns();
    song.patterns[1].at({0, 4}) = Note{.pitch = Pitch{80}, .instrument = InstrumentNumber{2}};
    song.patterns[2].at({3, 0}) = Note{.pitch = Pitch{60}};
    Pictures pictures{song};
    const auto before = pictures.of(first), other = pictures.of(second), third = pictures.of(empty);
    for (const int red : {40, 90, 250}) { // Somebody drags in the colour picker.
        pictures.change(setInstrumentColour(InstrumentNumber{1}, OwnColour{static_cast<std::uint8_t>(red), 20, 20}));
        CHECK(pictures.waitsForRest);
        CHECK(pictures.of(first) == before);
    }
    pictures.rest();
    CHECK_FALSE(lookAlike(pictures.of(first), before));
    CHECK_FALSE(lookAlike(pictures.of(empty), third));
    CHECK(looksAsWhenOpened(pictures, first));
    CHECK(pictures.of(second) == other);

    pictures.editor.undo(); // Each colour was a step of its own here.
    pictures.editor.undo();
    pictures.editor.undo();
    pictures.rest();
    CHECK(lookAlike(pictures.of(first), before));
}

TEST_CASE("a control that does not change how long notes ring has nothing to wait for")
{
    Pictures pictures{fadingPatterns()};
    const auto before = pictures.of(first);
    pictures.turn("cutoff", 500.0);
    pictures.turn("volume", 0.3);
    pictures.change(setTrackVolume(0, Volume{10}));
    pictures.change(renameInstrument(InstrumentNumber{1}, "Another name"));
    CHECK_FALSE(pictures.waitsForRest);
    CHECK(pictures.of(first) == before);
}

TEST_CASE("a note that changes while a control turns counts at once, and the control when it rests")
{
    Pictures pictures{fadingPatterns()};
    REQUIRE(pictures.of(first).isValid());
    const auto other = pictures.of(second);
    pictures.turn("decay", 4000.0);
    pictures.change(setSlot(place, {1, 20}, Note{.pitch = Pitch{100}}));

    auto withNote = fadingPatterns();
    withNote.patterns.front().at({1, 20}) = Note{.pitch = Pitch{100}};
    CHECK(lookAlike(pictures.of(first), Pictures{withNote}.of(first)));
    CHECK(pictures.of(second) == other);

    pictures.turn("decay", 9000.0);
    pictures.rest();
    CHECK(looksAsWhenOpened(pictures, first));
    CHECK(looksAsWhenOpened(pictures, second));
    CHECK_FALSE(lookAlike(pictures.of(second), other));
}

TEST_CASE("undo and redo of a turn count when they rest too, and give the same pictures again")
{
    Pictures pictures{fadingPatterns()};
    const auto before = pictures.of(first);
    pictures.turn("decay", 9000.0);
    pictures.rest();
    const auto after = pictures.of(first);

    pictures.editor.undo();
    CHECK(pictures.of(first) == after);
    pictures.rest();
    CHECK(lookAlike(pictures.of(first), before));
    pictures.editor.redo();
    pictures.rest();
    CHECK(lookAlike(pictures.of(first), after));
}

TEST_CASE("another song counts at once with its own sounds, also while a control turns")
{
    Pictures pictures{fadingPatterns()};
    const auto before = pictures.of(first);
    SUBCASE("while nothing waits") {}
    SUBCASE("while a control turns") { pictures.turn("decay", 9000.0); }

    Song other = fadingPatterns(); // The same notes
    other.instruments.front().controls["decay"] = 3000.0;
    REQUIRE(pictures.editor.open(other));
    const auto opened = pictures.of(first);
    CHECK_FALSE(lookAlike(opened, before));
    CHECK(lookAlike(opened, Pictures{other}.of(first)));
    pictures.rest(); // Comes from the turn in the song before.
    CHECK(pictures.of(first) == opened);
}

TEST_CASE("only the pictures asked for last are kept, so that a long song takes no more memory")
{
    constexpr int kept = static_cast<int>(patterns::PatternPictures::mostKept);
    Song song = threePatterns();
    song.patterns.clear();
    for (int number = 0; number <= kept; ++number) {
        auto& pattern = song.patterns.emplace_back();
        pattern.id = patternWithNumber(number);
        pattern.at({0, 4}) = Note{};
    }
    song.order.front().patterns = {patternWithNumber(0), std::nullopt, std::nullopt, std::nullopt};
    Pictures pictures{song};

    std::vector<juce::Image> before;
    for (int number = 0; number < kept; ++number)
        before.push_back(pictures.of(patternWithNumber(number)));
    CHECK(pictures.of(patternWithNumber(0)) == before.front()); // So number 1 is the one to go.
    pictures.of(patternWithNumber(kept));
    CHECK(pictures.of(patternWithNumber(0)) == before.front());
    CHECK(pictures.of(patternWithNumber(2)) == before[2]);
    CHECK(pictures.of(patternWithNumber(kept - 1)) == before.back());
    const auto again = pictures.of(patternWithNumber(1));
    CHECK(again != before[1]);
    CHECK(lookAlike(again, before[1]));
}

TEST_CASE("undo and redo change the picture as well, and never draw over one that was handed out")
{
    Pictures pictures;
    const auto low = pictures.of(first);
    const auto lowAsItWas = low.createCopy();
    pictures.change(transposeSlots(place, SlotRect{0, 4, 1, 1}, 30));
    const auto high = pictures.of(first);
    CHECK_FALSE(lookAlike(high, low));

    pictures.editor.undo();
    CHECK(lookAlike(pictures.of(first), low));
    CHECK(pictures.of(first) != high);
    pictures.editor.redo();
    CHECK(lookAlike(pictures.of(first), high));
    CHECK(lookAlike(low, lowAsItWas));
}

TEST_CASE("an empty pattern has no picture, until a note comes and after it has gone")
{
    Pictures pictures;
    constexpr SlotPosition inEmpty{2 * tracksInPattern, 0};
    CHECK(pictures.of(empty).isNull());
    pictures.change(setSlot(place, inEmpty, Note{}));
    CHECK(pictures.of(empty).isValid());
    pictures.change(setSlot(place, inEmpty, Empty{}));
    CHECK(pictures.of(empty).isNull());
}

TEST_CASE("a number that now belongs to another pattern gets the picture of that one")
{
    Pictures pictures;
    const auto ofFirst = pictures.of(first), ofSecond = pictures.of(second);
    auto other = threePatterns();
    std::swap(other.patterns[0].slots, other.patterns[1].slots);
    REQUIRE(pictures.editor.open(other));
    CHECK(lookAlike(pictures.of(first), ofSecond));
    CHECK(lookAlike(pictures.of(second), ofFirst));
}

TEST_CASE("a pattern that is not in the song has no picture")
{
    CHECK(patterns::PatternPictures{}.of(first).isNull());

    Pictures pictures;
    CHECK(pictures.of(PatternId{77}).isNull());
    REQUIRE(pictures.of(second).isValid());
    auto withoutSecond = threePatterns();
    std::erase_if(withoutSecond.patterns, [](const Pattern& pattern) { return pattern.id == second; });
    withoutSecond.order.front().at(1) = std::nullopt;
    REQUIRE(pictures.editor.open(withoutSecond));
    CHECK(pictures.of(second).isNull());
}

// The cases from here on say how long it takes, also in the runs at GitHub. They have no limit, because other programs
// can slow them down.
namespace {
// The best of five rounds.
double millisecondsFor(const std::function<void()>& work, const std::function<void()>& prepare)
{
    using Clock = std::chrono::steady_clock;
    double best = std::numeric_limits<double>::max();
    for (int round = 0; round < 5; ++round) {
        prepare();
        const auto start = Clock::now();
        work();
        best = std::min(best, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    }
    return best;
}

// A song in which each pattern is another one. Its sounds fade by themselves.
Song patternsInView(int count, int instruments, const std::function<Slot(int number, int track, int step)>& slotOf)
{
    Song song = threePatterns();
    song.patterns.clear();
    for (int number = 0; number < count; ++number) {
        auto& pattern = song.patterns.emplace_back();
        pattern.id = patternWithNumber(number);
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; ++step)
                pattern.at({track, step}) = slotOf(number, track, step);
    }
    song.order.front().patterns = {patternWithNumber(0), std::nullopt, std::nullopt, std::nullopt};
    song.instruments.clear();
    while (static_cast<int>(song.instruments.size()) < instruments)
        song.instruments.push_back({.name = "One", .isDrum = false, .controls = {{"sustain", 0.0}}});
    return song;
}

std::vector<juce::Image> allOf(Pictures& pictures)
{
    std::vector<juce::Image> all;
    for (const auto& pattern : pictures.editor.song().patterns)
        all.push_back(pictures.of(pattern.id));
    return all;
}

struct ChipTimes {
    double all = std::numeric_limits<double>::max();
    double slowest = 0;
};

std::vector<PatternId> idsOf(const Song& song)
{
    std::vector<PatternId> ids;
    for (const auto& pattern : song.patterns)
        ids.push_back(pattern.id);
    return ids;
}

// How long it takes to work out the chips when a control rests, in the best of five rounds. Checks how many change.
ChipTimes millisecondsAfterTurn(Pictures& pictures, int instrument, int changing)
{
    using Clock = std::chrono::steady_clock;
    const auto turnTo = [&](double decay) {
        pictures.change(setInstrumentControl(InstrumentNumber{instrument}, "decay", decay));
    };
    std::vector<juce::Image> before, after;
    ChipTimes best;
    for (int round = 0; round < 5; ++round) {
        turnTo(10.0);
        pictures.rest();
        before = allOf(pictures);
        turnTo(10000.0);
        pictures.settle();

        ChipTimes times{0, 0};
        auto last = Clock::now();
        const auto countChip = [&] {
            const auto now = Clock::now();
            const auto took = std::chrono::duration<double, std::milli>(now - std::exchange(last, now)).count();
            times.all += took;
            times.slowest = std::max(times.slowest, took);
            return false;
        };
        pictures.drawWaiting({}, countChip);
        countChip();
        after = allOf(pictures);
        if (times.all < best.all)
            best = times;
    }
    REQUIRE(before.size() == after.size());
    int changed = 0;
    for (size_t i = 0; i < before.size(); ++i)
        changed += before[i] != after[i];
    CHECK(changed == changing);
    return best;
}
} // namespace

TEST_CASE("the time for 80 full chips that change at once")
{
    constexpr int chips = 80; // As many as are in view when 18 columns are whole and two are cut.
    Pictures pictures{patternsInView(chips, InstrumentNumber::highest, [](int number, int track, int step) -> Slot {
        if (step % 2 == 1)
            return Empty{};
        return Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19 + number) % 85}};
    })};
    const auto times = millisecondsAfterTurn(pictures, 1, chips);

    const patterns::SongSounds sounds{pictures.editor.song()};
    std::vector<patterns::ColouredPattern> coloured;
    const auto tails = millisecondsFor(
        [&] {
            for (const auto& pattern : pictures.editor.song().patterns)
                coloured.push_back(patterns::colouredPattern(pattern, sounds, *look::palette()));
        },
        [&] { coloured.clear(); });
    CHECK(std::ranges::all_of(coloured, [](const auto& one) { return patterns::filledSlots(one) == 128; }));

    double decay = 20.0;
    const auto movement = millisecondsFor(
        [&] {
            pictures.turn("decay", decay);
            allOf(pictures);
        },
        [&] { decay += 1.0; });
    std::cout << "Found out: to work out 80 full chips takes " << times.all << " ms, the slowest " << times.slowest
              << " ms, and all their tails " << tails << " ms. A movement of a control before that takes " << movement
              << " ms" << std::endl;
}

TEST_CASE("the time for the chips of an ordinary song after a control rests")
{
    // Below each other: drums, a bass, chords and a tune.
    Pictures large{patternsInView(72, 6, [](int number, int track, int step) -> Slot {
        const int row = number % rowCount;
        const int instrument = row == 0 ? 1 + track % 3 : row + 3;
        if ((step + number / rowCount) % (row == 0 ? 4 : 2 + row) != track % 2)
            return Empty{};
        return Note{.pitch = Pitch{40 + (step * 5 + track * 7 + number) % 36},
                    .instrument = InstrumentNumber{instrument}};
    })};
    const auto largeTimes = millisecondsAfterTurn(large, 4, 18);
    std::cout << "Found out: to work out 72 chips, of which the 18 of one instrument change, takes " << largeTimes.all
              << " ms, the slowest " << largeTimes.slowest << " ms" << std::endl;

    // As many patterns as the demo song has.
    Pictures small{patternsInView(9, 1, [](int number, int track, int step) -> Slot {
        return step % 4 == track ? Slot{Note{.pitch = Pitch{40 + (step + number) % 36}}} : Slot{Empty{}};
    })};
    const auto smallTimes = millisecondsAfterTurn(small, 1, 9);
    std::cout << "Found out: to work out 9 chips takes " << smallTimes.all << " ms, the slowest " << smallTimes.slowest
              << " ms" << std::endl;
}

namespace {
Slot busySlot(int number, int track, int step)
{
    if (step % 2 == 1)
        return Empty{};
    return Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19 + number) % 85}};
}

// Columns of patterns, all in the song, so that a pattern can be found at its place and row.
Song patternsInGrid(int columns, int instruments, const std::function<Slot(int, int, int)>& slotOf)
{
    Song song = patternsInView(columns * rowCount, instruments, slotOf);
    song.order.clear();
    for (int column = 0; column < columns; ++column) {
        Column placeInOrder;
        for (int row = 0; row < rowCount; ++row)
            placeInOrder.at(row) = patternWithNumber(column * rowCount + row);
        song.order.push_back(placeInOrder);
    }
    return song;
}

// The patterns of the grid from left to right and from the top row down.
std::vector<PatternId> gridView(const Song& song)
{
    std::vector<PatternId> ids;
    for (const auto& column : song.order)
        for (const auto& pattern : column.patterns)
            if (pattern && std::ranges::find(ids, *pattern) == ids.end())
                ids.push_back(*pattern);
    return ids;
}

bool drawOne(Pictures& pictures, std::span<const PatternId> inView)
{
    return pictures.drawWaiting(inView, [] { return true; });
}

void checkAsOpenedFresh(Pictures& pictures)
{
    Pictures fresh{pictures.editor.song()};
    for (const auto& pattern : pictures.editor.song().patterns)
        CHECK(samePicture(pictures.of(pattern.id), fresh.of(pattern.id)));
    CHECK_FALSE(pictures.hasWaiting());
}
} // namespace

TEST_CASE("the chips after a rest are drawn in portions, in view order, and end as when opened fresh")
{
    constexpr int chips = 80;
    double chipCost = 4.0;
    SUBCASE("several chips fit in one portion") { chipCost = 4.0; }
    SUBCASE("one chip takes longer than a whole portion") { chipCost = 12.0; }

    Song song = patternsInView(chips, InstrumentNumber::highest, [](int number, int track, int step) -> Slot {
        if (step % 2 == 1)
            return Empty{};
        return Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19 + number) % 85}};
    });
    Pictures pictures{song};
    const auto every = idsOf(song);
    for (const PatternId id : every)
        pictures.of(id);
    pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10.0));
    pictures.rest();
    std::vector<juce::Image> old(chips);
    for (int number = 0; number < chips; ++number)
        old[static_cast<std::size_t>(number)] = pictures.of(patternWithNumber(number));

    pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10000.0));
    pictures.settle();
    for (int number = 0; number < chips; ++number)
        CHECK(pictures.of(patternWithNumber(number)) == old[static_cast<std::size_t>(number)]);
    REQUIRE(pictures.hasWaiting());

    std::vector<PatternId> inView;
    for (const int number : {5, 2, 40, 7, 79, 0, 12, 33})
        inView.push_back(patternWithNumber(number));
    std::vector<int> expectedOrder;
    for (const PatternId id : inView)
        expectedOrder.push_back(shownNumber(id));
    for (int number = 0; number < chips; ++number)
        if (std::ranges::find(expectedOrder, number) == expectedOrder.end())
            expectedOrder.push_back(number);

    double now = 0.0;
    std::vector<bool> drawn(chips, false);
    size_t nextExpected = 0;
    int portions = 0;
    bool waiting = true;
    while (waiting) {
        REQUIRE(portions < 200);
        const double started = now;
        waiting = pictures.drawWaiting(inView, [&] {
            now += chipCost;
            return now - started >= 10.0;
        });
        ++portions;
        int drawnNow = 0;
        for (int number = 0; number < chips; ++number) {
            if (drawn[static_cast<std::size_t>(number)] ||
                pictures.of(patternWithNumber(number)) == old[static_cast<std::size_t>(number)])
                continue;
            drawn[static_cast<std::size_t>(number)] = true;
            ++drawnNow;
            REQUIRE(nextExpected < expectedOrder.size());
            if (chipCost >= 10.0) // One chip in each portion, so the order of the portions is the order of drawing.
                CHECK(number == expectedOrder[nextExpected]);
            ++nextExpected;
        }
        CHECK(drawnNow >= 1);
        if (chipCost >= 10.0)
            CHECK(drawnNow == 1);
        if (waiting)
            CHECK(now - started >= 10.0);
    }
    CHECK(nextExpected == expectedOrder.size());
    CHECK_FALSE(pictures.hasWaiting());
    Pictures fresh{pictures.editor.song()};
    for (const PatternId id : every)
        CHECK(lookAlike(pictures.of(id), fresh.of(id)));
}

TEST_CASE("a control that moves or goes back while chips wait starts over at the next rest")
{
    Song song = patternsInGrid(6, InstrumentNumber::highest, busySlot);
    Pictures pictures{song};
    const auto inView = gridView(song);
    for (const PatternId id : inView)
        pictures.of(id);
    const auto turnTo = [&](double decay) {
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", decay));
    };
    turnTo(10.0);
    pictures.rest();
    std::vector<juce::Image> firstPictures;
    for (const PatternId id : inView)
        firstPictures.push_back(pictures.of(id));

    SUBCASE("a control moves again while chips wait, and the rest waits with it")
    {
        turnTo(10000.0);
        pictures.settle();
        REQUIRE(drawOne(pictures, inView));
        CHECK(pictures.of(inView.front()) != firstPictures.front());
        turnTo(5000.0);
        CHECK(drawOne(pictures, inView)); // Still waiting, but nothing is drawn while the control turns.
        CHECK(pictures.of(inView[1]) == firstPictures[1]);
        pictures.settle();
        pictures.finish(inView);
        checkAsOpenedFresh(pictures);
    }
    SUBCASE("the control goes back to its first value while chips wait")
    {
        turnTo(10000.0);
        pictures.settle();
        REQUIRE(drawOne(pictures, inView));
        CHECK(pictures.of(inView.front()) != firstPictures.front());
        turnTo(10.0);
        pictures.settle();
        pictures.finish(inView);
        checkAsOpenedFresh(pictures);
        CHECK(lookAlike(pictures.of(inView.front()), firstPictures.front()));
    }
}

TEST_CASE("a note on a waiting, finished or out-of-view chip counts at once, also with Undo and Redo")
{
    Song song = patternsInGrid(6, InstrumentNumber::highest, busySlot);
    Pictures pictures{song};
    auto inView = gridView(song);
    const PatternId outOfView = inView.back();
    inView.pop_back();
    for (const PatternId id : gridView(song))
        pictures.of(id);
    pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10.0));
    pictures.rest();
    pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10000.0));
    pictures.settle();
    REQUIRE(drawOne(pictures, inView));
    const PatternId finished = inView.front();
    const PatternId waiting = inView[1];

    for (const PatternId target : {waiting, finished, outOfView}) {
        CAPTURE(shownNumber(target));
        const int number = shownNumber(target);
        const int column = number / rowCount;
        const int row = number % rowCount;
        const auto before = pictures.of(target);
        pictures.change(setSlot(column, {row * tracksInPattern + 1, 5}, Note{.pitch = Pitch{100}}));
        const auto changed = pictures.of(target);
        CHECK_FALSE(lookAlike(changed, before));
        {
            Pictures fresh{pictures.editor.song()};
            CHECK(samePicture(changed, fresh.of(target)));
        }
        pictures.editor.undo();
        {
            Pictures fresh{pictures.editor.song()};
            CHECK(samePicture(pictures.of(target), fresh.of(target)));
        }
        pictures.editor.redo();
        {
            Pictures fresh{pictures.editor.song()};
            CHECK(samePicture(pictures.of(target), fresh.of(target)));
        }
    }
    pictures.finish(inView);
    checkAsOpenedFresh(pictures);
}

TEST_CASE("a pattern removed, given another's number or another song opened while chips wait still end fresh")
{
    SUBCASE("a pattern is removed while it waits")
    {
        Song song = patternsInGrid(6, InstrumentNumber::highest, busySlot);
        Pictures pictures{song};
        const auto inView = gridView(song);
        for (const PatternId id : inView)
            pictures.of(id);
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10.0));
        pictures.rest();
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10000.0));
        pictures.settle();
        REQUIRE(drawOne(pictures, inView));
        const PatternId target = inView[2];
        pictures.change(removePattern(target));
        CHECK(pictures.of(target).isNull());
        pictures.finish(inView);
        checkAsOpenedFresh(pictures);
        pictures.editor.undo();
        {
            Pictures fresh{pictures.editor.song()};
            CHECK(samePicture(pictures.of(target), fresh.of(target)));
        }
        pictures.finish(inView);
        checkAsOpenedFresh(pictures);
    }
    SUBCASE("the number goes to another pattern while it waits")
    {
        Song song = patternsInGrid(6, InstrumentNumber::highest, busySlot);
        Pictures pictures{song};
        const auto inView = gridView(song);
        for (const PatternId id : inView)
            pictures.of(id);
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10.0));
        pictures.rest();
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10000.0));
        pictures.settle();
        REQUIRE(drawOne(pictures, inView));
        const PatternId target = inView[2];
        const int number = shownNumber(target);
        const int column = number / rowCount;
        const int row = number % rowCount;
        pictures.change(removePattern(target));
        pictures.change(addPatternIn({column, row}));
        REQUIRE(pictures.editor.song().order.at(static_cast<size_t>(column)).at(row) == target);
        pictures.change(setSlot(column, {row * tracksInPattern, 4}, Note{.pitch = Pitch{90}}));
        {
            Pictures fresh{pictures.editor.song()};
            CHECK(samePicture(pictures.of(target), fresh.of(target)));
        }
        pictures.finish(inView);
        checkAsOpenedFresh(pictures);
    }
    SUBCASE("another song is opened while chips wait")
    {
        Song song = patternsInGrid(6, InstrumentNumber::highest, busySlot);
        Pictures pictures{song};
        const auto inView = gridView(song);
        for (const PatternId id : inView)
            pictures.of(id);
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10.0));
        pictures.rest();
        pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10000.0));
        pictures.settle();
        REQUIRE(drawOne(pictures, inView));
        Song other = patternsInGrid(6, InstrumentNumber::highest, [](int number, int track, int step) -> Slot {
            if (step % 3 != 1)
                return Empty{};
            return Note{.pitch = Pitch{Pitch::lowest + (number * 3 + step + track) % 70}};
        });
        REQUIRE(pictures.editor.open(other));
        CHECK_FALSE(pictures.hasWaiting());
        checkAsOpenedFresh(pictures);
    }
}

TEST_CASE("a picture that was handed out never changes while waiting pictures are drawn")
{
    Song song = patternsInGrid(4, InstrumentNumber::highest, busySlot);
    Pictures pictures{song};
    const auto inView = gridView(song);
    for (const PatternId id : inView)
        pictures.of(id);
    pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10.0));
    pictures.rest();
    std::vector<juce::Image> old;
    std::vector<juce::Image> copies;
    for (const PatternId id : inView) {
        old.push_back(pictures.of(id));
        copies.push_back(old.back().createCopy());
    }
    pictures.change(setInstrumentControl(InstrumentNumber{1}, "decay", 10000.0));
    pictures.settle();
    bool waiting = true;
    bool capturedMid = false;
    juce::Image mid, midCopy;
    while (waiting) {
        waiting = drawOne(pictures, inView);
        for (size_t i = 0; i < inView.size(); ++i)
            CHECK(lookAlike(old[i], copies[i]));
        if (!capturedMid && pictures.of(inView.front()) != old.front()) {
            mid = pictures.of(inView.front());
            midCopy = mid.createCopy();
            capturedMid = true;
        } else if (capturedMid) {
            CHECK(lookAlike(mid, midCopy));
        }
    }
    REQUIRE(capturedMid);
    CHECK_FALSE(pictures.hasWaiting());
}
