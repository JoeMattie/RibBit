// The arpeggiator in the files: the settings of a sound, and the notes that have a chord of their own.

#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();
const ControlValues ofNewSound{{"arpeggio", "off"}, {"arpeggio_1", 0.0}, {"arpeggio_2", "off"}, {"arpeggio_3", "off"},
                               {"arpeggio_4", "off"}, {"arpeggio_5", "off"}, {"arpeggio_speed", "1_per_step"}};
constexpr SlotPosition place{0, 4};

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string version(int number)
{
    return "\"formatVersion\": " + std::to_string(number) + ',';
}

OpenedSound opened(const std::string& text, const SoundRules& known = rules)
{
    auto sound = soundFromText(text, known);
    REQUIRE(sound.ok());
    return std::move(sound).value();
}

OpenedSong openedSong(const std::string& text, const SoundRules& known = rules)
{
    auto song = songFromText(text, known);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOf(const ControlValues& settings)
{
    return soundToText({.name = "Test", .controls = settings}, rules).value();
}

/// A sound file with these lines among its settings, whatever they are.
OpenedSound openedWith(const std::string& lines)
{
    return opened(with(textOf({}), "\"waveform\": \"square\"", lines + ", \"waveform\": \"square\""));
}

ControlValues arpeggiatorOf(const Instrument& sound)
{
    ControlValues own;
    for (const auto& [id, value] : sound.controls)
        if (id.starts_with("arpeggio"))
            own.emplace(id, value);
    return own;
}

ControlValue speedIn(const Song& song)
{
    return song.instruments.front().controls.at("arpeggio_speed");
}

ArpPitches arpOf(const std::vector<std::optional<int>>& pitches)
{
    ArpPitches arp;
    for (std::size_t index = 0; index < pitches.size(); ++index)
        arp.set(index, pitches[index]);
    return arp;
}

Song songWithNote(const std::optional<ArpPitches>& arp)
{
    Song song = songWithFourPatterns();
    song.masterEffects = {}; // The EQ of a new song has a version of its own.
    song.patterns.front().at(place) = Note{.pitch = Pitch{67}, .velocity = Velocity{90}, .arp = arp};
    return song;
}

Note noteIn(const Song& song)
{
    const Note* note = std::get_if<Note>(&song.patterns.front().at(place));
    REQUIRE(note);
    return *note;
}

/// A song whose only note has this in the place of its chord.
OpenedSong openedWithChord(const std::string& chord)
{
    const std::string text = songToText(songWithNote({}), rules).value();
    return openedSong(with(text, "\"velocity\": 90,", "\"velocity\": 90, \"arpeggio\": " + chord + ','));
}

} // namespace

TEST_CASE("the sample files with an arpeggiator open with every value, and are written back as they are")
{
    const ControlValues wanted{{"arpeggio", "on"}, {"arpeggio_1", "off"}, {"arpeggio_2", -11.0}, {"arpeggio_3", 24.0},
                               {"arpeggio_4", 3.0}, {"arpeggio_5", "off"}, {"arpeggio_speed", "all_at_once"}};
    const std::string soundText = test::fileWithArpeggiator("Sample.bit");
    const OpenedSound sound = opened(soundText);
    CHECK_FALSE(sound.report.keepOriginal());
    CHECK(arpeggiatorOf(sound.sound) == wanted);
    CHECK(withoutAppVersion(soundToText(sound.sound, rules).value()) == withoutAppVersion(soundText));

    const std::string songText = test::fileWithArpeggiator("Sample.rib");
    const OpenedSong song = openedSong(songText);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(arpeggiatorOf(song.song.instruments[0]) == wanted);
    ControlValues playedByArpNote = ofNewSound; // The file has none of its settings.
    playedByArpNote["arpeggio_speed"] = "4_per_step";
    CHECK(arpeggiatorOf(song.song.instruments[1]) == playedByArpNote);
    const auto noteAt = [&](int track, int step) {
        return std::get<Note>(song.song.patterns.front().at({track - 1, step - 1}));
    };
    CHECK(noteAt(1, 1).arp == arpOf({0, 4, 7}));
    CHECK(noteAt(1, 5).arp == arpOf({{}, {}, {}, {}, {}}));
    CHECK(noteAt(1, 7).arp == std::nullopt);
    CHECK(noteAt(4, 32).arp == arpOf({{}, {}, {}, {}, -84}));
    CHECK(withoutAppVersion(songToText(song.song, rules).value()) == withoutAppVersion(songText));
}

TEST_CASE("a file has all settings of the arpeggiator as soon as one is not as in a new sound, or none of them")
{
    CHECK_FALSE(has(textOf({}), "arpeggio"));
    CHECK_FALSE(has(textOf(ofNewSound), "arpeggio"));
    CHECK(has(textOf(ofNewSound), version(1)));
    CHECK(arpeggiatorOf(opened(textOf(ofNewSound)).sound) == ofNewSound);

    const std::map<std::string, std::string> lines{
        {"arpeggio", "\"arpeggio\": \"off\""},     {"arpeggio_1", "\"arpeggio_1\": 0"},
        {"arpeggio_2", "\"arpeggio_2\": \"off\""}, {"arpeggio_3", "\"arpeggio_3\": \"off\""},
        {"arpeggio_4", "\"arpeggio_4\": \"off\""}, {"arpeggio_5", "\"arpeggio_5\": \"off\""},
        {"arpeggio_speed", "\"arpeggio_speed\": \"1_per_step\""}};
    for (const auto& [id, value] :
        ControlValues{{"arpeggio", "on"}, {"arpeggio_1", "off"}, {"arpeggio_2", 3.0}, {"arpeggio_3", -24.0},
            {"arpeggio_4", 24.0}, {"arpeggio_5", 0.0}, {"arpeggio_speed", "all_at_once"}}) {
        CAPTURE(id);
        const Instrument sound = finishedSound({.name = "Test", .controls = {{id, value}}}, rules);
        const std::string text = soundToText(sound, rules).value();
        CHECK(has(text, version(soundFile.arpeggiatorVersion)));
        CHECK(has(text, "\"oldestReader\": 1,"));
        for (const auto& [other, line] : lines)
            CHECK(has(text, line) == (other != id));
        CHECK(has(text, '"' + id + '"'));
        const OpenedSound back = opened(text);
        CHECK(back.sound == sound);
        CHECK_FALSE(back.report.keepOriginal());

        Song song = test::songWithoutMasterEffects();
        song.savedSounds = {sound};
        const std::string songText = songToText(song, rules).value();
        CHECK(has(songText, version(songFile.arpeggiatorVersion)));
        CHECK(has(songText, "\"oldestReader\": 2,"));
        CHECK(openedSong(songText).song.savedSounds.front() == sound);
    }
}

TEST_CASE("an arp note comes back as one, also with a single pitch or with none, and never becomes an ordinary note")
{
    for (const ArpPitches& arp :
        {arpOf({0, 4, 7}), arpOf({0}), arpOf({{}, {}, 5}), arpOf({}), arpOf({-84, 84, {}, 12, 0})}) {
        const Song song = finishedSong(songWithNote(arp), rules);
        const std::string text = songToText(song, rules).value();
        CHECK(has(text, version(songFile.arpeggiatorVersion)));
        CHECK(has(text, "\"oldestReader\": 2,"));
        const OpenedSong back = openedSong(text);
        CHECK_FALSE(back.report.keepOriginal());
        CHECK(back.song == song);
        CHECK(noteIn(back.song).arp == arp);
    }
    const std::string plain = songToText(songWithNote({}), rules).value();
    CHECK(has(plain, version(songFile.plainVersion)));
    CHECK_FALSE(has(plain, "arpeggio"));
    CHECK_FALSE(noteIn(openedSong(plain).song).arp);
}

TEST_CASE("the newest thing in a song decides about its version, wherever the arp note is")
{
    Song song = openedSong(test::songWithTrackLock()).song;
    song.patterns.front().at(place) = Note{.arp = arpOf({0, 3})};
    song.patterns.front().automation[{0, 4}].changes = {{"track.1.volume", 50.0}};
    CHECK(has(songToText(finishedSong(song, rules), rules).value(), version(songFile.arpeggiatorVersion)));
}

TEST_CASE("beside a drawn wave and effects, the arpeggiator still decides about the version, and all of them come back")
{
    Instrument sound = opened(test::fileWithDrawnWaves("Sample.bit")).sound;
    CHECK(has(soundToText(sound, rules).value(), version(5)));
    sound.controls["arpeggio"] = "on";
    const std::string soundText = soundToText(sound, rules).value();
    CHECK(has(soundText, version(6)));
    CHECK(opened(soundText).sound == sound);

    Song song = openedSong(test::songWithEffects()).song;
    CHECK(has(songToText(song, rules).value(), version(9)));
    SUBCASE("in a sound")
    {
        song.instruments[0] = sound;
    }
    SUBCASE("in a note")
    {
        song.instruments[0] = opened(test::fileWithDrawnWaves("Sample.bit")).sound;
        song.patterns.front().at(place) = Note{.arp = arpOf({0, 3})};
    }
    song = finishedSong(std::move(song), rules);
    const std::string text = songToText(song, rules).value();
    CHECK(has(text, version(10)));
    const OpenedSong back = openedSong(text);
    CHECK_FALSE(back.report.keepOriginal());
    CHECK(back.song == song);
}

TEST_CASE("a chord that is damaged keeps what is right in it, and the file is repaired")
{
    using Chord = std::optional<ArpPitches>;
    const std::vector<std::pair<std::string, Chord>> damaged{
        {"[0, 4]", arpOf({0, 4})},
        {"[]", arpOf({})},
        {R"([0, 4, 7, "off", "off", 12])", arpOf({0, 4, 7})},
        {R"([0, null, "none", [5], "off"])", arpOf({0})},
        {R"([0.4, 99, -1e999, "off", 2.6])", arpOf({0, 84, -84, {}, 3})},
        {R"({"1": 0, "2": 4})", Chord()},
        {"4", Chord()},
        {"null", Chord()},
    };
    for (const auto& [chord, wanted] : damaged) {
        CAPTURE(chord);
        const OpenedSong song = openedWithChord(chord);
        CHECK(song.report.repairs.kept() == std::vector<std::string>{"Pattern 00, track 1, step 5: arpeggio"});
        CHECK(noteIn(song.song) == Note{.pitch = Pitch{67}, .velocity = Velocity{90}, .arp = wanted});
        CHECK(openedSong(songToText(song.song, rules).value()).song == song.song);
    }
    CHECK_FALSE(openedWithChord(R"([0, 4, 7, "off", "off"])").report.keepOriginal());
}

TEST_CASE("a release that does not know the arpeggiator says that the file is newer, and gives its settings back")
{
    const SoundRules older = test::rulesBeforeArpeggiator();
    Song sample = openedSong(test::fileWithArpeggiator("Sample.rib")).song;
    for (auto& track : sample.patterns.front().slots)
        for (Slot& slot : track)
            if (Note* note = std::get_if<Note>(&slot))
                note->arp.reset(); // This release reads them, whatever its synth knows.
    const std::string text = songToText(sample, rules).value();
    const OpenedSong song = openedSong(text, older);
    CHECK(song.report.newer);
    CHECK(song.report.keepOriginal()); // So Save asks for a new name.
    CHECK_FALSE(song.report.losesParts);
    CHECK(openingMessage(song.report, songFile) ==
          "This song was made with a newer version. Some of it will be missing or sound different.");
    const std::string written = songToText(song.song, older).value();
    CHECK(withoutAppVersion(written) ==
          withoutAppVersion(with(text, version(songFile.arpeggiatorVersion), version(songFile.oscillatorVersion))));
    CHECK(openedSong(written).song.instruments[0].controls == sample.instruments[0].controls);
}

TEST_CASE("a file has a newer version only with one of the later speeds, wherever that is, and all of them come back")
{
    const SettingRule& speeds = *rules.find("arpeggio_speed");
    REQUIRE(speeds.laterChoices.size() == 14);
    for (const std::string& speed : speeds.choices) {
        CAPTURE(speed);
        const bool isLater = isLaterChoice(speeds, speed);
        const bool isUsual = ControlValue(speed) == speeds.startingValue;
        const std::string sound = textOf({{"arpeggio_speed", speed}});
        CHECK(has(sound, version(isLater ? 7 : isUsual ? soundFile.plainVersion : 6)));
        CHECK(has(sound, "\"oldestReader\": 1,"));
        CHECK(opened(sound).sound.controls.at("arpeggio_speed") == ControlValue(speed));
        CHECK_FALSE(opened(sound).report.keepOriginal());

        const Song empty = test::songWithoutMasterEffects();
        Song inSound = empty, saved = empty, automated = empty, own = empty;
        inSound.instruments[0].controls["arpeggio_speed"] = speed;
        saved.savedSounds = {{.name = "Saved", .controls = {{"arpeggio_speed", speed}}}};
        automated.patterns[0].automation[{0, 4}].changes = {{"instrument.1.arpeggio_speed", speed}};
        own.patterns[0].automation[{0, 4}].changes = {{"own_instrument.3.arpeggio_speed", speed}};
        const int withSound = isUsual ? songFile.plainVersion : 10;
        for (const auto& [song, before] : {std::pair{&inSound, withSound}, {&saved, withSound},
                 {&automated, automationVersion}, {&own, automationVersion}}) {
            const Song finished = finishedSong(*song, rules);
            const std::string text = songToText(finished, rules).value();
            CHECK(has(text, version(isLater ? 13 : before)));
            CHECK(has(text, "\"oldestReader\": 2,"));
            CHECK(openedSong(text).song == finished);
            CHECK_FALSE(openedSong(text).report.keepOriginal());
        }
    }
}

TEST_CASE("test 54 says that a file with a later speed is newer, and gives the speed back")
{
    const SoundRules older = test::rulesOfTest54();
    Song sample = openedSong(test::fileWithArpeggiator("Sample.rib")).song;
    sample.instruments[0].controls["arpeggio_speed"] = "4_per_3_steps";
    const std::string text = songToText(sample, rules).value();
    CHECK(has(text, version(songFile.laterSpeedVersion)));
    const OpenedSong song = openedSong(text, older);
    CHECK(openingMessage(song.report, songFile) ==
          "This song was made with a newer version. Some of it will be missing or sound different.");
    CHECK(song.report.keepOriginal()); // So Save asks for a new name.
    CHECK(song.song.instruments[0].controls == sample.instruments[0].controls);
}

TEST_CASE("settings of the arpeggiator that are missing or wrong are put right")
{
    const OpenedSound some = openedWith(R"("arpeggio": "on", "arpeggio_2": 4)");
    CHECK_FALSE(some.report.keepOriginal());
    ControlValues wanted = ofNewSound;
    wanted["arpeggio"] = "on";
    wanted["arpeggio_2"] = 4.0;
    wanted["arpeggio_speed"] = "4_per_step"; // It can be heard.
    CHECK(arpeggiatorOf(some.sound) == wanted);

    // A number that is too low is the lowest one. It never means Off.
    const OpenedSound wrong = openedWith(R"("arpeggio": 1, "arpeggio_1": -25, "arpeggio_2": 99, "arpeggio_3": 2.6,
        "arpeggio_4": "none", "arpeggio_5": null, "arpeggio_speed": 4)");
    CHECK(wrong.report.repairs.kept() == std::vector<std::string>{
        "The sound: arpeggio, arpeggio_1, arpeggio_2, arpeggio_3, arpeggio_4, arpeggio_5, arpeggio_speed"});
    CHECK(arpeggiatorOf(wrong.sound) == ControlValues{{"arpeggio", "off"}, {"arpeggio_1", -24.0}, {"arpeggio_2", 24.0},
                                           {"arpeggio_3", 3.0}, {"arpeggio_4", "off"}, {"arpeggio_5", "off"},
                                           {"arpeggio_speed", "4_per_step"}});
}

TEST_CASE("a song that lacks the speed of an instrument means 4 per step where it is heard, or else that of a new sound")
{
    Song song = songWithNote({});
    song.instruments.push_back({.name = "Second"});
    const auto change = [&](const std::string& control, const std::string& value) {
        song.patterns.front().automation[{0, 8}].changes = {{control, value}};
    };
    std::vector<bool> isHeard{false, false};
    SUBCASE("without an arpeggiator") {}
    SUBCASE("a note on the back switches Arp off") { change("instrument.2.arpeggio", "off"); }
    SUBCASE("an arp note plays the second one")
    {
        song.patterns.back().at({3, 31}) = Note{.instrument = InstrumentNumber{2}, .arp = arpOf({0, 4})};
        isHeard = {false, true};
    }
    SUBCASE("a note on the back switches Arp on in the second one")
    {
        change("instrument.2.arpeggio", "on");
        isHeard = {false, true};
    }
    SUBCASE("a note on the back switches Arp on in the one of a track")
    {
        change("own_instrument.3.arpeggio", "on");
        isHeard = {true, true};
    }
    SUBCASE("with Track Lock, an arp note stands in a pattern of two rows")
    {
        song = openedSong(test::songWithTrackLock()).song;
        song.order.front().at(2) = song.order.front().at(0) = song.patterns.front().id;
        song.patterns.front().at(place) = Note{.arp = arpOf({0, 4})};
        isHeard.assign(song.instruments.size(), true);
    }
    const auto textWithSpeeds = [&](const char* heard, const char* unheard) {
        for (std::size_t index = 0; index < song.instruments.size(); ++index)
            song.instruments[index].controls["arpeggio_speed"] = isHeard.at(index) ? heard : unheard;
        song = finishedSong(std::move(song), rules);
        const std::string text = songToText(song, rules).value();
        const OpenedSong back = openedSong(text);
        CHECK(back.song == song);
        CHECK_FALSE(back.report.keepOriginal());
        return text;
    };
    CHECK_FALSE(has(textWithSpeeds("4_per_step", "1_per_step"), "arpeggio_speed"));
    const std::string other = textWithSpeeds("1_per_step", "4_per_step");
    CHECK(has(other, "arpeggio_speed"));
    CHECK(has(other, version(songFile.arpeggiatorVersion)));
}

TEST_CASE("a speed from a file of test 54 stays, also when nothing plays it any more")
{
    const std::string text = songToText(songWithNote(arpOf({0, 4, 7})), test::rulesOfTest54()).value();
    REQUIRE_FALSE(has(text, "arpeggio_speed"));
    Song song = openedSong(text).song;
    CHECK(speedIn(song) == ControlValue("4_per_step"));
    song.patterns.front().at(place) = Empty{};
    CHECK(speedIn(openedSong(songToText(song, rules).value()).song) == ControlValue("4_per_step"));
    song.patterns.front().at(place) = Note{.arp = arpOf({0, 3})};
    CHECK_FALSE(has(songToText(song, rules).value(), "arpeggio_speed"));
}

TEST_CASE("a new song without an arpeggiator is the same file as in test 54, letter for letter")
{
    const SoundRules older = test::rulesOfTest54();
    Song song = songWithNote({});
    song.savedSounds = {{.name = "Saved"}};
    const std::string text = songToText(song, rules).value();
    CHECK(text == songToText(song, older).value());
    CHECK(has(text, version(songFile.plainVersion)));
    CHECK(textOf({}) == soundToText({.name = "Test"}, older).value());
}

TEST_CASE("automation notes keep what they do to the arpeggiator")
{
    Song song = makeNewSong();
    song.patterns.front().automation[{0, 4}].changes = {{"instrument.1.arpeggio_1", "off"},
        {"own_instrument.2.arpeggio_5", -5.0}, {"instrument.1.arpeggio_speed", "all_at_once"},
        {"instrument.1.arpeggio", "on"}};
    song = finishedSong(std::move(song), rules);
    const OpenedSong back = openedSong(songToText(song, rules).value());
    CHECK_FALSE(back.report.keepOriginal());
    CHECK(back.song.patterns.front().automation == song.patterns.front().automation);
    CHECK(song.patterns.front().automation.at({0, 4}).changes.size() == 4);
}
