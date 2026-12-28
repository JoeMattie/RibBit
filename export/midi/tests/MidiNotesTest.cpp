// Which notes are in the file, for the tables and rules in docs/spec/saving-and-export.md under "Ours: MIDI".

#include "core/edit/Editor.h"
#include "core/edit/TrackLockCommands.h"
#include "export/midi/MidiFile.h"
#include "export/midi/tests/MidiReader.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <sstream>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

ReadMidi midiOf(const Song& song)
{
    return readMidi(makeMidiFile(song).bytes);
}

/// The tracks with notes, one in each line: name, channel and notes.
std::vector<std::string> linesOf(const Song& song)
{
    const ReadMidi midi = midiOf(song);
    std::vector<std::string> lines;
    for (std::size_t index = 1; index < midi.tracks.size(); ++index) {
        const ReadTrack& track = midi.tracks[index];
        lines.push_back(track.name + ", channel " + std::to_string(track.channel.value()) + ": "
            + withVelocity(track.notes));
    }
    return lines;
}

Note noteOf(int pitch, int instrument, int velocity = 100, bool glide = false)
{
    return {Pitch{pitch}, InstrumentNumber{instrument}, Velocity{velocity}, glide};
}

Song exampleSong()
{
    Song song;
    song.name = "Example";
    song.shuffle = Shuffle{50};
    song.instruments = {{.name = "Bass",
                            .controls = {{"cutoff", 800.0}, {"glide_time", 1.0}, {"release", 120.0},
                                {"waveform", "saw"}}},
        {.name = "Lead", .controls = {}}};
    Pattern first{.id = patternWithNumber(0)};
    first.at({0, 0}) = noteOf(48, 1, 127);
    first.at({0, 4}) = noteOf(55, 1, 100, true);
    first.at({0, 8}) = noteOf(72, 2, 90);
    first.at({0, 10}) = Stop{};
    first.at({1, 11}) = PatternBreak{};
    Pattern second{.id = patternWithNumber(1)};
    second.at({0, 0}) = noteOf(48, 1, 127);
    second.at({2, 1}) = noteOf(72, 2, 64);
    second.at({2, 3}) = Stop{};
    song.patterns = {first, second};
    song.order = inFirstRow({first.id, first.id, second.id});
    return song;
}

/// The instruments of the small cases. Number 9 does not exist.
std::vector<Instrument> smallInstruments()
{
    return {{.name = "One", .controls = {}}, {.name = "Two", .controls = {}},
        {.name = "Chord", .controls = {{"chord", "major"}}},
        {.name = "Roll", .controls = {{"chord", "major"}, {"roll", "3_per_step"}}},
        {.name = "Short", .controls = {{"sustain", 0.0}, {"attack", 1.0}, {"decay", 60.0}}}};
}

Slot slotFrom(std::string text)
{
    if (text == ".")
        return Empty{};
    if (text == "x")
        return Stop{};
    const bool glide = text.front() == '~';
    text.erase(0, glide ? 1 : 0);
    const auto after = [&text](char sign) { return std::stoi(text.substr(text.find(sign) + 1)); };
    return noteOf(std::stoi(text), after('('), text.find('v') == std::string::npos ? 100 : after('v'), glide);
}

/// One track, such as "60(1) ~64(2) x .": a note with pitch 60 and instrument 1, a glide note, a stop and nothing. A
/// glide note with velocity 1 is "~64(2)v1". The pattern ends after the last slot.
Song songWith(const std::string& row)
{
    Pattern pattern{.id = lowestPatternId};
    std::istringstream slots(row);
    int step = 0;
    for (std::string slot; slots >> slot;)
        pattern.at({0, step++}) = slotFrom(slot);
    if (step < stepCount)
        pattern.at({0, step}) = PatternBreak{};
    Song song = songOf(pattern);
    song.instruments = smallInstruments();
    return song;
}

/// Such as "1: 60 0-200; 2: 67 400-800", by instrument.
std::string notesOf(const Song& song)
{
    std::string text;
    const ReadMidi midi = midiOf(song);
    for (std::size_t index = 1; index < midi.tracks.size(); ++index) {
        const auto instrument = std::stoi(midi.tracks[index].name.substr(3));
        text += (text.empty() ? "" : "; ") + std::to_string(instrument) + ": " + inShort(midi.tracks[index].notes);
    }
    return text;
}

} // namespace

TEST_CASE("the example song gives the notes in the spec")
{
    CHECK(linesOf(exampleSong())
        == std::vector<std::string>{
            "T1 01 Bass, channel 1: 48 v127 0-825, 55 v100 800-1600, 48 v127 2250-3075, 55 v100 3050-3850, "
            "48 v127 4500-10900",
            "T1 02 Lead, channel 2: 72 v90 1600-2000, 72 v90 3850-4250", "T3 02 Lead, channel 3: 72 v64 4750-5150"});

    const ReadMidi midi = midiOf(exampleSong());
    using Markers = std::vector<std::pair<std::int64_t, std::string>>;
    CHECK(midi.tracks[0].markers == Markers{{0, "Pattern 00"}, {2250, "Pattern 00"}, {4500, "Pattern 01"}});
    for (const ReadTrack& track : midi.tracks)
        CHECK(track.end == 10'900);
}

TEST_CASE("the small cases give the notes in the spec")
{
    struct Case {
        std::string row;
        std::string notes;
    };
    const std::vector<Case> cases{
        {"60(1) ~60(1) . .", "1: 60 0-800"},
        {"60(1) ~60(1)v1 . .", "1: 60 0-800"},
        {"60(1) ~60(9) . .", "1: 60 0-800"},
        {"60(1) ~64(9) . .", "1: 60 0-225, 64 200-800"},
        {"60(1) 64(9) ~67(2) .", "1: 60 0-200; 2: 67 400-800"},
        {"60(1) 64(9) ~67(9) .", "1: 60 0-200"},
        {"60(1) x ~60(2) .", "1: 60 0-200; 2: 60 400-800"},
        {"60(1) ~60(1) ~64(2) .", "1: 60 0-425, 64 400-800"},
        {"60(5) ~64(2) . .", "5: 60 0-200; 2: 64 200-800"},
        {"60(3) ~64(2) . .", "3: 60 0-225, 64 200-800"},
        {"60(4) x . .", "4: 60 0-200"},
    };
    for (const auto& [row, notes] : cases) {
        CAPTURE(row);
        Song song = songWith(row);
        if (notes.starts_with("5")) // The tracks are in the order of the instruments.
            CHECK(notesOf(song) == "2: 64 200-800; 5: 60 0-200");
        else
            CHECK(notesOf(song) == notes);
        CHECK(midiOf(song).tracks[0].end == 800);
    }
}

TEST_CASE("a note lasts up to the next note or stop, also when its sound has a Length")
{
    Song song = songWith("60(1) . . 62(1) . x . .");
    const std::string without = notesOf(song);
    CHECK(without == "1: 60 0-600, 62 600-1000");
    song.instruments[0].controls = {{"length_ms", 50.0}};
    CHECK(notesOf(song) == without);
    song.instruments[0].controls = {{"length_sync", "on"}, {"length_steps", "1_steps"}};
    CHECK(notesOf(song) == without);
}

TEST_CASE("a glide note starts a note of its own when the Length of the note before is over, as in playback")
{
    Song song = songWith("60(1) . ~64(2) .");
    CHECK(notesOf(song) == "1: 60 0-425, 64 400-800");
    song.instruments[0].controls = {{"length_sync", "on"}, {"length_steps", "1_steps"}};
    CHECK(notesOf(song) == "1: 60 0-400; 2: 64 400-800");
}

TEST_CASE("a glide note goes on with a note while any oscillator of its sound is still held")
{
    const ControlValues shortOne{{"length_sync", "on"}, {"length_steps", "1_steps"}}, longOne{{"waveform", "saw"}};
    const std::string together = "1: 60 0-425, 64 400-800", apart = "1: 60 0-400; 2: 64 400-800";
    Song song = songWith("60(1) . ~64(2) .");
    Instrument& instrument = song.instruments[0];
    instrument.controls = shortOne;
    instrument.otherOscillators[1] = longOne;
    CHECK(notesOf(song) == together);
    std::swap(instrument.controls, instrument.otherOscillators[1]);
    CHECK(notesOf(song) == together);
    instrument.controls = shortOne;
    CHECK(notesOf(song) == apart);
    instrument.otherOscillators[1] = longOne;
    instrument.otherOscillators[1]["oscillator"] = "off";
    CHECK(notesOf(song) == apart);
}

TEST_CASE("a note that is held goes on into the next pattern, and a glide there goes on with it")
{
    Song song = songWith("60(1) .");
    Pattern next{.id = patternWithNumber(1)};
    next.at({0, 1}) = noteOf(65, 2, 80, true);
    next.at({0, 2}) = PatternBreak{};
    song.patterns.push_back(next);
    song.order.push_back(Column::with(next.id));
    CHECK(notesOf(song) == "1: 60 0-625, 65 600-800");
}

TEST_CASE("a pattern with a break on step 1 is not in the file")
{
    Song song = songWith("60(1) x");
    Pattern skipped{.id = patternWithNumber(1)};
    skipped.at({0, 0}) = PatternBreak{};
    skipped.at({1, 0}) = noteOf(70, 1);
    song.patterns.push_back(skipped);
    song.order = inFirstRow({skipped.id, lowestPatternId, skipped.id, lowestPatternId});
    CHECK(notesOf(song) == "1: 60 0-200, 60 400-600");
    CHECK(midiOf(song).tracks[0].markers.size() == 2);
}

TEST_CASE("silent tracks are left out, and their breaks still count. Volumes do not matter")
{
    Song song = songWith("60(1) . . .");
    Pattern& pattern = song.patterns[0];
    pattern.at({1, 0}) = noteOf(70, 2);
    pattern.at({1, 2}) = PatternBreak{};
    song.tracks[0].volume = Volume{0};
    song.masterVolume = Volume{0};
    CHECK(notesOf(song) == "1: 60 0-400; 2: 70 0-400");
    SUBCASE("muted") { song.tracks[1].mute = true; }
    SUBCASE("another track is on solo") { song.tracks[0].solo = true; }
    CHECK(notesOf(song) == "1: 60 0-400");
}

TEST_CASE("a track that an automation note opens somewhere is in the file with all its notes")
{
    Song song = songWith("60(1) . . .");
    Pattern& pattern = song.patterns[0];
    pattern.at({1, 0}) = noteOf(70, 2);
    ControlChanges changes;
    SUBCASE("MUTE goes off")
    {
        song.tracks[1].mute = true;
        changes = {{"track.2.mute", "off"}};
    }
    SUBCASE("MUTE of the own track goes off")
    {
        song.tracks[1].mute = true;
        changes = {{"own_track.2.mute", "off"}};
    }
    SUBCASE("SOLO of another track goes off")
    {
        song.tracks[0].solo = true;
        changes = {{"track.1.solo", "off"}};
    }
    CHECK(notesOf(song) == "1: 60 0-800");
    pattern.automation[{3, 2}] = {.changes = changes};
    REQUIRE_FALSE(findProblem(song));
    CHECK(notesOf(song) == "1: 60 0-800; 2: 70 0-800");

    // The volume changes too, but that opens nothing while the track is muted.
    song.tracks[1].mute = true;
    pattern.automation[{3, 2}] = {.changes = {{"track.2.volume", 90.0}}};
    CHECK(notesOf(song) == "1: 60 0-800");
}

TEST_CASE("with Track Lock, a note is in the file with the instrument that it plays")
{
    Song song = songWith("60(1) x");
    song.instruments.clear();
    for (int number = 1; number <= trackCount; ++number)
        song.instruments.push_back({.name = "Sound", .controls = {}});
    song.order[0].at(2) = lowestPatternId; // The same pattern once more, where its track is number 9.
    Editor editor{song};
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    CHECK(linesOf(editor.song())
        == std::vector<std::string>{
            "T1 01 Sound, channel 1: 60 v100 0-200", "T9 09 Sound, channel 2: 60 v100 0-200"});
}
