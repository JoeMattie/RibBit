#include "songfile/format/FieldReader.h"
#include "songfile/format/FileNotes.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <variant>
#include <vector>

using namespace iconsequence;
using test::with;

namespace {

std::string trackWith(int volume)
{
    return "{\"volume\":" + std::to_string(volume) + ",\"mute\":false,\"solo\":false}";
}

/// With volumes from 11 on.
std::string tracksWith(int count)
{
    std::string tracks = trackWith(11);
    for (int track = 1; track < count; ++track)
        tracks += ',' + trackWith(11 + track);
    return tracks;
}

/// Every value here appears once, except mute and solo, so that a test can replace it.
const std::string plain =
    R"({"format":"pattern-song","formatVersion":2,"oldestReader":2,"savedBy":"test",)"
    R"("song":{"title":"Title","author":"Author","comment":"Comment","tempo":133,"shuffle":37},)"
    R"("shape":{"rows":4,"tracksInPattern":4,"steps":32},)"
    R"("tracks":[)" +
    tracksWith(trackCount) +
    R"(],"master":{"volume":90},)"
    R"("instruments":[{"number":1,"name":"Bass","drum":true,"synthVersion":7,"settings":{"cutoff":500.0,"tune":4,)"
    R"("waveform":"saw"}}],)"
    R"("patterns":[{"number":0,"cells":[{"track":2,"step":3,"type":"note","pitch":48,"instrument":5,"velocity":101,)"
    R"("glide":true}]}],"order":[[0,null,null,null],[null,null,null,0]]})";

const std::string wholeOrder = "\"order\":[[0,null,null,null],[null,null,null,0]]";

SoundRules rulesForSynth(int newest)
{
    SoundRules rules = test::synthRules();
    rules.newestSynth = SynthVersion{newest};
    return rules;
}

Result<OpenedSong> read(std::string_view text)
{
    return songFromText(text, rulesForSynth(9));
}

OpenedSong opened(std::string_view text)
{
    auto result = read(text);
    REQUIRE_MESSAGE(result.ok(), std::string(text));
    return std::move(result).value();
}

/// The text without a field, and without one of the commas beside it.
std::string without(const std::string& text, const std::string& field)
{
    if (text.find(field + ",") != std::string::npos)
        return with(text, field + ",", "");
    return with(text, "," + field, "");
}

const Note& onlyNote(const Song& song)
{
    return std::get<Note>(song.patterns.at(0).at({1, 2}));
}

struct NumberField {
    std::string name;
    std::string value;
    int lowest;
    int highest;
    int fallback;
    std::function<int(const Song&)> get;
};

const std::vector<NumberField> numberFields{
    {"tempo", "133", 40, 280, 120, [](const Song& song) { return song.tempo.value(); }},
    {"shuffle", "37", 0, 100, 0, [](const Song& song) { return song.shuffle.value(); }},
    {"volume", "13", 0, 100, 60, [](const Song& song) { return song.tracks[2].volume.value(); }},
    {"volume", "90", 0, 100, 100, [](const Song& song) { return song.masterVolume.value(); }},
    {"synthVersion", "7", 1, 999'999, 1, [](const Song& song) { return song.instruments[0].synthVersion.value(); }},
    {"instrument", "5", 1, 99, 1, [](const Song& song) { return onlyNote(song).instrument.value(); }},
    {"velocity", "101", 1, 127, 127, [](const Song& song) { return onlyNote(song).velocity.value(); }},
};

void checkNumber(const NumberField& field, const std::string& written, int expected, bool repaired)
{
    CAPTURE(field.name);
    CAPTURE(written);
    const std::string old = '"' + field.name + "\":" + field.value;
    const OpenedSong song = opened(with(plain, old, '"' + field.name + "\":" + written));
    CHECK(field.get(song.song) == expected);
    CHECK(song.report.repairs.count() == (repaired ? 1 : 0));
}

ControlValue setting(const OpenedSong& song, const std::string& id)
{
    return song.song.instruments[0].controls.at(id);
}

} // namespace

TEST_CASE("the text that these tests change is fine as it is")
{
    const OpenedSong song = opened(plain);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(song.song.name == "Title");
    CHECK(song.song.instruments[0].isDrum);
    CHECK(onlyNote(song.song) == Note{Pitch{48}, InstrumentNumber{5}, Velocity{101}, true});
}

TEST_CASE("a number outside its range becomes the nearest allowed one, and one of the wrong kind the default")
{
    for (const NumberField& field : numberFields) {
        checkNumber(field, std::to_string(field.lowest), field.lowest, false);
        checkNumber(field, std::to_string(field.highest) + ".0", field.highest, false);
        checkNumber(field, std::to_string(field.lowest - 1), field.lowest, true);
        checkNumber(field, std::to_string(field.highest + 1), field.highest, true);
        checkNumber(field, std::to_string(field.lowest) + ".4", field.lowest, true);
        checkNumber(field, std::to_string(field.highest) + ".4", field.highest, true);
        for (const char* huge : {"1e999", "1e300", "123456789012345678901234567890"}) {
            checkNumber(field, huge, field.highest, true);
            checkNumber(field, std::string("-") + huge, field.lowest, true);
        }
        for (const char* wrong : {"\"60\"", "null", "true", "[]", "{}"})
            checkNumber(field, wrong, field.fallback, true);
    }
}

TEST_CASE("a missing field gets its default, which is a repair unless the file is older")
{
    for (const NumberField& field : numberFields) {
        CAPTURE(field.name);
        std::string text = plain;
        const std::string old = '"' + field.name + "\":" + field.value;
        text = text.find('{' + old + '}') == std::string::npos ? without(text, old) : with(text, old, "");
        const OpenedSong song = opened(text);
        CHECK(field.get(song.song) == field.fallback);
        CHECK(song.report.repairs.count() == 1);
        for (const char* newer : {"\"formatVersion\":3", "\"formatVersion\":99"})
            CHECK(opened(with(text, "\"formatVersion\":2", newer)).report.repairs.count() == 1);
    }

    JsonProblem problem{};
    const auto empty = JsonTree::read("{}", problem);
    FieldReader fields(empty->root(), {"volume"});
    CHECK(fields.bounded("volume", Volume{80}) == Volume{80});
    FileNotes older;
    older.setFileVersion(songFile.plainVersion - 1, songFile);
    older.add("The master", fields);
    CHECK(older.report.repairs.empty());
}

TEST_CASE("texts are cut to their limit, and one of the wrong kind becomes the default")
{
    struct TextField {
        std::string name;
        std::string value;
        int longest;
        std::string fallback;
        std::function<std::string(const Song&)> get;
    };
    const std::vector<TextField> textFields{
        {"title", "Title", 100, "New song", [](const Song& song) { return song.name; }},
        {"author", "Author", 100, "", [](const Song& song) { return song.author; }},
        {"comment", "Comment", 1'000, "", [](const Song& song) { return song.comment; }},
        {"name", "Bass", 40, "Instrument 1", [](const Song& song) { return song.instruments[0].name; }}};
    for (const TextField& field : textFields) {
        CAPTURE(field.name);
        const std::string start = '"' + field.name + "\":";
        const std::string old = start + '"' + field.value + '"';
        std::string longest;
        for (int count = 0; count < field.longest; ++count)
            longest += "é";

        const OpenedSong atLimit = opened(with(plain, old, start + '"' + longest + '"'));
        CHECK(field.get(atLimit.song) == longest);
        CHECK(atLimit.report.repairs.empty());
        const OpenedSong tooLong = opened(with(plain, old, start + '"' + longest + "é\""));
        CHECK(field.get(tooLong.song) == longest);
        CHECK(tooLong.report.repairs.count() == 1);
        for (const std::string& wrong : {with(plain, old, start + "5"), without(plain, old)}) {
            CHECK(field.get(opened(wrong).song) == field.fallback);
            CHECK(opened(wrong).report.repairs.count() == 1);
        }
    }
}

TEST_CASE("yes-or-no fields of the wrong kind mean no")
{
    for (const char* wrong : {"1", "\"true\"", "null"}) {
        const OpenedSong drum = opened(with(plain, "\"drum\":true", std::string("\"drum\":") + wrong));
        CHECK_FALSE(drum.song.instruments[0].isDrum);
        CHECK(drum.report.repairs.count() == 1);
        const OpenedSong glide = opened(with(plain, "\"glide\":true", std::string("\"glide\":") + wrong));
        CHECK_FALSE(onlyNote(glide.song).glide);
        CHECK(glide.report.repairs.count() == 1);
    }
}

TEST_CASE("a slot that cannot be placed is left out, and a note keeps the nearest allowed pitch")
{
    for (const auto& [old, wrong] : std::vector<std::pair<std::string, std::string>>{
             {"\"track\":2", "\"track\":0"},
             {"\"track\":2", "\"track\":5"},
             {"\"track\":2", "\"track\":\"2\""},
             {"\"step\":3", "\"step\":0"},
             {"\"step\":3", "\"step\":33"},
             {"\"step\":3", "\"step\":1e999"},
             {"\"type\":\"note\"", "\"type\":\"chord\""},
             {"\"type\":\"note\"", "\"type\":1"},
             {"\"pitch\":48", "\"pitch\":\"48\""},
             {"\"track\":2,", ""},
             {"\"step\":3,", ""},
             {"\"type\":\"note\",", ""},
             {"\"pitch\":48,", ""}}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(plain, old, wrong));
        CHECK(song.song.patterns.at(0) == Pattern{.id = patternWithNumber(0)});
        CHECK(song.report.repairs.count() == 1);
    }
    CHECK(onlyNote(opened(with(plain, "\"pitch\":48", "\"pitch\":35")).song).pitch == Pitch{36});
    CHECK(onlyNote(opened(with(plain, "\"pitch\":48", "\"pitch\":200")).song).pitch == Pitch{120});
    CHECK(onlyNote(opened(with(plain, "\"step\":3", "\"step\":3.4")).song).pitch == Pitch{48});
}

TEST_CASE("the first of two cells in one slot stays")
{
    const OpenedSong song = opened(with(plain, "\"cells\":[", R"("cells":[{"track":2,"step":3,"type":"stop"},)"));
    CHECK(song.song.patterns[0].at({1, 2}) == Slot{Stop{}});
    CHECK(song.report.repairs.count() == 1);
}

TEST_CASE("patterns and instruments without a number of their own are left out")
{
    const std::string cells = R"("cells":[{"track":1,"step":1,"type":"stop"}]})";
    const std::string tooHigh = "\"number\":" + std::to_string(mostPatterns) + ',';
    for (const std::string& number : {std::string(R"("number":0,)"), std::string(R"("number":-1,)"), tooHigh,
                                      std::string(R"("number":"4",)"), std::string()}) {
        CAPTURE(number);
        const OpenedSong song = opened(with(plain, "}]}],\"order\"", "}]},{" + number + cells + "],\"order\""));
        CHECK(song.song.patterns.size() == 1);
        CHECK(onlyNote(song.song).pitch == Pitch{48});
        CHECK(song.report.repairs.count() == 1);
    }
    for (const char* number : {R"("number":1,)", R"("number":0,)", R"("number":100,)", ""}) {
        CAPTURE(number);
        const std::string other = R"("name":"Other","drum":false,"synthVersion":1,"settings":{}})";
        const OpenedSong song = opened(with(plain, "}}],\"patterns\"", "}},{" + (number + other) + "],\"patterns\""));
        REQUIRE(song.song.instruments.size() == 1);
        CHECK(song.song.instruments[0].name == "Bass");
        CHECK(song.report.repairs.count() == 1);
    }
}

TEST_CASE("a gap in the instruments gets the starting sound")
{
    const OpenedSong song = opened(with(plain, "\"number\":1,", "\"number\":3,"));
    REQUIRE(song.song.instruments.size() == 3);
    CHECK(song.song.instruments[2].name == "Bass");
    CHECK(findProblem(song.song) == std::nullopt);
    CHECK(song.song.instruments[1] ==
          finishedSound({.name = "Instrument 2", .synthVersion = SynthVersion{9}, .controls = {}}, rulesForSynth(9)));
    CHECK(song.report.repairs.count() == 2);
}

TEST_CASE("a pattern that only the order names is empty, and that is no damage")
{
    const OpenedSong song = opened(with(plain, wholeOrder, "\"order\":[[0,null,7,null]]"));
    REQUIRE(song.song.patterns.size() == 2);
    CHECK(song.song.patterns[1] == Pattern{.id = patternWithNumber(7)});
    CHECK(song.report.repairs.empty());
}

TEST_CASE("places in the order that name no pattern are left out")
{
    const std::string tooHigh = std::to_string(mostPatterns);
    const std::string order = "\"order\":[[-1,null,null,null],[null," + tooHigh
        + ",null,null],[null,null,null,null],[],null,0,[null,0,null,null],[1e999,\"0\",null,null]]";
    const OpenedSong song = opened(with(plain, wholeOrder, order));
    CHECK(song.song.order == std::vector{Column::with(patternWithNumber(0), 1)});
    CHECK(song.report.repairs.kept() == std::vector<std::string>{"Left out: 7 positions that named no pattern"});
}

TEST_CASE("a place that is only partly right keeps what is right, and that is one repair")
{
    for (const char* place : {"[0,\"1\",null,null]", "[0,-1,null,null]", "[0,1e999,null,null]", "[0,null,null]", "[0]",
             "[0,null,null,null,5]", "[0,null,null,null,null]"}) {
        CAPTURE(place);
        const OpenedSong song = opened(with(plain, wholeOrder, "\"order\":[" + std::string(place) + "]"));
        CHECK(song.song.order == std::vector{Column::with(patternWithNumber(0))});
        CHECK(song.report.repairs.count() == 1);
    }
}

TEST_CASE("a song with another number of rows, tracks or steps is refused, and the person learns why")
{
    const auto messageFor = [](const std::string& shape) {
        const auto song = read(with(plain, "\"shape\":{\"rows\":4,\"tracksInPattern\":4,\"steps\":32}", shape));
        REQUIRE_FALSE(song.ok());
        CHECK(song.error().kind == ErrorKind::refused);
        return song.error().message;
    };
    const std::string own = " This version of " ICONSEQUENCE_PRODUCT_NAME
                            " opens songs that have 4 rows of 4 tracks with 32 steps. The file stays as it is.";
    CHECK(messageFor(R"("shape":{"rows":2,"tracksInPattern":4,"steps":32})")
        == "This song has 2 rows of 4 tracks with 32 steps." + own);
    CHECK(messageFor(R"("shape":{"rows":1,"tracksInPattern":1,"steps":64})")
        == "This song has 1 row of 1 track with 64 steps." + own);
    CHECK(messageFor(R"("shape":{"rows":4,"tracksInPattern":4,"steps":16})")
        == "This song has 4 rows of 4 tracks with 16 steps." + own);
}

TEST_CASE("without the parts that make a song, the file is damaged")
{
    for (const auto& [old, wrong] : std::vector<std::pair<std::string, std::string>>{
             {"\"formatVersion\":2,", ""},
             {"\"formatVersion\":2", "\"formatVersion\":0"},
             {"\"formatVersion\":2", "\"formatVersion\":-1e999"},
             {"\"formatVersion\":2", "\"formatVersion\":\"2\""},
             {"\"song\":", "\"songs\":"},
             {"\"patterns\":", "\"pattern\":"},
             {"\"order\":", "\"orders\":"},
             {"\"shape\":", "\"shapes\":"},
             {"\"rows\":4,", ""},
             {"\"rows\":4", "\"rows\":0"},
             {"\"tracksInPattern\":4", "\"tracksInPattern\":\"4\""},
             {"\"steps\":32", "\"steps\":1e999"},
             {wholeOrder, "\"order\":0"},
             {wholeOrder, "\"order\":[]"},
             {wholeOrder, "\"order\":[0]"},
             {wholeOrder, "\"order\":[[null,null,null,null]]"}}) {
        CAPTURE(wrong);
        const auto result = read(with(plain, old, wrong));
        REQUIRE_FALSE(result.ok());
        CHECK(result.error().kind == ErrorKind::damagedFile);
        CHECK(result.error().message == "This song file is damaged and cannot be opened.");
    }
}

TEST_CASE("without tracks, master or instruments, the song gets the defaults")
{
    for (const auto& [old, wrong] : std::vector<std::pair<std::string, std::string>>{
             {"\"master\":{\"volume\":90},", ""}, {"\"master\":{\"volume\":90}", "\"master\":90"}}) {
        const OpenedSong song = opened(with(plain, old, wrong));
        CHECK(song.song.masterVolume == Volume{100});
        CHECK(song.report.repairs.count() == 1);
    }
    const std::size_t tracks = plain.find("\"tracks\":");
    const std::size_t master = plain.find("\"master\":");
    const std::size_t instruments = plain.find("\"instruments\":");
    const std::size_t patterns = plain.find("\"patterns\":");
    for (const char* wrong : {"", "\"tracks\":{},", "\"tracks\":[],"}) {
        const OpenedSong song = opened(plain.substr(0, tracks) + wrong + plain.substr(master));
        CHECK(song.song.tracks == std::array<TrackSettings, trackCount>{});
        CHECK(song.report.repairs.count() == 1);
    }
    for (const char* wrong : {"", "\"instruments\":1,", "\"instruments\":[],"}) {
        const OpenedSong song = opened(plain.substr(0, instruments) + wrong + plain.substr(patterns));
        REQUIRE(song.song.instruments.size() == 1);
        CHECK(song.song.instruments[0].name == "Instrument 1");
        CHECK(song.song.instruments[0].synthVersion == SynthVersion{9});
        CHECK(song.report.repairs.count() == 1);
    }
}

TEST_CASE("missing tracks get the default, and extra ones are left out")
{
    constexpr Volume usual = TrackSettings{}.volume;
    constexpr int last = 10 + trackCount; // The volume of the last track.
    const OpenedSong fewer = opened(with(plain, "," + trackWith(last), ""));
    CHECK(fewer.song.tracks[trackCount - 2].volume == Volume{last - 1});
    CHECK(fewer.song.tracks[trackCount - 1].volume == usual);
    CHECK(fewer.report.repairs.count() == 1);
    const OpenedSong more = opened(with(plain, trackWith(last), trackWith(last) + "," + trackWith(last + 1)));
    CHECK(more.song.tracks[trackCount - 1].volume == Volume{last});
    CHECK(more.report.repairs.count() == 1);
    const OpenedSong wrong = opened(with(plain, trackWith(13), "13"));
    CHECK(wrong.song.tracks[2].volume == usual);
    CHECK(wrong.song.tracks[3].volume == Volume{14});
    CHECK(wrong.report.repairs.count() == 1);
}

TEST_CASE("mute and solo of every track come back, and anything but true or false means no")
{
    for (int track = 0; track < trackCount; ++track)
        for (const bool mute : {false, true})
            for (const bool solo : {false, true}) {
                Song song = opened(plain).song;
                TrackSettings& settings = song.tracks[static_cast<std::size_t>(track)];
                settings.mute = mute;
                settings.solo = solo;
                const auto saved = songToText(song, rulesForSynth(9));
                REQUIRE(saved.ok());
                const OpenedSong again = opened(saved.value());
                CHECK(again.song == song);
                CHECK_FALSE(again.report.newer);
                CHECK(again.report.repairs.empty());
            }

    for (const char* wrong : {R"({"volume":13,"mute":1,"solo":true})", R"({"volume":13,"solo":true})"}) {
        const OpenedSong song = opened(with(plain, trackWith(13), wrong));
        CHECK(song.song.tracks[2] == TrackSettings{.volume = Volume{13}, .mute = false, .solo = true});
        CHECK(song.report.repairs.count() == 1);
    }
}

TEST_CASE("of a name that appears twice, the first one counts")
{
    const OpenedSong tempo = opened(with(plain, "\"tempo\":133", "\"tempo\":133,\"tempo\":50"));
    CHECK(tempo.song.tempo == Tempo{133});
    CHECK(tempo.report.repairs.count() == 1);
    const OpenedSong cutoff = opened(with(plain, "\"cutoff\":500.0", "\"cutoff\":500.0,\"cutoff\":600.0"));
    CHECK(setting(cutoff, "cutoff") == ControlValue(500.0));
    CHECK(cutoff.report.repairs.count() == 1);
    const OpenedSong unknown = opened(with(plain, "\"cutoff\":500.0", R"("later":{"a":1,"a":2},"later":3)"));
    CHECK(setting(unknown, "later") == ControlValue(UnknownValue{R"({"a":1,"a":2})"}));
    CHECK(unknown.report.repairs.count() == 1);
}

TEST_CASE("an unknown field is a repair in our own version, and newer in a newer file")
{
    const std::string text = with(plain, "\"order\":", R"("later":{"a":1},"order":)");
    const OpenedSong same = opened(text);
    CHECK(same.report.repairs.count() == 1);
    CHECK(same.report.losesParts);
    CHECK_FALSE(same.report.newer);
    const OpenedSong newer = opened(with(text, "\"formatVersion\":2", "\"formatVersion\":99"));
    CHECK(newer.report.repairs.empty());
    CHECK(newer.report.losesParts);
    CHECK(newer.report.newer);
    CHECK(newer.report.newerParts.kept() == std::vector<std::string>{"The file: later"});
}

TEST_CASE("something new in every note is one line for the pattern")
{
    std::string text = with(plain, "\"glide\":true}", R"("glide":true,"chance":5},{"track":1,"step":1,"type":"stop","chance":5})");
    text = with(text, "\"formatVersion\":2", "\"formatVersion\":99");
    const OpenedSong song = opened(text);
    CHECK(song.report.newerParts.kept() == std::vector<std::string>{"Pattern 00: chance"});
    CHECK(song.report.losesParts);
    CHECK(song.report.repairs.empty());
}

TEST_CASE("settings are moved into range, or get the value for a missing one")
{
    const auto check = [](const std::string& old, const std::string& wrong, const std::string& id,
                          const ControlValue& expected) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(plain, old, wrong));
        CHECK(setting(song, id) == expected);
        CHECK(song.report.repairs.count() == 1);
        CHECK_FALSE(song.report.newer);
    };
    check("500.0", "19", "cutoff", 20.0);
    check("500.0", "1e999", "cutoff", 18'000.0);
    check("500.0", "\"500\"", "cutoff", 18'000.0);
    check("500.0", "[500]", "cutoff", 18'000.0);
    check("500.0", "null", "cutoff", 18'000.0);
    check("\"tune\":4", "\"tune\":4.5", "tune", 5.0);
    check("\"tune\":4", "\"tune\":-99", "tune", -36.0);
    check("\"saw\"", "3", "waveform", "pulse");
    check("\"saw\"", "true", "waveform", "pulse");

    const OpenedSong missing = opened(with(plain, "\"cutoff\":500.0,", ""));
    CHECK(setting(missing, "cutoff") == ControlValue(18'000.0));
    CHECK(missing.report.repairs.empty());
}

TEST_CASE("a control that a file lacks sounds as it did before the control existed")
{
    SoundRules rules = test::synthRules();
    rules.settings.push_back(
        {.id = "drive", .lowest = 0, .highest = 100, .startingValue = 50.0, .whenMissing = 0.0});
    const auto old = songFromText(plain, rules);
    REQUIRE(old.ok());
    CHECK(old.value().song.instruments[0].controls.at("drive") == ControlValue(0.0));
    CHECK(finishedSong(makeNewSong(), rules).instruments[0].controls.at("drive") == ControlValue(50.0));
}

TEST_CASE("everything a newer synth wrote is reported, kept and written back")
{
    const std::string settings = R"("cutoff":500.0,"later_steps":[ 1, 2.50, null ],"later_level":1e999)";
    std::string text = with(plain, "\"cutoff\":500.0", settings);
    text = with(text, "\"saw\"", "\"painted\"");
    text = with(text, "\"synthVersion\":7", "\"synthVersion\":10");
    const OpenedSong song = opened(text);
    CHECK(song.report.newer);
    CHECK(song.report.keepOriginal());
    CHECK_FALSE(song.report.losesParts);
    CHECK(song.report.repairs.empty());
    CHECK(song.report.newerParts.kept() ==
          std::vector<std::string>{"Instrument 1: later_steps, later_level, waveform, synthVersion"});

    const auto saved = songToText(song.song, rulesForSynth(9));
    REQUIRE(saved.ok());
    const OpenedSong again = opened(saved.value());
    CHECK(again.song == song.song);
    CHECK(setting(again, "later_steps") == ControlValue(UnknownValue{"[1,2.50,null]"}));
    CHECK(setting(again, "later_level") == ControlValue(UnknownValue{"1e999"}));
    CHECK(setting(again, "waveform") == ControlValue("painted"));
    CHECK(again.song.instruments[0].synthVersion == SynthVersion{10});
}

TEST_CASE("a newer file opens when it says that this app can read it")
{
    const std::string newer = with(plain, "\"formatVersion\":2", "\"formatVersion\":99");
    CHECK(opened(newer).report.newer);
    for (const std::string& text : {with(newer, "\"oldestReader\":2", "\"oldestReader\":99"),
                                    with(newer, "\"oldestReader\":2,", ""),
                                    with(newer, "\"oldestReader\":2", "\"oldestReader\":1e999")}) {
        const auto refused = read(text);
        REQUIRE_FALSE(refused.ok());
        CHECK(refused.error().kind == ErrorKind::newerVersion);
        CHECK(refused.error().message == "This song needs a newer version of " ICONSEQUENCE_PRODUCT_NAME ".");
    }
    CHECK(opened(with(plain, "\"formatVersion\":2", "\"formatVersion\":1e999")).report.newer);
    CHECK(opened(with(plain, "\"oldestReader\":2", "\"oldestReader\":5")).report.repairs.count() == 1);
}

TEST_CASE("a file that is not ours is refused before anything else is looked at")
{
    for (const char* text : {"{}", "[]", "5", "{\"format\":1}", "{\"format\":\"pattern-sound\",\"sound\":{}}"}) {
        const auto refused = read(text);
        REQUIRE_FALSE(refused.ok());
        CHECK(refused.error().kind == ErrorKind::notASongFile);
        CHECK(refused.error().message == "This is not a " ICONSEQUENCE_PRODUCT_NAME " song.");
    }
    CHECK(soundFromText(plain, test::synthRules()).error().message == "This is not a " ICONSEQUENCE_PRODUCT_NAME " sound.");
}

TEST_CASE("the person is told what happened")
{
    CHECK(openingMessage(opened(plain).report, songFile).empty());
    const std::string repaired = with(plain, "\"tempo\":133", "\"tempo\":500");
    CHECK(openingMessage(opened(repaired).report, songFile) == "Some of this song was damaged and has been repaired.");
    CHECK(opened(repaired).report.repairs.kept() == std::vector<std::string>{"The song: tempo"});
    CHECK(openingMessage(opened(with(plain, "\"saw\"", "\"painted\"")).report, songFile) ==
          "This song was made with a newer version. Some of it will be missing or sound different.");
}

TEST_CASE("the person hears which sounds of a song sound a little different now, and its file stays as it is")
{
    SoundRules rules = rulesForSynth(9);
    rules.soundsDifferentNow = [](const Instrument& sound, const Song& song, int number) {
        CHECK(song.instruments.size() == 1);
        CHECK(number == (sound.name == "Bass" ? 1 : 0));
        return sound.name != "Lead";
    };
    rules.bringSongUpToDate = [](Song song) {
        song.instruments[0].name = "Brought up to date";
        return song;
    };
    const std::string saved = R"("drum":false,"synthVersion":7,"settings":{"cutoff":500.0,"tune":4,"waveform":"saw"}})";
    const std::string text = with(plain, "\"patterns\":", R"("savedSounds":[{"name":"Lead",)" + saved + R"(,{"name":"Pad",)"
                                                              + saved + "],\"patterns\":");
    const auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    const ReadReport& report = song.value().report;
    CHECK(song.value().song.instruments[0].name == "Brought up to date");
    CHECK(report.differentSounds.kept() == std::vector<std::string>{"Instrument 1: Bass", "Saved sound \"Pad\""});
    CHECK(report.keepOriginalSong());
    CHECK(openingMessage(report, songFile) == "Roll and the arpeggiator have changed. "
                                              "So some sounds may be a little different.");
    CHECK(opened(plain).report.differentSounds.empty());
    CHECK_FALSE(opened(plain).report.keepOriginalSong());
}

TEST_CASE("the person hears that the sound in a file of its own sounds a little different now, and may still save it")
{
    SoundRules rules = rulesForSynth(9);
    const auto text = soundToText({.name = "Bass", .controls = {{"cutoff", 500.0}}}, rules);
    REQUIRE(text.ok());
    CHECK(soundFromText(text.value(), rules).value().report.differentSounds.empty());

    rules.soundsDifferentNow = [](const Instrument& sound, const Song& song, int number) {
        CHECK(song.instruments.empty());
        CHECK(number == 0);
        return sound.controls.at("cutoff") == ControlValue(500.0);
    };
    rules.bringSoundUpToDate = [](Instrument sound) {
        sound.controls["cutoff"] = 600.0;
        return sound;
    };
    const auto sound = soundFromText(text.value(), rules);
    REQUIRE(sound.ok());
    const ReadReport& report = sound.value().report;
    CHECK(report.differentSounds.kept() == std::vector<std::string>{"Bass"});
    CHECK_FALSE(report.keepOriginal());
    CHECK(openingMessage(report, soundFile) == "Roll and the arpeggiator have changed. "
                                               "So this sound may be a little different.");
    CHECK(reportOnceSaved(sound.value().sound, rules).differentSounds.empty());
}
