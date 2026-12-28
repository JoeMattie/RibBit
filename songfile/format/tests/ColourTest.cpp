#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr OwnColour green{0x37, 0xc9, 0x71};

/// The sample with another text for the colour of its last pattern.
Result<OpenedSong> sampleWith(const std::string& colour)
{
    return songFromText(test::with(test::sampleSong(), R"("#37c971")", colour), test::synthRules());
}

} // namespace

TEST_CASE("the colour of a pattern can have capital letters, and may be missing")
{
    const auto large = sampleWith(R"("#37C971")");
    REQUIRE(large.ok());
    CHECK(large.value().song.patterns[2].colour == green);
    CHECK(large.value().report.repairs.empty());

    const auto none = songFromText(test::with(test::sampleSong(), R"("colour": "#37c971",)", ""), test::synthRules());
    REQUIRE(none.ok());
    CHECK_FALSE(none.value().song.patterns[2].colour);
    CHECK(none.value().report.repairs.empty());
}

TEST_CASE("a colour that makes no sense is left out as a repair, and everything else opens")
{
    for (const char* wrong : {R"("37c971")", R"("#37c97")", R"("#37c9710")", R"("#37c97g")", R"("# 7c971")", R"("green")", R"("")",
                              "7", "null", "[55, 201, 113]", "{}"}) {
        CAPTURE(wrong);
        const auto opened = sampleWith(wrong);
        REQUIRE(opened.ok());
        CHECK(opened.value().report.repairs.kept() == std::vector<std::string>{"Pattern 12: colour"});
        Song expected = songFromText(test::sampleSong(), test::synthRules()).value().song;
        expected.patterns[2].colour.reset();
        CHECK(opened.value().song == expected);
    }
}

TEST_CASE("an empty pattern that never plays stays in the song when it has a colour")
{
    Song song = songWithFourPatterns();
    song.patterns.push_back({.id = patternWithNumber(7), .colour = green});
    const auto text = songToText(song, test::synthRules());
    REQUIRE(text.ok());
    const auto back = songFromText(text.value(), test::synthRules());
    REQUIRE(back.ok());
    REQUIRE(back.value().song.findPattern(patternWithNumber(7)));
    CHECK(back.value().song.findPattern(patternWithNumber(7))->colour == green);
}

TEST_CASE("the colour of an instrument comes back, and a song without one opens as before")
{
    Song song = makeNewSong();
    song.instruments.push_back({.name = "Bass", .controls = {}, .colour = green});
    const auto text = songToText(song, test::synthRules());
    REQUIRE(text.ok());
    const auto back = songFromText(text.value(), test::synthRules());
    REQUIRE(back.ok());
    CHECK(back.value().song.instruments[1].colour == green);
    CHECK_FALSE(back.value().song.instruments[0].colour);
    CHECK(back.value().report.repairs.empty());
}

TEST_CASE("a sound on its own has no colour")
{
    Instrument sound{.name = "Bass"};
    const auto plain = soundToText(sound, test::synthRules());
    sound.colour = green;
    const auto coloured = soundToText(sound, test::synthRules());
    REQUIRE(plain.ok());
    REQUIRE(coloured.ok());
    CHECK(coloured.value() == plain.value());
}
