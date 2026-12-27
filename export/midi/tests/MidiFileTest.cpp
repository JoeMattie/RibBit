// The layout of the file, as docs/spec/saving-and-export.md has it under "Exact file layout".

#include "export/midi/MidiFile.h"
#include "export/midi/tests/MidiReader.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

Song oneNote()
{
    Pattern pattern{.id = patternWithNumber(7)};
    pattern.at({0, 0}) = Note{.velocity = Velocity{100}};
    pattern.at({0, 1}) = PatternBreak{};
    Song song = songOf(pattern);
    song.name = "Caf\xC3\xA9";
    song.instruments[0].name = "Lead";
    return song;
}

std::string bytesOf(const Song& song)
{
    std::string bytes;
    for (const std::byte byte : makeMidiFile(song).bytes)
        bytes.push_back(static_cast<char>(byte));
    return bytes;
}

std::string inHex(const std::string& bytes)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string text;
    for (const char byte : bytes) {
        const auto value = static_cast<unsigned char>(byte);
        text += {digits[value >> 4], digits[value & 0x0F], ' '};
    }
    return text;
}

/// The text with the zeros in it.
template <std::size_t size>
std::string exactly(const char (&text)[size])
{
    return {text, size - 1};
}

} // namespace

TEST_CASE("every byte of a small file is right")
{
    const std::string expected = exactly("MThd\0\0\0\x06\0\x01\0\x02\x03\x20") // Format 1, 2 tracks, 800 ticks a beat.
        + exactly("MTrk\0\0\0\x2B")                                          //
        + exactly("\0\xFF\x03\x05") + "Caf\xC3\xA9"                          //
        + exactly("\0\xFF\x51\x03\x07\xA1\x20")                              // 500,000 microseconds a beat.
        + exactly("\0\xFF\x58\x04\x04\x02\x18\x08")                          // 4/4.
        + exactly("\0\xFF\x06\x0A") + "Pattern 07"                           //
        + exactly("\x81\x48\xFF\x2F\0")                                      // The end, after 200 ticks.
        + exactly("MTrk\0\0\0\x1B")                                          //
        + exactly("\0\xFF\x03\x0A") + "T1 01 Lead"                           //
        + exactly("\0\x90\x3C\x64")                                          // Starts pitch 60 with velocity 100.
        + exactly("\x81\x48\x80\x3C\x40")                                    // Ends it.
        + exactly("\0\xFF\x2F\0");
    CHECK(inHex(bytesOf(oneNote())) == inHex(expected));
    CHECK(makeMidiFile(oneNote()).tracksWithNotes == 1);
}

TEST_CASE("the tempo is right to the nearest microsecond for all tempos")
{
    Song song = oneNote();
    for (int tempo = Tempo::lowest; tempo <= Tempo::highest; ++tempo) {
        CAPTURE(tempo);
        song.tempo = Tempo{tempo};
        const ReadMidi midi = readMidi(makeMidiFile(song).bytes);
        CHECK(midi.tracks.at(0).tempos == std::vector{static_cast<int>(std::lround(60e6 / tempo))});
        CHECK(midi.tracks.at(1).notes.at(0).end == 200); // Ticks do not depend on it.
    }
}

TEST_CASE("the tracks have different channels, the one for drums last, and the 17th begins again")
{
    Pattern pattern{.id = lowestPatternId};
    Song song = songOf(pattern);
    song.instruments.clear();
    for (int number = 1; number <= 17; ++number) {
        song.instruments.push_back({.name = "", .controls = {}});
        song.patterns[0].at({0, number - 1}) = Note{.instrument = InstrumentNumber{number}};
    }
    const MidiFile file = makeMidiFile(song);
    CHECK(file.tracksWithNotes == 17);
    const ReadMidi midi = readMidi(file.bytes);
    std::vector<int> channels;
    for (std::size_t index = 1; index < midi.tracks.size(); ++index)
        channels.push_back(midi.tracks[index].channel.value());
    CHECK(channels == std::vector{1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 10, 1});
    CHECK(midi.tracks[1].name == "T1 01");
    CHECK(midi.tracks[17].name == "T1 17");
}

TEST_CASE("patterns that play together are in one marker, and a song without a title has none in the file")
{
    Song song = oneNote();
    song.name.clear();
    song.patterns.push_back({.id = patternWithNumber(112)});
    song.order[0].at(3) = patternWithNumber(112);
    const ReadMidi midi = readMidi(makeMidiFile(song).bytes);
    CHECK(midi.tracks[0].markers.at(0).second == "Patterns 07, 112");
    CHECK(midi.tracks[0].name.empty());
}
