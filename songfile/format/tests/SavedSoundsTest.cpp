#include "core/edit/Editor.h"
#include "core/edit/SavedSoundCommands.h"
#include "core/edit/SongCommands.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();

OpenedSong opened(std::string_view text)
{
    auto result = songFromText(text, rules);
    REQUIRE(result.ok());
    return std::move(result).value();
}

std::string textOf(const Song& song)
{
    const auto text = songToText(song, rules);
    REQUIRE(text.ok());
    return text.value();
}

/// The sample song with these entries in its list of saved sounds.
std::string sampleWith(const std::string& entries)
{
    const std::string patterns = "\"patterns\": [";
    return with(test::sampleSong(), patterns, "\"savedSounds\": [" + entries + "], " + patterns);
}

std::string entry(const std::string& name, const std::string& settings = "")
{
    return "{\"name\":" + name + R"(,"drum":false,"synthVersion":1,"settings":{)" + settings + "}}";
}

std::vector<std::string> namesIn(const Song& song)
{
    std::vector<std::string> names;
    for (const Instrument& sound : song.savedSounds)
        names.push_back(sound.name);
    return names;
}

} // namespace

TEST_CASE("a song without saved sounds has no field for them, and its text is the same as before there was one")
{
    const std::string sample = test::sampleSong();
    for (const std::string& text : {sample, sampleWith("")}) {
        const OpenedSong song = opened(text);
        CHECK(song.song.savedSounds.empty());
        CHECK_FALSE(song.report.keepOriginal());
        CHECK(withoutAppVersion(textOf(song.song)) == withoutAppVersion(sample));
    }
}

TEST_CASE("a saved sound is read and written as it stands in a sound file")
{
    const std::string text = test::songWithSavedSound();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    REQUIRE(song.song.savedSounds.size() == 1);
    CHECK(song.song.savedSounds[0] == soundFromText(test::versionOneFile("Sample.bit"), rules).value().sound);
    CHECK(withoutAppVersion(textOf(song.song)) == withoutAppVersion(text));

    Song others = song.song;
    others.savedSounds.clear();
    CHECK(others == opened(test::sampleSong()).song);
}

TEST_CASE("what a newer app wrote into a saved sound is reported, kept and written back")
{
    const std::string text = with(sampleWith(entry("\"Pad\"", R"("later_steps":[1, 2.50],"waveform":"painted")")),
                            "\"synthVersion\":1", "\"synthVersion\":2");
    const OpenedSong song = opened(text);
    CHECK(song.report.newer);
    CHECK_FALSE(song.report.losesParts);
    CHECK(song.report.repairs.empty());
    CHECK(song.report.newerParts.kept() ==
          std::vector<std::string>{"Saved sound \"Pad\": later_steps, waveform, synthVersion"});

    const Song again = opened(textOf(song.song)).song;
    CHECK(again == song.song);
    REQUIRE(again.savedSounds.size() == 1);
    CHECK(again.savedSounds[0].controls.at("later_steps") == ControlValue(UnknownValue{"[1,2.50]"}));
    CHECK(again.savedSounds[0].controls.at("waveform") == ControlValue("painted"));
    CHECK(again.savedSounds[0].synthVersion == SynthVersion{2});
}

TEST_CASE("a saved sound that cannot be read is left out, and the others stay")
{
    const std::string nameless = R"({"drum":false,"synthVersion":1,"settings":{}})";
    const std::vector<std::string> wrongOnes{nameless, entry("5"), entry("null"), "7", "[]", entry("\"Bass\"")};
    const std::string first = entry("\"Bass\"", R"("tune":7)") + ",";
    const std::string last = "," + entry("\"bass\"");
    for (const std::string& wrong : wrongOnes) {
        CAPTURE(wrong);
        const OpenedSong song = opened(sampleWith(first + wrong + last));
        CHECK(namesIn(song.song) == std::vector<std::string>{"Bass", "bass"});
        CHECK(song.song.savedSounds[0].controls.at("tune") == ControlValue(7.0));
        CHECK(song.report.repairs.kept() ==
              std::vector<std::string>{"Left out: 1 saved sound without a name of its own"});
        CHECK_FALSE(song.report.newer);
    }

    const std::string longest(longestInstrumentName, 'a');
    const OpenedSong cut = opened(sampleWith(entry('"' + longest + "b\"") + "," + entry('"' + longest + "c\"")));
    CHECK(namesIn(cut.song) == std::vector{longest});
    CHECK(cut.report.repairs.count() == 2);
}

TEST_CASE("wrong values in a saved sound are repaired as in an instrument, and so is a list that is none")
{
    const std::string plain = sampleWith(entry("\"Bass\"", R"("cutoff":500.0)"));
    CHECK(opened(plain).report.repairs.empty());
    for (const auto& [old, wrong, repair] : std::vector<std::array<std::string, 3>>{
             {"\"drum\":false", "\"drum\":1", "drum"},
             {"\"drum\":false,", "", "drum missing"},
             {"\"synthVersion\":1", "\"synthVersion\":0", "synthVersion"},
             {"\"cutoff\":500.0", "\"cutoff\":1", "cutoff"},
             {"\"cutoff\":500.0", "\"cutoff\":500.0,\"cutoff\":600.0", "cutoff"},
             {"\"drum\":false", "\"drum\":false,\"number\":1", "number not known, and left out"}}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(plain, old, wrong));
        CHECK(namesIn(song.song) == std::vector<std::string>{"Bass"});
        CHECK(song.report.repairs.kept() == std::vector{"Saved sound \"Bass\": " + repair});
    }
    for (const char* wrong : {"\"savedSounds\": 5", "\"savedSounds\": null", "\"savedSounds\": {\"name\": \"Bass\"}"}) {
        const OpenedSong song = opened(with(sampleWith(""), "\"savedSounds\": []", wrong));
        CHECK(song.song.savedSounds.empty());
        CHECK(song.report.repairs.kept() == std::vector<std::string>{"The file: savedSounds"});
    }
}

TEST_CASE("a song keeps the first 200 saved sounds of a file")
{
    std::string entries;
    for (int count = 0; count < mostSavedSounds; ++count)
        entries += (count > 0 ? "," : "") + entry("\"Sound " + std::to_string(count) + '"');
    const OpenedSong all = opened(sampleWith(entries));
    CHECK(all.song.savedSounds.size() == mostSavedSounds);
    CHECK(all.report.repairs.empty());

    const OpenedSong more = opened(sampleWith(entries + "," + entry("\"One more\"") + ",null"));
    CHECK(more.song == all.song);
    CHECK(more.report.repairs.kept() == std::vector<std::string>{"Left out: 2 saved sounds after the first 200"});

    // Those that are left out because of their name do not count.
    const OpenedSong repaired = opened(sampleWith("null," + entry("5") + "," + entries));
    CHECK(repaired.song == all.song);
    CHECK(repaired.report.repairs.kept() ==
          std::vector<std::string>{"Left out: 2 saved sounds without a name of their own"});
}

TEST_CASE("a saved sound has the limits of an instrument")
{
    Song song = makeNewSong();
    song.savedSounds = {{.name = "Pad", .controls = {{"x", test::unknownSettingOf(mostUnknownBytes)}}}};
    CHECK(opened(textOf(song)).song == finishedSong(song, rules));
    song.savedSounds[0].controls["x"] = test::unknownSettingOf(mostUnknownBytes + 1);
    CHECK(songToText(song, rules).error().message == "This song is too big to save.");
    song.savedSounds[0].controls["x"] = UnknownValue{"[1,"};
    CHECK(songToText(song, rules).error().message == "A setting of the sound \"Pad\" is damaged and cannot be saved.");

    // The value of a setting starts at level 5.
    const auto withSetting = [](const std::string& value) { return sampleWith(entry("\"Pad\"", "\"x\":" + value)); };
    CHECK(songFromText(withSetting(test::nestedLists(deepestLevel - 4)), rules).ok());
    const std::string tooLong = '"' + std::string(mostUnknownBytes, 'a') + '"';
    for (const std::string& value : {test::nestedLists(deepestLevel - 3), tooLong})
        CHECK(songFromText(withSetting(value), rules).error().message == "This song is too big to open.");
}

TEST_CASE("two saved sounds whose names would be the same in the file are not written")
{
    Song song = makeNewSong();
    song.savedSounds = {{.name = "a\xfe", .controls = {}}, {.name = "a\xff", .controls = {}}};
    CHECK(songToText(song, rules).error().message == "Two saved sounds of a song have the same name.");
    song.savedSounds[1].name = "b\xff";
    CHECK(namesIn(opened(textOf(song)).song) == std::vector<std::string>{"a\xef\xbf\xbd", "b\xef\xbf\xbd"});
}

TEST_CASE("saved sounds stay with their song through edits, undo, redo and the opening of another song")
{
    const Song song = opened(test::songWithSavedSound()).song;
    Editor editor(song);
    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    CHECK(editor.song().savedSounds == song.savedSounds);
    CHECK(editor.undo().has_value());
    CHECK(editor.song() == song);
    CHECK(editor.redo().has_value());
    CHECK(editor.song().savedSounds == song.savedSounds);

    REQUIRE(editor.open(makeNewSong()).ok());
    CHECK(editor.song().savedSounds.empty());
    REQUIRE(editor.open(song).ok());
    CHECK(editor.song().savedSounds == song.savedSounds);
}

TEST_CASE("a sound that somebody saves into a song is in its file, and once it is gone, the file is as before")
{
    Editor editor(opened(test::sampleSong()).song);
    const std::string before = textOf(editor.song());
    const std::string name = editor.song().instruments[0].name; // So that the instrument does not change.
    REQUIRE(editor.apply(saveSound(InstrumentNumber{1}, name)).ok());
    const std::string withSound = textOf(editor.song());
    CHECK(withSound != before);
    const OpenedSong again = opened(withSound);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == editor.song());

    REQUIRE(editor.apply(removeSavedSound(name)).ok());
    CHECK(textOf(editor.song()) == before);
    CHECK(editor.undo().has_value());
    CHECK(textOf(editor.song()) == withSound);
    CHECK(editor.undo().has_value());
    CHECK(textOf(editor.song()) == before);
}

TEST_CASE("saving over one of two names that differ only in capital letters leaves the other in the file")
{
    Editor editor(opened(sampleWith(entry("\"Bass\"", R"("tune":7)") + "," + entry("\"bass\""))).song);
    const Instrument other = editor.song().savedSounds[0];
    REQUIRE(editor.apply(saveSoundOver("bass", InstrumentNumber{1}, "bass")).ok());
    const Song again = opened(textOf(editor.song())).song;
    CHECK(namesIn(again) == std::vector<std::string>{"Bass", "bass"});
    CHECK(again.savedSounds[0] == other);
    CHECK(again == editor.song());
}
