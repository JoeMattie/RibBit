#include "export/midi/tests/MidiReader.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>

namespace iconsequence::test {

namespace {

class Reader {
public:
    explicit Reader(std::span<const std::byte> all) : left(all) {}

    bool isAtEnd() const { return left.empty(); }

    std::string text(std::size_t count)
    {
        REQUIRE(count <= left.size());
        std::string taken;
        for (const std::byte byte : left.first(count))
            taken.push_back(static_cast<char>(byte));
        left = left.subspan(count);
        return taken;
    }

    int number(std::size_t byteCount)
    {
        int value = 0;
        for (const char byte : text(byteCount))
            value = value << 8 | static_cast<unsigned char>(byte);
        return value;
    }

    int withVariableLength()
    {
        int value = 0;
        for (int count = 0; count < 4; ++count) {
            const int byte = number(1);
            value = value << 7 | (byte & 0x7F);
            if (byte < 0x80)
                return value;
        }
        FAIL("a length of more than four bytes");
        return 0;
    }

private:
    std::span<const std::byte> left;
};

class TrackReader {
public:
    explicit TrackReader(const std::string& events) : reader(std::as_bytes(std::span(events))) {}

    ReadTrack read()
    {
        bool hasEnded = false;
        while (!reader.isAtEnd()) {
            REQUIRE_FALSE(hasEnded);
            tick += reader.withVariableLength();
            const int kind = reader.number(1);
            if (kind == 0xFF)
                hasEnded = readMeta();
            else
                readNoteEvent(kind);
        }
        REQUIRE(hasEnded);
        REQUIRE(sounding.empty());
        track.end = tick;
        return track;
    }

private:
    /// Whether it is the end marker.
    bool readMeta()
    {
        const int kind = reader.number(1);
        const auto content = reader.text(static_cast<std::size_t>(reader.withVariableLength()));
        switch (kind) {
        case 0x03: track.name = content; break;
        case 0x06: track.markers.emplace_back(tick, content); break;
        case 0x51:
            REQUIRE(content.size() == 3);
            track.tempos.push_back(Reader(std::as_bytes(std::span(content))).number(3));
            break;
        case 0x58: track.timeSignatures.push_back(content); break;
        case 0x2F: REQUIRE(content.empty()); return true;
        default: FAIL("an event that nobody expects");
        }
        return false;
    }

    void readNoteEvent(int kind)
    {
        const int channel = (kind & 0x0F) + 1;
        const bool isStart = kind >> 4 == 9;
        const bool isEnd = kind >> 4 == 8;
        REQUIRE(track.channel.value_or(channel) == channel);
        track.channel = channel;
        const int pitch = reader.number(1);
        const int velocity = reader.number(1);
        if (isStart) {
            REQUIRE_FALSE(sounding.contains(pitch));
            REQUIRE(velocity > 0); // It would be an end.
            sounding[pitch] = track.notes.size();
            track.notes.push_back({pitch, velocity, tick, 0});
        } else {
            REQUIRE(isEnd);
            REQUIRE(velocity == 64);
            REQUIRE(sounding.contains(pitch));
            track.notes.at(sounding.at(pitch)).end = tick;
            sounding.erase(pitch);
        }
    }

    Reader reader;
    ReadTrack track;
    std::int64_t tick = 0;
    std::map<int, std::size_t> sounding; ///< Which note it is, by pitch.
};

std::string textOf(const std::vector<ReadNote>& notes, bool showVelocity)
{
    std::string text;
    for (const ReadNote& note : notes)
        text += (text.empty() ? "" : ", ") + std::to_string(note.pitch) + " "
            + (showVelocity ? "v" + std::to_string(note.velocity) + " " : "") + std::to_string(note.start) + "-"
            + std::to_string(note.end);
    return text;
}

} // namespace

ReadMidi readMidi(std::span<const std::byte> bytes)
{
    Reader reader(bytes);
    REQUIRE(reader.text(4) == "MThd");
    REQUIRE(reader.number(4) == 6);
    ReadMidi midi;
    midi.format = reader.number(2);
    const int trackCount = reader.number(2);
    midi.ticksPerBeat = reader.number(2);
    for (int track = 0; track < trackCount; ++track) {
        REQUIRE(reader.text(4) == "MTrk");
        const auto size = static_cast<std::size_t>(reader.number(4));
        const std::string events = reader.text(size);
        midi.tracks.push_back(TrackReader(events).read());
    }
    REQUIRE(reader.isAtEnd());
    return midi;
}

std::string inShort(const std::vector<ReadNote>& notes)
{
    return textOf(notes, false);
}

std::string withVelocity(const std::vector<ReadNote>& notes)
{
    return textOf(notes, true);
}

} // namespace iconsequence::test
