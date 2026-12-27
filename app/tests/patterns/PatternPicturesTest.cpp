#include "app.h"
#include "patterns/PatternPictures.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <limits>

using namespace iconsequence;

namespace {
constexpr PatternId first{1}, second{2}, empty{3};
constexpr int place = 0; // The only column, with these three patterns below each other.
constexpr SlotPosition inFirst{0, 4}, inSecond{tracksInPattern, 4};

Song threePatterns()
{
    Song song = makeNewSong();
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
    void change(const Command& command) { REQUIRE(editor.apply(command)); }
    void turn(const std::string& control, const ControlValue& value)
    {
        change(setInstrumentControl(InstrumentNumber{1}, control, value));
    }

    // What the arranger does when no control has moved for a moment.
    void rest()
    {
        if (std::exchange(waitsForRest, false))
            pictures.soundsRest();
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
        pictures.change(setSlot(place, inFirst, Note{.pitch = Pitch{40}, .instrument = InstrumentNumber{2}}));
        CHECK(pictures.of(first) == before);
        pictures.rest();
        CHECK(pictures.of(first) == before);
    }
    SUBCASE("a pitch")
    {
        pictures.change(transposeSlots(place, SlotRect{0, 4, 1, 1}, 12));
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

// From the moment when a control rests until all chips in view are there again. Checks how many of them change.
double millisecondsAfterTurn(Pictures& pictures, int instrument, int changing)
{
    const auto turnTo = [&](double decay) {
        pictures.change(setInstrumentControl(InstrumentNumber{instrument}, "decay", decay));
    };
    std::vector<juce::Image> before, after;
    const auto took = millisecondsFor(
        [&] {
            pictures.rest();
            after = allOf(pictures);
        },
        [&] {
            turnTo(10.0);
            pictures.rest();
            before = allOf(pictures);
            turnTo(10000.0);
        });
    REQUIRE(before.size() == after.size());
    int changed = 0;
    for (size_t i = 0; i < before.size(); ++i)
        changed += before[i] != after[i];
    CHECK(changed == changing);
    return took;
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
    const auto change = millisecondsAfterTurn(pictures, 1, chips);

    const patterns::SongSounds sounds{pictures.editor.song()};
    std::vector<patterns::ColouredPattern> coloured;
    const auto tails = millisecondsFor(
        [&] {
            for (const auto& pattern : pictures.editor.song().patterns)
                coloured.push_back(patterns::colouredPattern(pattern, sounds));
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
    std::cout << "Found out: 80 full chips that change at once take " << change << " ms, of which " << tails
              << " ms to find out how long their notes ring. A movement of a control before that takes " << movement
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
    std::cout << "Found out: 72 chips in view, of which the 18 of one instrument change, take "
              << millisecondsAfterTurn(large, 4, 18) << " ms" << std::endl;

    // As many patterns as the demo song has.
    Pictures small{patternsInView(9, 1, [](int number, int track, int step) -> Slot {
        return step % 4 == track ? Slot{Note{.pitch = Pitch{40 + (step + number) % 36}}} : Slot{Empty{}};
    })};
    std::cout << "Found out: 9 chips that change at once take " << millisecondsAfterTurn(small, 1, 9) << " ms"
              << std::endl;
}
