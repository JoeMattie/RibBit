#include "export/midi/MidiFile.h"

#include "core/playback/Timing.h"
#include "export/midi/MidiNotes.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>

namespace iconsequence {

namespace {

using Bytes = std::vector<std::byte>;

// Kinds of events that are not notes.
constexpr int trackName = 0x03;
constexpr int marker = 0x06;
constexpr int endOfTrack = 0x2F;
constexpr int tempoChange = 0x51;
constexpr int timeSignature = 0x58;

void addNumber(Bytes& bytes, std::uint32_t number, int byteCount)
{
    for (int place = byteCount - 1; place >= 0; --place)
        bytes.push_back(static_cast<std::byte>(number >> (place * 8) & 0xFF));
}

void addText(Bytes& bytes, std::string_view text)
{
    for (const char character : text)
        bytes.push_back(static_cast<std::byte>(character));
}

/// 7 bits in each byte. All but the last one have the highest bit set.
void addWithVariableLength(Bytes& bytes, std::uint32_t number)
{
    int place = 0;
    while (number >> (place + 7) != 0)
        place += 7;
    for (; place > 0; place -= 7)
        bytes.push_back(static_cast<std::byte>((number >> place & 0x7F) | 0x80));
    bytes.push_back(static_cast<std::byte>(number & 0x7F));
}

/// One track of the file. The events must come in the order of their ticks.
class TrackWriter {
public:
    void addMeta(std::int64_t tick, int kind, std::string_view content)
    {
        addTime(tick);
        addNumber(events, 0xFF, 1);
        addNumber(events, static_cast<std::uint32_t>(kind), 1);
        addWithVariableLength(events, static_cast<std::uint32_t>(content.size()));
        addText(events, content);
    }

    void addNoteEvent(std::int64_t tick, std::initializer_list<int> values)
    {
        addTime(tick);
        for (const int value : values)
            addNumber(events, static_cast<std::uint32_t>(value), 1);
    }

    void finish(std::int64_t end, Bytes& file)
    {
        addMeta(end, endOfTrack, {});
        addText(file, "MTrk");
        addNumber(file, static_cast<std::uint32_t>(events.size()), 4);
        file.insert(file.end(), events.begin(), events.end());
    }

private:
    void addTime(std::int64_t tick)
    {
        addWithVariableLength(events, static_cast<std::uint32_t>(tick - lastTick));
        lastTick = tick;
    }

    Bytes events;
    std::int64_t lastTick = 0;
};

std::string withTwoDigits(int number)
{
    return (number < 10 ? "0" : "") + std::to_string(number);
}

std::string nameOf(const Column& column)
{
    std::string numbers;
    int count = 0;
    for (const auto& pattern : column.patterns) {
        if (!pattern)
            continue;
        numbers += (count++ > 0 ? ", " : " ") + withTwoDigits(shownNumber(*pattern));
    }
    return (count == 1 ? "Pattern" : "Patterns") + numbers;
}

std::string nameOf(const MidiTrack& track, const Song& song)
{
    const std::string& instrument = song.findInstrument(track.instrument)->name;
    return "T" + std::to_string(track.track + 1) + " " + withTwoDigits(track.instrument.value())
        + (instrument.empty() ? "" : " " + instrument);
}

/// From 0. The tenth one comes last, because programs take it for drums.
int channelOf(std::size_t track)
{
    constexpr int drums = 9;
    const auto inOrder = static_cast<int>(track % midiChannelCount);
    if (inOrder < drums)
        return inOrder;
    return inOrder + 1 < midiChannelCount ? inOrder + 1 : drums;
}

std::string microsecondsPerBeat(Tempo tempo)
{
    constexpr int perMinute = 60'000'000;
    const int rounded = (perMinute + tempo.value() / 2) / tempo.value();
    return {static_cast<char>(rounded >> 16), static_cast<char>(rounded >> 8), static_cast<char>(rounded)};
}

void addFirstTrack(const Song& song, const MidiNotes& notes, Bytes& file)
{
    TrackWriter track;
    if (!song.name.empty())
        track.addMeta(0, trackName, song.name);
    track.addMeta(0, tempoChange, microsecondsPerBeat(song.tempo));
    track.addMeta(0, timeSignature, "\x04\x02\x18\x08"); // 4/4, with the usual clicks and notation.
    for (const ColumnStart& column : notes.columns)
        track.addMeta(column.tick, marker, nameOf(song.order.at(static_cast<std::size_t>(column.place))));
    track.finish(notes.end, file);
}

void addNotes(const MidiTrack& notes, int channel, TrackWriter& track)
{
    struct Event {
        std::int64_t tick;
        bool isStart; ///< At the same tick, ends come first.
        const MidiNote* note;
    };
    std::vector<Event> events;
    events.reserve(notes.notes.size() * 2);
    for (const MidiNote& note : notes.notes) {
        events.push_back({note.start, true, &note});
        events.push_back({note.end, false, &note});
    }
    std::ranges::stable_sort(events, {}, [](const Event& event) { return std::tuple(event.tick, event.isStart); });

    constexpr int noteOn = 0x90;
    constexpr int noteOff = 0x80;
    constexpr int usualReleaseVelocity = 64;
    for (const auto& [tick, isStart, note] : events) {
        if (isStart)
            track.addNoteEvent(tick, {noteOn | channel, note->pitch.value(), note->velocity.value()});
        else
            track.addNoteEvent(tick, {noteOff | channel, note->pitch.value(), usualReleaseVelocity});
    }
}

} // namespace

MidiFile makeMidiFile(const Song& song)
{
    const MidiNotes notes = midiNotesOf(song);
    MidiFile file{.bytes = {}, .tracksWithNotes = static_cast<int>(notes.tracks.size())};

    constexpr int headerSize = 6;
    constexpr int tracksPlayTogether = 1; // Format 1.
    addText(file.bytes, "MThd");
    addNumber(file.bytes, headerSize, 4);
    addNumber(file.bytes, tracksPlayTogether, 2);
    addNumber(file.bytes, static_cast<std::uint32_t>(1 + notes.tracks.size()), 2);
    addNumber(file.bytes, stepsPerBeat * ticksPerStep, 2);

    addFirstTrack(song, notes, file.bytes);
    for (std::size_t index = 0; index < notes.tracks.size(); ++index) {
        TrackWriter track;
        track.addMeta(0, trackName, nameOf(notes.tracks[index], song));
        addNotes(notes.tracks[index], channelOf(index), track);
        track.finish(notes.end, file.bytes);
    }
    return file;
}

} // namespace iconsequence
