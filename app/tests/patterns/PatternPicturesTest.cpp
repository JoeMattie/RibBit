#include "app.h"
#include "patterns/PatternPictures.h"

#include <doctest/doctest.h>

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

// The pictures as the arranger keeps them: they hear of every change.
struct Pictures {
    explicit Pictures(Song song = threePatterns()) : editor(std::move(song))
    {
        editor.onChange = [this] { pictures.show(editor.snapshot()); };
        editor.onChange();
    }

    juce::Image of(PatternId pattern) { return pictures.of(pattern); }
    void change(const Command& command) { REQUIRE(editor.apply(command)); }

    Editor editor;
    patterns::PatternPictures pictures;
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
        pictures.change(setTempo(Tempo{99}));
        pictures.change(setVelocity(place, SlotRect{0, 4, 1, 1}, Velocity{20}));
        pictures.change(setSlot(place, inSecond, Note{.pitch = Pitch{50}})); // Another pattern.
        pictures.change(repeatPattern({place, 0}));
        pictures.change(setSlot(place, inFirst, Note{.pitch = Pitch{40}, .instrument = InstrumentNumber{2}}));
        CHECK(pictures.of(first) == before);
    }
    SUBCASE("a pitch")
    {
        pictures.change(transposeSlots(place, SlotRect{0, 4, 1, 1}, 12));
        CHECK_FALSE(lookAlike(pictures.of(first), before));
    }
    SUBCASE("one more note, also of the same pitch")
    {
        pictures.change(setSlot(place, {2, 20}, Note{.pitch = Pitch{40}}));
        CHECK_FALSE(lookAlike(pictures.of(first), before));
        pictures.change(setSlot(place, {2, 20}, Empty{}));
        CHECK(lookAlike(pictures.of(first), before));
    }
    SUBCASE("a stop that holds the note longer")
    {
        pictures.change(setSlot(place, {0, 9}, Stop{}));
        const auto held = pictures.of(first);
        CHECK_FALSE(lookAlike(held, before));
        pictures.change(setSlot(place, {0, 9}, Empty{}));
        pictures.change(setSlot(place, {0, 20}, Stop{}));
        CHECK_FALSE(lookAlike(pictures.of(first), held));
    }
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
