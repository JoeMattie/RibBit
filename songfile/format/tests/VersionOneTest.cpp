#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <map>
#include <string>

using namespace iconsequence;

namespace {

const std::map<std::string, ControlValue> settingsOfSample{
    {"attack", 12.5},          {"chord", "minor_7"},      {"cutoff", 4321.5},      {"decay", 456.25},
    {"filter_type", "band"},   {"glide_time", 2.75},      {"length_ms", 1234.5},   {"length_steps", "0.7_steps"},
    {"length_sync", "on"},     {"lfo_amount", -37.5},     {"lfo_hz", 3.3},
    {"lfo_shape", "random"},   {"lfo_steps", "2.67_steps"}, {"lfo_sync", "on"},    {"lfo_target", "cutoff"},
    {"pan", -30.5},            {"release", 789.5},        {"resonance", 41.5},     {"roll", "3_per_step"},
    {"sub_level", 35.5},       {"sub_octave", 2.0},       {"sustain", 62.5},       {"sweep_time", 345.5},
    {"sweep_to_cutoff", 1.75}, {"sweep_to_pitch", -7.25}, {"tune", -5.0},          {"volume", 1.3},
    {"waveform", "chime"}};

/// The writer puts its own version number into the file. The samples stay as they are when that goes up.
std::string withoutAppVersion(const std::string& text)
{
    const std::size_t start = text.find("  \"savedBy\"");
    REQUIRE(start != std::string::npos);
    return text.substr(0, start) + text.substr(text.find('\n', start) + 1);
}

} // namespace

TEST_CASE("the test's list of controls makes sense")
{
    CHECK(findProblem(test::synthRules()) == std::nullopt);
    CHECK(test::synthRules().settings.size() == settingsOfSample.size());
}

TEST_CASE("the song of format version 1 opens without repairs and with every value")
{
    const auto opened = songFromText(test::versionOneFile("Sample.iconseq"), test::synthRules());
    REQUIRE(opened.ok());
    const ReadReport& report = opened.value().report;
    CHECK(report.repairs.empty());
    CHECK_FALSE(report.newer);
    CHECK_FALSE(report.losesParts);
    CHECK_FALSE(report.keepOriginal());
    CHECK(report.savedBy == "iConsequence 0.1.0");

    const Song& song = opened.value().song;
    CHECK(song.name == "Größe \"eins\" 🎵");
    CHECK(song.author == "Test");
    CHECK(song.comment == "First line\nSecond line\twith a tab and a \\");
    CHECK(song.tempo == Tempo{133});
    CHECK(song.shuffle == Shuffle{37});
    CHECK(song.masterVolume == Volume{90});
    const std::array volumes{80, 100, 0, 55, 80, 1, 99, 80};
    for (std::size_t track = 0; track < volumes.size(); ++track)
        CHECK(song.tracks[track] == TrackSettings{.volume = Volume{volumes[track]},
                                                  .mute = track == 1 || track == 4,
                                                  .solo = track == 3 || track == 4});

    REQUIRE(song.instruments.size() == 2);
    CHECK(song.instruments[0].name == "Nothing at its default");
    CHECK(song.instruments[0].isDrum);
    CHECK(song.instruments[0].synthVersion == SynthVersion{1});
    CHECK(song.instruments[0].controls == settingsOfSample);
    CHECK(song.instruments[1].name == "Lead");
    CHECK_FALSE(song.instruments[1].isDrum);
    CHECK(song.instruments[1] == finishedSound({.name = "Lead", .controls = {}}, test::synthRules()));

    REQUIRE(song.patterns.size() == 3);
    Pattern first{.id = patternWithNumber(0)};
    first.at({0, 0}) = Note{.pitch = Pitch{48}, .instrument = InstrumentNumber{1}, .velocity = Velocity{127}};
    first.at({0, 4}) =
        Note{.pitch = Pitch{55}, .instrument = InstrumentNumber{2}, .velocity = Velocity{100}, .glide = true};
    first.at({0, 5}) = Stop{};
    first.at({7, 31}) = Note{.pitch = Pitch{120}, .instrument = InstrumentNumber{99}, .velocity = Velocity{1}};
    CHECK(song.patterns[0] == first);
    Pattern second{.id = patternWithNumber(3)};
    second.at({1, 16}) = PatternBreak{};
    CHECK(song.patterns[1] == second);
    CHECK(song.patterns[2] == Pattern{.id = patternWithNumber(12)});
    CHECK(patternsInOrder(song) ==
          std::vector{patternWithNumber(0), patternWithNumber(0), patternWithNumber(3), patternWithNumber(12)});
}

TEST_CASE("the sound of format version 1 opens without repairs and with every value")
{
    const auto opened = soundFromText(test::versionOneFile("Sample.iconsound"), test::synthRules());
    REQUIRE(opened.ok());
    CHECK_FALSE(opened.value().report.keepOriginal());
    CHECK(opened.value().sound.name == "Nothing at its default");
    CHECK(opened.value().sound.isDrum);
    CHECK(opened.value().sound.synthVersion == SynthVersion{1});
    CHECK(opened.value().sound.controls == settingsOfSample);
}

TEST_CASE("we write files the way the samples were written by hand")
{
    const std::string songText = test::versionOneFile("Sample.iconseq");
    const auto song = songFromText(songText, test::synthRules());
    REQUIRE(song.ok());
    const auto writtenSong = songToText(song.value().song, test::synthRules());
    REQUIRE(writtenSong.ok());
    CHECK(withoutAppVersion(writtenSong.value()) == withoutAppVersion(songText));

    const std::string soundText = test::versionOneFile("Sample.iconsound");
    const auto sound = soundFromText(soundText, test::synthRules());
    REQUIRE(sound.ok());
    const auto writtenSound = soundToText(sound.value().sound, test::synthRules());
    REQUIRE(writtenSound.ok());
    CHECK(withoutAppVersion(writtenSound.value()) == withoutAppVersion(soundText));
}
