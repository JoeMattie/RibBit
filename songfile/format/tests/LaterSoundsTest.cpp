#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;
using test::laterFile;
using test::with;

// Four oscillators and drawn waves are only planned, and so are their names here. Songs that have them must survive in
// this version, which will be out there by then.

namespace {

const SoundRules& rules = test::synthRules();
const std::string newerParts = "Instrument 1: drawn_wave, oscillators, waveform, synthVersion";

/// The text of the file as this version writes it: with its own version number and name. When asked, after a change to
/// a setting that it knows.
std::string writtenByUs(const std::string& laterText, bool isChanged = false)
{
    const bool isSong = laterText.find("\"formatVersion\": 4") != std::string::npos;
    const std::string text = isSong ? with(laterText, "\"formatVersion\": 4", "\"formatVersion\": 2")
                                    : with(laterText, "\"formatVersion\": 3", "\"formatVersion\": 1");
    return test::withoutAppVersion(isChanged ? with(text, "\"cutoff\": 4321.5", "\"cutoff\": 987.5") : text);
}

OpenedSong openedSong(const std::string& text)
{
    auto opened = songFromText(text, rules);
    REQUIRE(opened.ok());
    return std::move(opened).value();
}

OpenedSound openedSound(const std::string& text)
{
    auto opened = soundFromText(text, rules);
    REQUIRE(opened.ok());
    return std::move(opened).value();
}

UnknownValue pointsOf(const std::string& point)
{
    std::string list = "[" + point;
    for (int count = 1; count < 1'024; ++count)
        list += "," + point;
    return {list + "]"};
}

/// Four drawn waves, in which every point is this one. The three new oscillators have all the settings that a sound has
/// today.
Instrument soundWithPoint(const std::string& point)
{
    Instrument sound = openedSound(test::versionOneFile("Sample.bit")).sound;
    const std::string points = pointsOf(point).json;
    std::string oscillator = "{\"drawn_wave\":" + points;
    for (const auto& [id, value] : sound.controls) {
        const auto* choice = std::get_if<std::string>(&value);
        oscillator += ",\"" + id + "\":" + (choice ? '"' + *choice + '"' : std::string("-1234.5"));
    }
    oscillator += "}";
    sound.controls["waveform"] = "drawn";
    sound.controls["drawn_wave"] = UnknownValue{points};
    sound.controls["oscillators"] = UnknownValue{"[" + oscillator + "," + oscillator + "," + oscillator + "]"};
    return sound;
}

/// Whether there is room for one more unknown setting of this size. An instrument, a saved sound of a song and a sound
/// in a file of its own must have the same room.
bool hasRoomFor(Instrument sound, std::size_t bytes)
{
    sound.controls["x"] = test::unknownSettingOf(bytes);
    const bool fits = soundToText(sound, rules).ok();
    Song song = makeNewSong();
    song.savedSounds = {sound};
    CHECK(checkSongFits(song, rules).ok() == fits);
    song.savedSounds.clear();
    song.instruments[0] = sound;
    CHECK(checkSongFits(song, rules).ok() == fits);
    return fits;
}

} // namespace

TEST_CASE("a song from a later version, with four oscillators and drawn waves: it opens, says so, and loses nothing")
{
    const std::string text = laterFile("FourOscillators.rib");
    const OpenedSong opened = openedSong(text);
    CHECK(opened.report.newer);
    CHECK(opened.report.keepOriginal());
    CHECK_FALSE(opened.report.losesParts);
    CHECK(opened.report.repairs.empty());
    CHECK(opened.report.newerParts.kept() == std::vector{newerParts});
    CHECK(openingMessage(opened.report, songFile) ==
          "This song was made with a newer version. Some of it will be missing or sound different.");

    const auto written = songToText(opened.song, rules);
    REQUIRE(written.ok());
    CHECK(test::withoutAppVersion(written.value()) == writtenByUs(text));

    Editor editor(opened.song);
    REQUIRE(editor.apply(setInstrumentControl(InstrumentNumber{1}, "cutoff", 987.5)).ok());
    const auto changed = songToText(editor.song(), rules);
    REQUIRE(changed.ok());
    CHECK(test::withoutAppVersion(changed.value()) == writtenByUs(text, true));
}

TEST_CASE("a sound from a later version, with four oscillators and drawn waves: it opens, says so, and loses nothing")
{
    const std::string text = laterFile("FourOscillators.bit");
    OpenedSound opened = openedSound(text);
    CHECK(opened.report.newer);
    CHECK(opened.report.keepOriginal());
    CHECK_FALSE(opened.report.losesParts);
    CHECK(opened.report.repairs.empty());
    CHECK(openingMessage(opened.report, soundFile) ==
          "This sound was made with a newer version. Some of it will be missing or sound different.");

    const auto written = soundToText(opened.sound, rules);
    REQUIRE(written.ok());
    CHECK(test::withoutAppVersion(written.value()) == writtenByUs(text));

    opened.sound.controls["cutoff"] = 987.5;
    const auto changed = soundToText(opened.sound, rules);
    REQUIRE(changed.ok());
    CHECK(test::withoutAppVersion(changed.value()) == writtenByUs(text, true));

    // In a song, it is the same sound.
    const Song song = openedSong(laterFile("FourOscillators.rib")).song;
    CHECK(song.instruments[0].controls == openedSound(text).sound.controls);
}

TEST_CASE("four drawn waves of 1,024 points leave room for other settings, however many digits a point has")
{
    const Instrument sample = openedSound(laterFile("FourOscillators.bit")).sound;
    CHECK(hasRoomFor(sample, 170'937));
    CHECK_FALSE(hasRoomFor(sample, 170'938));

    const Instrument tenCharacters = soundWithPoint("-0.1234567");
    CHECK(hasRoomFor(tenCharacters, 156'526));
    CHECK_FALSE(hasRoomFor(tenCharacters, 156'527));

    // No number needs more characters than this one.
    const Instrument longest = soundWithPoint("-1.2345678901234567e-100");
    CHECK(hasRoomFor(longest, 99'182));
    CHECK_FALSE(hasRoomFor(longest, 99'183));
}
