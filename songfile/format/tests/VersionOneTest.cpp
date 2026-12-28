#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using test::withoutAppVersion;

namespace {

const std::map<std::string, ControlValue> settingsOfSample{
    {"arpeggio", "off"},       {"arpeggio_1", 0.0},       {"arpeggio_2", "off"},   {"arpeggio_3", "off"},
    {"arpeggio_4", "off"},     {"arpeggio_5", "off"},     {"arpeggio_speed", "4_per_step"},
    {"attack", 12.5},          {"chord", "minor_7"},      {"cutoff", 4321.5},      {"decay", 456.25},
    {"filter_type", "band"},   {"glide_time", 2.75},      {"length_ms", 1234.5},   {"length_steps", "0.7_steps"},
    {"length_sync", "on"},     {"lfo_amount", -37.5},     {"lfo_hz", 3.3},
    {"lfo_shape", "random"},   {"lfo_steps", "2.67_steps"}, {"lfo_sync", "on"},    {"lfo_target", "cutoff"},
    {"pan", -30.5},            {"release", 789.5},        {"resonance", 41.5},     {"roll", "3_per_step"},
    {"sound_volume", 1.0},     {"sub_level", 35.5},       {"sub_octave", 2.0},     {"sustain", 62.5},
    {"sweep_time", 345.5},     {"sweep_to_cutoff", 1.75}, {"sweep_to_pitch", -7.25}, {"tune", -5.0},
    {"volume", 1.3},           {"waveform", "chime"},     {"width", 50.0}};

} // namespace

TEST_CASE("the test's list of controls makes sense")
{
    CHECK(findProblem(test::synthRules()) == std::nullopt);
    CHECK(test::synthRules().settings.size() == settingsOfSample.size());
}

namespace {

/// What both samples have in common.
void checkSample(const Song& song)
{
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
}

/// The first three slots of the first pattern.
Pattern firstNotes()
{
    Pattern pattern{.id = patternWithNumber(0)};
    pattern.at({0, 0}) = Note{.pitch = Pitch{48}, .instrument = InstrumentNumber{1}, .velocity = Velocity{127}};
    pattern.at({0, 4}) =
        Note{.pitch = Pitch{55}, .instrument = InstrumentNumber{2}, .velocity = Velocity{100}, .glide = true};
    pattern.at({0, 5}) = Stop{};
    return pattern;
}

const Note lastNote{.pitch = Pitch{120}, .instrument = InstrumentNumber{99}, .velocity = Velocity{1}};

} // namespace

TEST_CASE("the song of format version 1 opens with the tracks of today, without repairs and with every value")
{
    const auto opened = songFromText(test::versionOneFile("Sample.rib"), test::synthRules());
    REQUIRE(opened.ok());
    const ReadReport& report = opened.value().report;
    CHECK(report.repairs.empty());
    CHECK_FALSE(report.newer);
    CHECK_FALSE(report.losesParts);
    CHECK(report.convertedShape);
    CHECK_FALSE(report.keepOriginal()); // The first save keeps a copy of the file.
    CHECK(report.savedBy == "PatternSequencer 0.1.0");
    CHECK(openingMessage(report, songFile) == "This song was made with 8 tracks. It has 16 now.");

    const Song& song = opened.value().song;
    checkSample(song);
    for (std::size_t track = 8; track < song.tracks.size(); ++track)
        CHECK(song.tracks[track] == TrackSettings{});

    // The last note was on track 8, which is the last one of row 2 now.
    REQUIRE(song.patterns.size() == 4);
    CHECK(song.patterns[0] == firstNotes());
    Pattern second{.id = patternWithNumber(1)};
    second.at({3, 31}) = lastNote;
    CHECK(song.patterns[1] == second);
    Pattern third{.id = patternWithNumber(2)};
    third.at({1, 16}) = PatternBreak{};
    CHECK(song.patterns[2] == third);
    CHECK(song.patterns[3] == Pattern{.id = patternWithNumber(3)});
    const Column first{.patterns = {patternWithNumber(0), patternWithNumber(1)}};
    CHECK(song.order
        == std::vector{first, first, Column::with(patternWithNumber(2)), Column::with(patternWithNumber(3))});
}

TEST_CASE("the song of format version 2 opens without repairs and with every value")
{
    const auto opened = songFromText(test::sampleSong(), test::synthRules());
    REQUIRE(opened.ok());
    const ReadReport& report = opened.value().report;
    CHECK(report.repairs.empty());
    CHECK_FALSE(report.newer);
    CHECK_FALSE(report.losesParts);
    CHECK_FALSE(report.convertedShape);
    CHECK_FALSE(report.keepOriginal());

    const Song& song = opened.value().song;
    checkSample(song);
    CHECK(song.instruments[0].colour == OwnColour{0x0a, 0x0f, 0xff});
    CHECK_FALSE(song.instruments[1].colour);
    CHECK(song.tracks[8] == TrackSettings{.volume = Volume{65}});
    CHECK(song.tracks[9] == TrackSettings{.volume = Volume{12}, .mute = true});
    CHECK(song.tracks[10] == TrackSettings{.volume = Volume{64}});
    CHECK(song.tracks[11] == TrackSettings{.volume = Volume{100}, .solo = true});
    CHECK(song.tracks[12] == TrackSettings{.volume = Volume{33}, .mute = true, .solo = true});
    CHECK(song.tracks[13] == TrackSettings{.volume = Volume{0}});
    CHECK(song.tracks[14] == TrackSettings{.volume = Volume{77}});
    CHECK(song.tracks[15] == TrackSettings{.volume = Volume{5}, .mute = true});

    REQUIRE(song.patterns.size() == 3);
    Pattern first = firstNotes();
    first.at({3, 31}) = lastNote;
    CHECK(song.patterns[0] == first);
    Pattern second{.id = patternWithNumber(3)};
    second.at({1, 16}) = PatternBreak{};
    CHECK(song.patterns[1] == second);
    CHECK(song.patterns[2] == Pattern{.id = patternWithNumber(12), .colour = OwnColour{0x37, 0xc9, 0x71}});

    constexpr auto none = std::optional<PatternId>{};
    const PatternId zero = patternWithNumber(0);
    const PatternId three = patternWithNumber(3);
    CHECK(song.order
        == std::vector{Column{.patterns = {zero, none, none, three}}, Column{.patterns = {zero}},
            Column{.patterns = {none, three, zero, three}}, Column{.patterns = {patternWithNumber(12)}}});
}

TEST_CASE("the sound of format version 1 opens without repairs and with every value")
{
    const auto opened = soundFromText(test::versionOneFile("Sample.bit"), test::synthRules());
    REQUIRE(opened.ok());
    CHECK_FALSE(opened.value().report.keepOriginal());
    CHECK(opened.value().sound.name == "Nothing at its default");
    CHECK(opened.value().sound.isDrum);
    CHECK(opened.value().sound.synthVersion == SynthVersion{1});
    CHECK(opened.value().sound.controls == settingsOfSample);
}

TEST_CASE("we write files the way the samples were written by hand")
{
    const std::string songText = test::sampleSong();
    const auto song = songFromText(songText, test::synthRules());
    REQUIRE(song.ok());
    const auto writtenSong = songToText(song.value().song, test::synthRules());
    REQUIRE(writtenSong.ok());
    CHECK(withoutAppVersion(writtenSong.value()) == withoutAppVersion(songText));

    const std::string soundText = test::versionOneFile("Sample.bit");
    const auto sound = soundFromText(soundText, test::synthRules());
    REQUIRE(sound.ok());
    const auto writtenSound = soundToText(sound.value().sound, test::synthRules());
    REQUIRE(writtenSound.ok());
    CHECK(withoutAppVersion(writtenSound.value()) == withoutAppVersion(soundText));
}
